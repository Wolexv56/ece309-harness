// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

ContextPlan select_context(const std::vector<ContextItem> &items,
                           std::size_t budget, std::size_t keep_recent)
{
    ContextPlan plan;
    std::vector<bool> keep(items.size(), true);

    MinHeap<std::pair<int, std::size_t>> heap;

    std::size_t recent_start = 0;

    if (keep_recent < items.size())
    {
        recent_start = items.size() - keep_recent;
    }

    for (std::size_t i = 0; i < items.size(); ++i)
    {
        plan.total_tokens += items[i].tokens;

        if (items[i].role != Role::System &&
            !items[i].pinned && i < recent_start)
        {
            heap.push({drop_rank(items[i].role), i});
        }
    }

    while (plan.total_tokens > budget && !heap.empty())
    {
        std::size_t index = heap.pop().second;

        keep[index] = false;
        plan.total_tokens -= items[index].tokens;
    }

    for (std::size_t i = 0; i < items.size(); ++i)
    {
        if (keep[i])
        {
            plan.keep.push_back(i);
        }
    }

    plan.over_budget = plan.total_tokens > budget;

    return plan;
}
