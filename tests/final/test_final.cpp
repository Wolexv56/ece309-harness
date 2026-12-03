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
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order)
{
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3})
        h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty())
        got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used)
{
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr); // "a" is now the most recent
    c.put("c", 3);                  // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children)
{
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80})
        REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord &r)
                        { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example)
{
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
TEST(pol_rate_limit_window_boundary)
{
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock); // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow); // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow); // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny); // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow); // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins)
{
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
    FixedPolicy *after_ptr = after.get(); // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0); // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message)
{
    DepGraph g;
    for (const char *n : {"a", "b", "c", "d"})
        g.add_node(n);
    g.add_edge("a", "b"); // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d"); // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a"); // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties)
{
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

TEST(heap_empty_operations)
{
    MinHeap<int> h;

    CHECK(h.empty());
    CHECK_THROWS(h.top(), std::out_of_range);
    CHECK_THROWS(h.pop(), std::out_of_range);
}

TEST(heap_top_k_edges)
{
    std::vector<int> items{5, 1, 9, 3, 7};

    CHECK(top_k(items, 0).empty());

    CHECK_EQ(top_k(items, 2),
             (std::vector<int>{9, 7}));

    CHECK_EQ(top_k(items, 10),
             (std::vector<int>{9, 7, 5, 3, 1}));

    std::vector<int> empty;
    CHECK(top_k(empty, 3).empty());
}

TEST(heap_performance)
{
    std::mt19937 rng(309);
    std::vector<int> numbers;

    for (int i = 0; i < 100000; ++i)
    {
        numbers.push_back(static_cast<int>(rng() % 1000000));
    }

    std::vector<int> sorted = numbers;

    auto start = std::chrono::steady_clock::now();
    auto result = top_k(numbers, 10);
    auto end = std::chrono::steady_clock::now();

    double heap_time =
        std::chrono::duration<double, std::milli>(end - start).count();

    start = std::chrono::steady_clock::now();
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    end = std::chrono::steady_clock::now();

    double sort_time =
        std::chrono::duration<double, std::milli>(end - start).count();

    sorted.resize(10);

    CHECK_EQ(result, sorted);

    std::cout << "Top-k time: " << heap_time << " ms\n";
    std::cout << "Full sort time: " << sort_time << " ms\n";
}

TEST(lru_capacity_edges)
{
    LruCache<int, int> zero(0);

    zero.put(1, 10);
    CHECK_EQ(zero.size(), 0u);
    CHECK(!zero.contains(1));

    LruCache<int, int> one(1);

    one.put(1, 10);
    one.put(2, 20);

    CHECK(!one.contains(1));
    CHECK(one.contains(2));
    CHECK_EQ(one.size(), 1u);
}

TEST(lru_update_and_stats)
{
    LruCache<int, int> cache(2);

    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 100);

    CHECK_EQ(cache.size(), 2u);
    CHECK_EQ(cache.stats().evictions, 0u);

    CHECK_EQ(*cache.get(1), 100);
    CHECK(cache.get(3) == nullptr);

    cache.put(3, 30);

    CHECK(!cache.contains(2));
    CHECK_EQ(cache.stats().hits, 1u);
    CHECK_EQ(cache.stats().misses, 1u);
    CHECK_EQ(cache.stats().evictions, 1u);

    cache.clear();

    CHECK_EQ(cache.size(), 0u);
    CHECK_EQ(cache.stats().evictions, 1u);
}

TEST(lru_erase_positions)
{
    LruCache<int, int> cache(5);

    for (int i = 1; i <= 5; ++i)
    {
        cache.put(i, i * 10);
    }

    CHECK(cache.erase(3));
    CHECK_EQ(cache.keys_mru_to_lru(),
             (std::vector<int>{5, 4, 2, 1}));

    CHECK(cache.erase(5));
    CHECK_EQ(cache.keys_mru_to_lru(),
             (std::vector<int>{4, 2, 1}));

    CHECK(cache.erase(1));
    CHECK_EQ(cache.keys_mru_to_lru(),
             (std::vector<int>{4, 2}));

    CHECK(!cache.erase(9));
    CHECK_EQ(cache.stats().evictions, 0u);
}

TEST(bst_duplicate_and_height)
{
    MemoryIndex tree;

    CHECK_EQ(tree.height(), 0u);

    CHECK(tree.insert({50, "first"}));
    CHECK(tree.insert({30, "second"}));
    CHECK(tree.insert({70, "third"}));
    CHECK(tree.insert({20, "fourth"}));

    CHECK(!tree.insert({50, "duplicate"}));

    CHECK_EQ(tree.size(), 4u);
    CHECK_EQ(tree.height(), 3u);

    REQUIRE(tree.find(50) != nullptr);
    CHECK_EQ(tree.find(50)->text, std::string("first"));
}

TEST(bst_remove_cases)
{
    MemoryIndex tree;

    for (std::uint64_t id : {50, 30, 70, 20, 40, 80})
    {
        tree.insert({id, std::to_string(id)});
    }

    CHECK(tree.remove(20));
    CHECK(tree.remove(70));
    CHECK(tree.remove(50));

    CHECK(!tree.remove(99));

    std::vector<std::uint64_t> ids;

    tree.for_each_in_order([&](const MemoryRecord &rec)
                           { ids.push_back(rec.id); });

    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 40, 80}));
    CHECK_EQ(tree.size(), 3u);

    tree.clear();

    CHECK_EQ(tree.size(), 0u);
    CHECK_EQ(tree.height(), 0u);
}

