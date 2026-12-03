// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    // TODO
    // Clue: use unique_tokens(text), not tokenize(text): a word that appears
    // twice in one document must post its doc_id only once.
    for (const std::string& word : unique_tokens(text)) {
        if (postings_.find(word) != postings_.end()) { // if the word is already registered
            postings_.at(word).push_back(doc_id); // simply add doc_id to the posting list
        } else { // create a new entry with this single document in the posting list
            postings_.insert(std::pair<std::string, std::vector<std::size_t>>(word, {doc_id}));
        }
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    // TODO
    // Clue: the map's keys are std::string, so find(word) with a
    // string_view does not compile in C++17: use find(std::string(word)).
    // Return the address of the vector inside the map (&it->second).
    auto it = postings_.find(std::string(word));
    if (it != postings_.end()) { // word is registered
        return &it->second;
    }
    return nullptr;
}

std::size_t SkillIndex::word_count() const noexcept {
    // TODO
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    // TODO: score documents using only the posting lists of the query's
    // words, then rank with top_k().
    // Clues:
    //  * Count with  std::unordered_map<std::size_t, std::size_t> score;
    //    walking the posting list of each word of unique_tokens(query)
    //    (a repeated query word counts once).
    //  * Put (score, doc_id) pairs in a vector and call top_k with a
    //    comparator meaning "a is WORSE than b": lower score is worse; with
    //    equal scores the LARGER doc_id is worse.
    //  * Don't copy the lambda in skill_index_linear.cpp: that one is a
    //    std::sort order ("a comes first"), the opposite direction.
    if (query.empty()) {return {};}
    if (k == 0) {return {};}
    std::unordered_map<std::size_t, std::size_t> score; // left: document id, right: score
    for (const std::string& word : unique_tokens(query)) {
        if (postings_.find(word) != postings_.end()) { // found word in posting list
            for (std::size_t doc_id : postings_.at(word)) { // for each doc id in posting list
                if (score.find(doc_id) == score.end()) {
                    // insert entry if it doesn't already exist
                    score.insert(std::pair<std::size_t, std::size_t>(doc_id, 1));
                } else {
                    // increment entry if it already exists
                    score.at(doc_id)++;
                }
            }
        }
    }
    if (score.empty()) {return {};}
    std::vector<std::pair<std::size_t, std::size_t>> scores_to_heapify;
    for (std::pair<const std::size_t, std::size_t>& value : score) {
        // score comes first, then doc_id
        scores_to_heapify.push_back(std::pair<std::size_t, std::size_t>(value.second, value.first));
    }
    std::vector<std::pair<std::size_t, std::size_t>> top_k_result;
    std::vector<std::size_t> result;
    // use a lambda to compare values

    top_k_result = top_k(scores_to_heapify, k, [](const auto& a, const auto& b) {
        if (a.first != b.first) {return a.first < b.first;}
        else {return a.second > b.second;}
    });
    for (std::pair<std::size_t, std::size_t> r : top_k_result) {
        result.push_back(r.second);
    }
    return result;
}