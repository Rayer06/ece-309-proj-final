// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    // TODO: total the tokens; if they fit, keep everything. Otherwise push
    // every unprotected item onto a MinHeap keyed on (drop_rank(role), index)
    // and pop/drop until the total fits or the heap is empty.
    //
    // Clues:
    //  * Heap entries:  MinHeap<std::pair<int, std::size_t>> heap;
    //    std::pair compares .first, then .second, which is exactly
    //    "lowest rank first, then oldest first".
    //  * "The last keep_recent items" start at index items.size() - keep_recent,
    //    but these are unsigned: if keep_recent > items.size() that
    //    subtraction wraps around to a huge number. Handle that case first.
    //  * A vector<bool> keep(items.size(), true) makes the final pass easy:
    //    collect the indices still marked true, in ascending order.
    //  * total_tokens is the sum of the KEPT items; over_budget is
    //    total_tokens > budget.

    std::size_t totalTokens = 0;
    for (const ContextItem c : items) { // sum all tokens
        totalTokens += c.tokens;
    }

    if (totalTokens > budget) { // too big
        std::size_t lastKeepRecentItems; // index of start of last keep_recent items
        std::vector<bool> keep(items.size(), true); // whether to keep element
        MinHeap<std::pair<int, std::size_t>> heap;
        if (keep_recent >= items.size()) {lastKeepRecentItems = 0;}
        else {lastKeepRecentItems = items.size() - keep_recent;}
        for (std::size_t i = 0; i < lastKeepRecentItems; i++) {
            ContextItem c = items.at(i);
            if (drop_rank(c.role) < 3) {
                if (!c.pinned) {
                    heap.push({drop_rank(c.role), i});
                }
            }
        }
        while (totalTokens > budget && !heap.empty()) {

            std::pair<int, std::size_t> s = heap.pop(); // remove from heap
            totalTokens -= items.at(s.second).tokens;
            keep.at(s.second) = false; // set it to false
        }

        std::vector<std::size_t> indices;
        ContextPlan cp;
        totalTokens = 0;
        for (std::size_t i = 0; i < items.size(); i++) {
            if (keep.at(i)) {
                indices.push_back(i);
                totalTokens += items.at(i).tokens;
            }

        }
        cp.total_tokens = totalTokens;
        cp.keep = indices;
        if (totalTokens > budget) {
            cp.over_budget = true;
        }
        return cp;
    } else {
        ContextPlan cp;
        for (std::size_t i = 0; i < items.size(); i++) {
            cp.keep.push_back(i);
        }
        cp.total_tokens = totalTokens;
        cp.over_budget = false;
        return cp;
    }
}
