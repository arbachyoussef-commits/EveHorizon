#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "InfiniteES/BFS/posets/BFSPosetGenerator.h"
#include "InfiniteES/BFS/posets/PrimeBFSPosetTracker.h"
#include "../BFSTraceOrderAssertions.h"

using namespace testing;

TEST(PrimeBFSPosetTrackerTest, ReturnsCausalPredecessorsWhenEventFires)
{
    auto predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e") return {"a", "b"};
        return {};
    };
    auto successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "b") return {"e"};
        return {};
    };
    auto inhibited = [](const std::string &) -> std::vector<std::string>
    { return {}; };

    using Tracker = PrimePosetBFSTracker<std::string, decltype(predecessors), decltype(successors), decltype(inhibited)>;
    Tracker tracker(predecessors, successors, inhibited);
    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");

    auto result_a = tracker.fire_and_propagate("a");
    EXPECT_THAT(result_a.predecessors, IsEmpty());
    EXPECT_THAT(result_a.newly_enabled, IsEmpty());

    auto result_b = tracker.fire_and_propagate("b");
    EXPECT_THAT(result_b.predecessors, IsEmpty());
    EXPECT_THAT(result_b.newly_enabled, ElementsAre("e"));
    EXPECT_TRUE(tracker.is_enabled("e"));

    auto result_e = tracker.fire_and_propagate("e");
    EXPECT_THAT(result_e.predecessors, UnorderedElementsAre("a", "b"));
    EXPECT_THAT(result_e.newly_enabled, IsEmpty());
}

TEST(PrimeBFSPosetTrackerTest, InhibitionDoesNotBecomeCausalPredecessorship)
{
    auto predecessors = [](const std::string &) -> std::vector<std::string>
    { return {}; };
    auto successors = [](const std::string &) -> std::vector<std::string>
    { return {}; };
    auto inhibited = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a") return {"b"};
        return {};
    };

    using Tracker = PrimePosetBFSTracker<std::string, decltype(predecessors), decltype(successors), decltype(inhibited)>;
    Tracker tracker(predecessors, successors, inhibited);
    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");

    auto result = tracker.fire_and_propagate("a");
    EXPECT_THAT(result.predecessors, IsEmpty());
    EXPECT_THAT(result.newly_enabled, IsEmpty());
    EXPECT_FALSE(tracker.is_enabled("b"));
}

TEST(PrimeBFSPosetTrackerTest, GeneratesCausalityPosetsForEachBFSRun)
{
    auto predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e3") return {"e1", "e2"};
        return {};
    };
    auto successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e1" || event == "e2") return {"e3"};
        return {};
    };
    auto inhibited = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e1") return {"e4"};
        if (event == "e4") return {"e1"};
        return {};
    };

    using Tracker = PrimePosetBFSTracker<std::string, decltype(predecessors), decltype(successors), decltype(inhibited)>;
    auto generator = exploreInfiniteHybridBFSPosets(std::vector<std::string>{"e1", "e2", "e4"},
                                                     Tracker(predecessors, successors, inhibited));

    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"e1"}, {}},
        {{"e2"}, {}},
        {{"e4"}, {}},
        {{"e2", "e4"}, {}},
        {{"e2", "e4"}, {}},
        {{"e1", "e2"}, {}},
        {{"e1", "e2"}, {}},
        {{"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}},
        {{"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}},
    };

    ASSERT_THAT(posets, UnorderedElementsAreArray(expected));
    EXPECT_TRUE(has_breadth_first_trace_order(posets | std::views::transform(
                                                    [](const Poset<std::string> &poset) { return poset.events(); })));
}
