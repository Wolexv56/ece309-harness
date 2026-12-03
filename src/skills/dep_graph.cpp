// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"
#include <algorithm>
#include <functional>
#include <queue>
#include <unordered_set>

bool DepGraph::add_node(const std::string &name)
{
    return requires_.emplace(name, std::vector<std::string>{}).second;
}

bool DepGraph::add_edge(const std::string &from, const std::string &to)
{
    auto it = requires_.find(from);

    if (it == requires_.end())
    {
        return false;
    }

    auto &edges = it->second;

    if (std::find(edges.begin(), edges.end(), to) != edges.end())
    {
        return false;
    }

    edges.push_back(to);
    required_by_[to].push_back(from);

    return true;
}

bool DepGraph::has_node(const std::string &name) const
{
    return requires_.find(name) != requires_.end();
}

std::size_t DepGraph::node_count() const noexcept
{
    return requires_.size();
}

const std::vector<std::string> &DepGraph::requirements(const std::string &name) const
{
    static const std::vector<std::string> kNone;

    auto it = requires_.find(name);

    if (it == requires_.end())
    {
        return kNone;
    }

    return it->second;
}

bool DepGraph::order_from(const std::string &root,
                          std::vector<std::string> *out,
                          std::string *error) const
{
    out->clear();

    if (!has_node(root))
    {
        *error = "unknown: " + root;
        return false;
    }

    std::unordered_map<std::string, int> color;
    std::vector<std::string> path;

    std::function<bool(const std::string &)> dfs;

    dfs = [&](const std::string &node) -> bool
    {
        color[node] = 1;
        path.push_back(node);

        for (const auto &next : requirements(node))
        {
            if (!has_node(next))
            {
                *error = "missing: " + next +
                         " (required by " + node + ")";
                return false;
            }

            if (color[next] == 1)
            {
                *error = "cycle: ";

                auto it = std::find(path.begin(), path.end(), next);

                for (; it != path.end(); ++it)
                {
                    *error += *it + " -> ";
                }

                *error += next;
                return false;
            }

            if (color[next] == 0)
            {
                if (!dfs(next))
                {
                    return false;
                }
            }
        }

        path.pop_back();
        color[node] = 2;
        out->push_back(node);

        return true;
    };

    return dfs(root);
}

std::vector<std::string> DepGraph::dependents(const std::string &name) const
{
    std::vector<std::string> result;
    std::unordered_set<std::string> visited;
    std::queue<std::string> pending;

    visited.insert(name);
    pending.push(name);

    while (!pending.empty())
    {
        std::size_t level_size = pending.size();
        std::vector<std::string> level;

        for (std::size_t i = 0; i < level_size; ++i)
        {
            std::string current = pending.front();
            pending.pop();

            auto it = required_by_.find(current);

            if (it == required_by_.end())
            {
                continue;
            }

            for (const auto &next : it->second)
            {
                if (visited.insert(next).second)
                {
                    level.push_back(next);
                    pending.push(next);
                }
            }
        }

        std::sort(level.begin(), level.end());

        for (const auto &node : level)
        {
            result.push_back(node);
        }
    }

    return result;
}
