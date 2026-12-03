// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>


// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================

TEST(heap_pop_on_empty_throws) {
    MinHeap<int> h;
    CHECK_THROWS(h.pop(), std::out_of_range);
    CHECK_THROWS(h.top(), std::out_of_range);
}

TEST(heap_top_k) {
    std::vector<int> v = {5, 1, 9, 3, 7};
    CHECK_EQ(top_k(v, 0), (std::vector<int>{}));
    CHECK_EQ(top_k(v, 2), (std::vector<int>{9, 7}));
    CHECK_EQ(top_k(v, 6), (std::vector<int>{9, 7, 5, 3, 1}));
}

TEST(heap_sort) {
    std::vector<int> v;
    for (unsigned long i = 0; i < 100000; i++) {
        v.push_back(std::rand());
    }
    const auto start = std::chrono::steady_clock::now();
    top_k(v, 10);
    const auto end = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff = end - start;
    std::cout << "top_k time (100000 items): " << diff.count() << std::endl;

    const auto start2 = std::chrono::steady_clock::now();
    std::sort(v.begin(), v.end());
    const auto end2 = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff2 = end2 - start2;
    std::cout << "std::sort time (100000 items): " << diff2.count() << std::endl;
}

TEST(lru_get_refreshes_recency) {
    LruCache<std::string, int> c(5);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    REQUIRE(c.get("a") != nullptr);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"a", "c", "b"}));
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    CHECK_EQ(c.stats().hits, std::size_t{1});
    CHECK_EQ(c.stats().misses, std::size_t{0});
}

TEST(lru_put_on_existing_updates) {
    LruCache<std::string, int> c(5);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    c.put("b", 5);
    const int* x = c.get("b");
    REQUIRE(x != nullptr);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"b", "c", "a"}));
    CHECK(c.contains("b"));
    CHECK_EQ(*x, 5);
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    CHECK_EQ(c.stats().hits, std::size_t{1});
    CHECK_EQ(c.stats().misses, std::size_t{0});
}

TEST(lru_capacity_0) {
    LruCache<std::string, int> c(0);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK(!c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK(!c.contains("c"));
    CHECK(c.get("a") == nullptr);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{}));
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    CHECK_EQ(c.stats().hits, std::size_t{0});
    CHECK_EQ(c.stats().misses, std::size_t{1});
}

TEST(lru_capacity_1) {
    LruCache<std::string, int> c(1);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK(!c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK(c.contains("c"));
    CHECK(c.get("a") == nullptr);
    CHECK(c.get("c") != nullptr);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c"}));
    CHECK_EQ(c.stats().evictions, std::size_t{2});
    CHECK_EQ(c.stats().hits, std::size_t{1});
    CHECK_EQ(c.stats().misses, std::size_t{1});
}

TEST(lru_erase) {
    LruCache<std::string, int> c(5);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    c.put("d", 4);
    c.put("e", 5);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"e", "d", "c", "b", "a"}));
    CHECK(c.erase("e"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"d", "c", "b", "a"}));
    CHECK(c.erase("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"d", "c", "a"}));
    CHECK(c.erase("a"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"d", "c"}));
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    CHECK_EQ(c.stats().hits, std::size_t{0});
    CHECK_EQ(c.stats().misses, std::size_t{0});
}

TEST(bst_remove_leaf_and_one_child) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(60));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 70, 80}));
    CHECK(t.find(60) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
    REQUIRE(t.remove(70));
    ids.clear();
    t.for_each_in_order([&](const MemoryRecord& r) {ids.push_back(r.id);});
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{3});
}

TEST(bst_duplicate_insert_rejects) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    MemoryRecord m = {70, "m4"};
    CHECK(!t.insert(m));
    CHECK_EQ(t.size(), std::size_t{5});
}

TEST(bst_in_order_sort) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 40, 70, 30, 47, 65, 80, 10}) {
        REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    }
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) {ids.push_back(r.id);});
    CHECK_EQ(ids, (std::vector<std::uint64_t>{10, 30, 40, 47, 50, 65, 70, 80}));
}

TEST(bst_height) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 47, 43, 48, 49, 65}) {
        REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    }
    CHECK_EQ(t.height(), std::size_t{4});
}

