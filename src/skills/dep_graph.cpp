// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"

#include <algorithm>
#include <queue>
#include <unordered_set>

bool DepGraph::add_node(const std::string& name) {
    // TODO
    if (requires_.find(name) != requires_.end()) { // it already exists
        return false;
    }
    // insert node mapped to empty vector (no dependencies yet)
    requires_.insert(std::pair<std::string, std::vector<std::string>>(name, {}));
    required_by_.insert(std::pair<std::string, std::vector<std::string>>(name, {}));
    vertex_list_.push_back(name);
    return true;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    if (requires_.find(from) == requires_.end()) { // no such node found
        return false;
    }
    // search through the adjacency list of <from> node for existing edge to <to>
    for (std::string& r : requires_.at(from)) {
        if (r == to) {return false;} // existing edge found
    }
    requires_.at(from).push_back(to); // append the edge to adjacency list
    if (requires_.find(to) != requires_.end()) { // only if node exists
        required_by_.at(to).push_back(from);     // append REVERSED edge to list used by BFS
    }
    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    // TODO
    if (requires_.find(name) == requires_.end()) {
        return false;
    }
    return true;
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    // TODO: return the stored list; for an unknown name return a reference
    // to an empty vector that outlives the call (e.g. a function-local
    // static const).
    static const std::vector<std::string> kNone;
    if (requires_.find(name) == requires_.end()) {return kNone;}
    return requires_.at(name);
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    // TODO: DFS with three colors (white / gray = on the current path /
    // black = finished). Spec §6.2 gives the exact error strings, and
    // Appendix D traces the diamond.
    // Clues:
    //  * Keep a vector<string> path of the gray nodes: push_back when a node
    //    turns gray, pop_back when it turns black. When an edge reaches a
    //    gray node x, the cycle is the part of path from x to the end, then
    //    x again. Check yourself with a>b, a>c, c>a: the answer is
    //    "cycle: a -> c -> a" (b is already finished and must not appear).
    //  * Append a node to *out when it turns BLACK (after its requirements),
    //    never when it turns gray.
    //  * Order of checks for each edge: missing node, then gray (cycle),
    //    then white (visit). Black: skip, that is not a cycle.
    //  * Separators are exactly " -> " (space, dash, greater-than, space).
    if (requires_.find(root) == requires_.end()) {
        *error = "unknown: " + root;
    }
    std::vector<std::string> gray_nodes; // visited but not processed yet
    std::unordered_map<std::string, Color> color;

    // build the color mark list
    for (const std::string& v : vertex_list_) {
        color.insert(std::pair<std::string, Color>(v, Color::White));
    }
    dfs(root, color, gray_nodes, out, error);
    if (error->empty()) {return true;}
    return false;
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    // TODO: BFS over the reversed edges.
    // Clues:
    //  * Mark `name` itself as seen before you start, so a cycle can't add
    //    it to the result.
    //  * The order is by (distance, name). Easiest: sort each BFS level
    //    alphabetically before appending it. Sorting the whole result by
    //    name alone loses the nearest-first order.
    //  * std::queue<std::pair<std::string, int>> (node, distance) works, or
    //    process one level (a vector) at a time.
    std::queue<std::pair<int, std::string>> nodeQueue;
    std::unordered_set<std::string> discovered;
    std::pair<int, std::string> currV; // distance is first so that sort follows (distance, name) sort
    std::vector<std::pair<int, std::string>> out;

    nodeQueue.push(std::pair<int, std::string>{0, name});
    discovered.insert(name);

    while (!nodeQueue.empty()) {
        currV = nodeQueue.front();
        nodeQueue.pop();
        if (currV.first != 0) { // don't include the first node (with distance 0)
            out.push_back(currV);
        }
        for (const std::string& adjV : required_by_.at(currV.second)) {
            if (discovered.find(adjV) == discovered.end()) {
                nodeQueue.push(std::pair<int, std::string>{currV.first + 1, adjV});
                discovered.insert(adjV);
            }
        }
    }
    std::sort(out.begin(), out.end());
    std::vector<std::string> out2;
    for (std::pair<int, std::string>& s : out) {out2.push_back(s.second);}
    return out2;
}

bool DepGraph::dfs(const std::string &node, std::unordered_map<std::string, Color> &color,
    std::vector<std::string> &path, std::vector<std::string> *out, std::string *error) const {
    if (requires_.find(node) == requires_.end()) {
        *error = "missing: " + node + " (required by " + path.back() + ")";
        return false;
    }
    if (color.at(node) == Color::Gray) {
        std::string cycle;
        for (const std::string& n : path) {
            cycle.append(n);
            cycle.append(" -> ");
        }
        *error = "cycle: " + cycle + node;
        return false;
    }
    if (color.at(node) == Color::White) {
        color.at(node) = Color::Gray;
        path.push_back(node);
        for (const std::string& n : requires_.at(node)) {
            dfs(n, color, path, out, error);
        }
        color.at(node) = Color::Black;
        path.pop_back();
        out->push_back(node);
    }
    if (color.at(node) == Color::Black) {
        return true;
    }
    return false;
}
