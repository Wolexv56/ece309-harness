// src/policy/policy_chain.cpp — YOU IMPLEMENT. Spec §5.3.

#include "policy/policy_chain.h"

#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child)
{
    if (child == nullptr)
    {
        return false;
    }

    children_.push_back(std::move(child));

    return true;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest &req)
{
    if (children_.empty())
    {
        return Decision::deny("Policy chain is empty", name());
    }

    Decision result = Decision::allow("All policies allowed", name());

    for (const auto &child : children_)
    {
        Decision decision = child->evaluate(req);

        if (decision.kind == Decision::Kind::Deny)
        {
            return decision;
        }

        if (decision.kind == Decision::Kind::Ask &&
            result.kind == Decision::Kind::Allow)
        {
            result = decision;
        }
    }

    return result;
}