TEST(bst_1000_height_in_order_and_random) {
    MemoryIndex t1;
    for (std::uint64_t id = 1; id <= 1000; id++) {
        REQUIRE(t1.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    }
    std::cout << "1000 items inserted in order: height = " << t1.height() << std::endl;

    MemoryIndex t2;
    std::vector<std::uint64_t> ids;
    for (std::uint64_t id = 1; id <= 1000; id++) {
        ids.push_back(id);
    }

    std::random_device rd;
    std::mt19937 g(rd());

    std::shuffle(ids.begin(), ids.end(), g);
    for (std::uint64_t id : ids) {
        REQUIRE(t2.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    }
    std::cout << "1000 items inserted randomly: height = " << t2.height() << std::endl;
}

TEST(ctx_protected_items_survive) {
    std::vector<ContextItem> items{
            {Role::System, 10, false},     // 0  protected
            {Role::User, 10, false},       // 1  dropped 5th
            {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
            {Role::Tool, 10, false},       // 3  dropped 1st
            {Role::Assistant, 10, false},  // 4  dropped 4th
            {Role::Tool, 10, false},       // 5  dropped 2nd
            {Role::User, 10, false},       // 6  recent: protected
            {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 20, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 6, 7})); // protected items must not be dropped
    CHECK_EQ(p.total_tokens, std::size_t{30});
    CHECK(p.over_budget); // 30 > 20, so we are over budget
}

TEST(pol_allowlist_policy_cases) {
    std::vector<std::string> prog = {"ls", "python3", "git"};
    AllowlistPolicy ap(prog);
    CommandRequest req1 = {"python3", {}, ""};
    CommandRequest req2 = {"python", {}, ""};
    CommandRequest req3 = {"rm", {"-rf", "/"}, ""};
    CHECK(ap.evaluate(req1).kind == Decision::Kind::Allow);
    CHECK(ap.evaluate(req2).kind == Decision::Kind::Deny);
    CHECK(ap.evaluate(req3).kind == Decision::Kind::Deny);
}

TEST(pol_argument_pattern_policy_cases) {
    std::vector<std::string> patterns = {";", "rm -rf"};
    ArgumentPatternPolicy app(patterns);
    CommandRequest req1 = {"cat", {"a"}, ""};
    CommandRequest req2 = {"rm", {"b"}, ""};
    CommandRequest req3 = {"cat", {"a;", "rm", "b"}, ""};
    CommandRequest req4 = {"rm", {"-rf", "/"}, ""};
    CHECK(app.evaluate(req1).kind == Decision::Kind::Allow);
    CHECK(app.evaluate(req2).kind == Decision::Kind::Allow);
    CHECK(app.evaluate(req3).kind == Decision::Kind::Deny);
    CHECK(app.evaluate(req4).kind == Decision::Kind::Deny);
}

TEST(pol_confirm_policy_cases) {
    std::vector<std::string> askList = {"ls", "python3", "git"};
    ConfirmPolicy cp(askList);
    CommandRequest req1 = {"python3", {}, ""};
    CommandRequest req2 = {"python", {}, ""};
    CommandRequest req3 = {"rm", {"-rf", "/"}, ""};
    CHECK(cp.evaluate(req1).kind == Decision::Kind::Ask);
    CHECK(cp.evaluate(req2).kind == Decision::Kind::Allow);
    CHECK(cp.evaluate(req3).kind == Decision::Kind::Allow);
}

TEST(pol_nested_chain) {
    auto ok = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok");
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain p;
    auto nested = std::make_unique<PolicyChain>();
    REQUIRE(nested->add(std::move(ask1)));
    REQUIRE(nested->add(std::move(ask2)));
    REQUIRE(p.add(std::move(nested)));
    REQUIRE(p.add(std::move(ok)));
    CommandRequest req;
    req.program = "git";
    Decision d = p.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));
}

TEST(graph_chain) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    // chain: a>b, b>c, c>d
    g.add_edge("a", "b");
    g.add_edge("b", "c");
    g.add_edge("c", "d");
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "c", "b", "a"}));
}

TEST(graph_self_loop) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    // chain: a>b, b>c, c>d
    g.add_edge("a", "b");
    g.add_edge("b", "c");
    g.add_edge("c", "d");
    // a>a creates self loop
    g.add_edge("a", "a");
    std::vector<std::string> order;
    std::string error;
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> a"));
}

TEST(graph_missing_requirement_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    // chain: a>b, b>c, c>d
    g.add_edge("a", "b");
    g.add_edge("b", "c");
    g.add_edge("c", "d");
    // d>none, node "none" does not exist
    g.add_edge("d", "none");
    std::vector<std::string> order;
    std::string error;
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("missing: none (required by d)"));
}

