// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

void SkillIndex::add(std::size_t doc_id, std::string_view text)
{
    for (const auto &word : unique_tokens(text))
    {
        postings_[word].push_back(doc_id);
    }
}

const std::vector<std::size_t> *SkillIndex::postings(std::string_view word) const
{
    auto it = postings_.find(std::string(word));

    if (it == postings_.end())
    {
        return nullptr;
    }

    return &it->second;
}

std::size_t SkillIndex::word_count() const noexcept
{
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const
{
    if (k == 0)
    {
        return {};
    }

    std::unordered_map<std::size_t, std::size_t> score;

    for (const auto &word : unique_tokens(query))
    {
        const auto *docs = postings(word);

        if (docs != nullptr)
        {
            for (std::size_t id : *docs)
            {
                ++score[id];
            }
        }
    }

    std::vector<std::pair<std::size_t, std::size_t>> ranked;

    for (const auto &entry : score)
    {
        ranked.push_back({entry.second, entry.first});
    }

    auto less = [](const auto &a, const auto &b)
    {
        if (a.first != b.first)
        {
            return a.first < b.first;
        }

        return a.second > b.second;
    };

    auto best = top_k(ranked, k, less);

    std::vector<std::size_t> result;

    for (const auto &entry : best)
    {
        result.push_back(entry.second);
    }

    return result;
}