TEST(bst_height_comparison)
{
    MemoryIndex sequential;
    MemoryIndex shuffled;

    std::vector<std::uint64_t> ids;

    for (std::uint64_t i = 1; i <= 1000; ++i)
    {
        ids.push_back(i);
        sequential.insert({i, std::to_string(i)});
    }

    std::mt19937 rng(309);
    std::shuffle(ids.begin(), ids.end(), rng);

    for (auto id : ids)
    {
        shuffled.insert({id, std::to_string(id)});
    }

    CHECK_EQ(sequential.size(), 1000u);
    CHECK_EQ(shuffled.size(), 1000u);

    CHECK_EQ(sequential.height(), 1000u);
    CHECK(shuffled.height() < sequential.height());

    std::cout << "Sequential BST height: "
              << sequential.height() << "\n";

    std::cout << "Shuffled BST height: "
              << shuffled.height() << "\n";
}

TEST(ctx_protected_messages)
{
    std::vector<ContextItem> items{
        {Role::System, 10, false},
        {Role::User, 10, false},
        {Role::Assistant, 10, false},
        {Role::Tool, 10, false},
        {Role::Tool, 10, true},
        {Role::User, 10, false}};

    auto plan = select_context(items, 40, 1);

    CHECK_EQ(plan.keep,
             (std::vector<std::size_t>{0, 1, 4, 5}));

    CHECK_EQ(plan.total_tokens, 40u);
    CHECK(!plan.over_budget);
}

TEST(ctx_over_budget)
{
    std::vector<ContextItem> items{
        {Role::System, 20, false},
        {Role::Tool, 10, false},
        {Role::Assistant, 20, true},
        {Role::User, 20, false}};

    auto plan = select_context(items, 30, 1);

    CHECK_EQ(plan.keep,
             (std::vector<std::size_t>{0, 2, 3}));

    CHECK_EQ(plan.total_tokens, 60u);
    CHECK(plan.over_budget);
}

TEST(pol_individual_decisions)
{
    AllowlistPolicy allowlist({"ls", "git"});
    ArgumentPatternPolicy patterns({";", "sudo", ""});
    ConfirmPolicy confirm({"git"});

    CommandRequest req;
    req.program = "ls";

    CHECK(allowlist.evaluate(req).kind == Decision::Kind::Allow);
    CHECK(patterns.evaluate(req).kind == Decision::Kind::Allow);
    CHECK(confirm.evaluate(req).kind == Decision::Kind::Allow);

    req.program = "git";

    CHECK(confirm.evaluate(req).kind == Decision::Kind::Ask);

    req.program = "rm";

    CHECK(allowlist.evaluate(req).kind == Decision::Kind::Deny);

    req.program = "ls";
    req.args = {";", "echo"};

    CHECK(patterns.evaluate(req).kind == Decision::Kind::Deny);
}

TEST(pol_zero_rate_limit)
{
    ManualClock clock(100);
    RateLimitPolicy policy(0, 10.0, clock);

    CommandRequest req;
    req.program = "ls";

    CHECK(policy.evaluate(req).kind == Decision::Kind::Deny);
    CHECK_EQ(policy.tracked(), 0u);

    clock.advance(20);

    CHECK(policy.evaluate(req).kind == Decision::Kind::Deny);
    CHECK_EQ(policy.tracked(), 0u);
}