TEST(graph_multiple_errors_returns_first_one) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    // chain: a>b, b>c, c>d
    g.add_edge("a", "b");
    g.add_edge("b", "c");
    g.add_edge("c", "d");
    // self loop in a
    g.add_edge("a", "a");
    // missing requirement
    g.add_edge("d", "none");
    // larger loop back to a
    g.add_edge("c", "a");
    std::vector<std::string> order;
    std::string error;
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> a")); // the first problem is the self loop
}

TEST(graph_dependents_in_order) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d", "e", "f", "g"}) g.add_node(n);
    g.add_edge("a", "b");
    g.add_edge("b", "g");
    g.add_edge("g", "b");
    g.add_edge("b", "c");
    g.add_edge("c", "a");
    g.add_edge("b", "d");
    g.add_edge("d", "f");
    g.add_edge("d", "e");
    CHECK_EQ(g.dependents("e"), std::vector<std::string>({"d", "b", "a", "g", "c"}));
}

TEST(index_postings_once_per_document) {
    SkillIndex ix;
    ix.add(0, "format numbers and dates with numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

TEST(index_benchmark_against_linear_sort) {
    // list of random words from which documents are constructed
    // "data" has a higher probability of showing up since it appears twice
    // each document contains a random number of words too (around 20)
    SkillIndex ix;
    std::vector<std::string> docs;
    std::vector<std::string> words = {
        "numbers", "csv", "alphabetical", "sort",
        "parse", "data", "data", "organize",
        "notes", "to-do", "list", "construct"
    };
    // generate 100 random documents
    for (std::size_t i = 0; i < 100; i++) {
        std::string s;
        std::size_t randLen = rand() % 200; // max length 20
        for (std::size_t j = 0; j < randLen; j++) {
            std::size_t randIndex = rand() % words.size();
            s.append(words.at(randIndex) + " ");
        }
        docs.push_back(s);
        ix.add(i, s);
    }
    const auto start = std::chrono::steady_clock::now();
    linear_search(docs, "sort data", 5);
    const auto end = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff = end - start;
    std::cout << "linear search (100 random docs): " << diff.count() << std::endl;

    const auto start2 = std::chrono::steady_clock::now();
    auto d = ix.search("sort data", 5);
    const auto end2 = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff2 = end2 - start2;
    std::cout << "skill index search (100 random docs): " << diff2.count() << std::endl;

    // generate 1000 random documents
    SkillIndex ix2;
    std::vector<std::string> docs2;
    for (std::size_t i = 0; i < 1000; i++) {
        std::string s;
        std::size_t randLen = rand() % 200; // max length 20
        for (std::size_t j = 0; j < randLen; j++) {
            std::size_t randIndex = rand() % words.size();
            s.append(words.at(randIndex) + " ");
        }
        docs2.push_back(s);
        ix2.add(i, s);
    }
    const auto start3 = std::chrono::steady_clock::now();
    linear_search(docs2, "sort data", 5);
    const auto end3 = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff3 = end3 - start3;
    std::cout << "linear search (1000 random docs): " << diff3.count() << std::endl;

    const auto start4 = std::chrono::steady_clock::now();
    auto d2 = ix2.search("sort data", 5);
    const auto end4 = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff4 = end4 - start4;
    std::cout << "skill index search (1000 random docs): " << diff4.count() << std::endl;

    // generate 5000 random documents
    SkillIndex ix3;
    std::vector<std::string> docs3;
    for (std::size_t i = 0; i < 5000; i++) {
        std::string s;
        std::size_t randLen = rand() % 200; // max length 20
        for (std::size_t j = 0; j < randLen; j++) {
            std::size_t randIndex = rand() % words.size();
            s.append(words.at(randIndex) + " ");
        }
        docs3.push_back(s);
        ix3.add(i, s);
    }
    const auto start5 = std::chrono::steady_clock::now();
    linear_search(docs3, "sort data", 5);
    const auto end5 = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff5 = end5 - start5;
    std::cout << "linear search (5000 random docs): " << diff5.count() << std::endl;

    const auto start6 = std::chrono::steady_clock::now();
    auto d3 = ix3.search("sort data", 5);
    const auto end6 = std::chrono::steady_clock::now();
    const std::chrono::duration<double> diff6 = end6 - start6;
    std::cout << "skill index search (5000 random docs): " << diff6.count() << std::endl;
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
