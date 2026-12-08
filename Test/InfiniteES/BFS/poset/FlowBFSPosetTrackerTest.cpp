#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "InfiniteES/BFS/posets/BFSPosetGenerator.h"
#include "InfiniteES/BFS/posets/FlowBFSPosetTracker.h"
#include "../BFSTraceOrderAssertions.h"

using namespace testing;

TEST(FlowBFSPosetTrackerTest, ReturnsAllCausalPredecessorsWhenEventFires)
{
    auto get_predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e") return {"a", "b", "c"};
        return {};
    };
    auto get_successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "b" || event == "c") return {"e"};
        return {};
    };
    auto get_conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "c") return {"b"};
        if (event == "b") return {"a", "c"};
        return {};
    };

    using Tracker = FlowBFSPosetTracker<std::string, decltype(get_predecessors), decltype(get_successors), decltype(get_conflicts)>;
    Tracker tracker(get_predecessors, get_successors, get_conflicts);
    for (const auto *event : {"a", "b", "c"}) tracker.register_discovered_node(event);

    std::vector<std::string> newly_enabled;
    auto result = tracker.fire_and_propagate("b", newly_enabled);
    EXPECT_THAT(result, IsEmpty());
    EXPECT_THAT(newly_enabled, ElementsAre("e"));
    EXPECT_TRUE(tracker.is_enabled("e"));

    result = tracker.fire_and_propagate("e", newly_enabled);
    EXPECT_THAT(result, UnorderedElementsAre("a", "b", "c"));
    EXPECT_THAT(newly_enabled, IsEmpty());
}

TEST(FlowBFSPosetTrackerTest, ProjectsUnfiredCausalPredecessorsFromPosets)
{
    // e has causal predecessors {a, b, c}. Conflicts let b alone, or a and c,
    // satisfy flow enabling, so the other causal predecessors must be projected out.
    auto get_predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e") return {"a", "b", "c"};
        return {};
    };
    auto get_successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "b" || event == "c") return {"e"};
        return {};
    };
    auto get_conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "c") return {"b"};
        if (event == "b") return {"a", "c"};
        return {};
    };

    using Tracker = FlowBFSPosetTracker<std::string, decltype(get_predecessors), decltype(get_successors), decltype(get_conflicts)>;
    auto generator = exploreInfiniteHybridBFSPosets(std::vector<std::string>{"a", "b", "c"},
                                                     Tracker(get_predecessors, get_successors, get_conflicts));

    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"a"}, {}},
        {{"b"}, {}},
        {{"c"}, {}},
        {{"a", "c"}, {}},
        {{"a", "c"}, {}},
        {{"b", "e"}, {{"b", "e"}}},
        {{"a", "c", "e"}, {{"a", "e"}, {"c", "e"}}},    //a,c,e trace
        {{"a", "c", "e"}, {{"a", "e"}, {"c", "e"}}},    //c,a,e trace
    };

    ASSERT_THAT(posets, UnorderedElementsAreArray(expected));
    EXPECT_TRUE(has_breadth_first_trace_order(posets | std::views::transform(
                                                    [](const Poset<std::string> &poset) { return poset.events(); })));
}