TEST(pol_nested_chain)
{
    PolicyChain chain;

    CommandRequest req;
    req.program = "git";

    CHECK(chain.evaluate(req).kind == Decision::Kind::Deny);
    CHECK(!chain.add(nullptr));

    auto nested = std::make_unique<PolicyChain>();

    nested->add(std::make_unique<ConfirmPolicy>(
        std::vector<std::string>{"git"}));

    chain.add(std::move(nested));

    auto decision = chain.evaluate(req);

    CHECK(decision.kind == Decision::Kind::Ask);
    CHECK_EQ(decision.policy, std::string("confirm"));

    chain.add(std::make_unique<FixedPolicy>(
        Decision::Kind::Deny, "blocked"));

    decision = chain.evaluate(req);

    CHECK(decision.kind == Decision::Kind::Deny);
    CHECK_EQ(decision.policy, std::string("blocked"));
}

TEST(graph_cycle_cases)
{
    DepGraph g;

    g.add_node("a");
    g.add_node("b");
    g.add_node("c");

    std::vector<std::string> order;
    std::string error;

    g.add_edge("a", "b");
    g.add_edge("b", "c");

    REQUIRE(g.order_from("a", &order, &error));

    CHECK_EQ(order,
             (std::vector<std::string>{"c", "b", "a"}));

    g.add_edge("c", "a");

    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));

    DepGraph single;
    single.add_node("x");
    single.add_edge("x", "x");

    CHECK(!single.order_from("x", &order, &error));
    CHECK_EQ(error, std::string("cycle: x -> x"));
}

TEST(graph_missing_requirement)
{
    DepGraph g;

    CHECK(g.add_node("a"));
    CHECK(!g.add_node("a"));

    CHECK(g.add_edge("a", "b"));
    CHECK(!g.add_edge("a", "b"));
    CHECK(!g.add_edge("x", "a"));

    std::vector<std::string> order;
    std::string error;

    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("missing: b (required by a)"));

    CHECK(!g.order_from("x", &order, &error));
    CHECK_EQ(error, std::string("unknown: x"));
}

TEST(graph_dependents_order)
{
    DepGraph g;

    for (const char *name : {"a", "b", "c", "d"})
    {
        g.add_node(name);
    }

    g.add_edge("c", "a");
    g.add_edge("b", "a");
    g.add_edge("d", "b");

    CHECK_EQ(g.dependents("a"),
             (std::vector<std::string>{"b", "c", "d"}));

    g.add_edge("a", "d");

    CHECK_EQ(g.dependents("a"),
             (std::vector<std::string>{"b", "c", "d"}));

    CHECK(g.dependents("unknown").empty());
}

TEST(index_duplicate_words)
{
    SkillIndex index;

    index.add(0, "csv csv table");
    index.add(1, "csv report");
    index.add(2, "table format");

    REQUIRE(index.postings("csv") != nullptr);

    CHECK_EQ(*index.postings("csv"),
             (std::vector<std::size_t>{0, 1}));

    CHECK_EQ(index.word_count(), 4u);

    CHECK_EQ(index.search("csv csv table", 3),
             (std::vector<std::size_t>{0, 1, 2}));

    CHECK(index.search("", 3).empty());
    CHECK(index.search("unknown", 3).empty());
    CHECK(index.search("csv", 0).empty());
    CHECK(index.postings("unknown") == nullptr);
}

TEST(index_performance)
{
    for (std::size_t n : {100u, 1000u, 5000u})
    {
        SkillIndex index;
        std::vector<std::string> docs;

        for (std::size_t i = 0; i < n; ++i)
        {
            std::string text = "document report data";

            if (i % 20 == 0)
            {
                text += " csv";
            }

            if (i % 50 == 0)
            {
                text += " table";
            }

            docs.push_back(text);
            index.add(i, text);
        }

        CHECK_EQ(index.search("csv table", 10),
                 linear_search(docs, "csv table", 10));

        const int runs = 100;

        auto start = std::chrono::steady_clock::now();

        for (int i = 0; i < runs; ++i)
        {
            index.search("csv table", 10);
        }

        auto end = std::chrono::steady_clock::now();

        double index_time =
            std::chrono::duration<double, std::milli>(
                end - start)
                .count() /
            runs;

        start = std::chrono::steady_clock::now();

        for (int i = 0; i < runs; ++i)
        {
            linear_search(docs, "csv table", 10);
        }

        end = std::chrono::steady_clock::now();

        double linear_time =
            std::chrono::duration<double, std::milli>(
                end - start)
                .count() /
            runs;

        std::cout << "\nDocuments: " << n << "\n";
        std::cout << "Indexed search: " << index_time << " ms\n";
        std::cout << "Linear search: " << linear_time << " ms\n";
    }
}

int main(int argc, char **argv) { return mt::run_all(argc, argv); }
