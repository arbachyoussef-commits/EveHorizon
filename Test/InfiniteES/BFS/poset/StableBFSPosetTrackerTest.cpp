#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <string>
#include <vector>
#include "InfiniteES/BFS/posets/BFSPosetGenerator.h"
#include "InfiniteES/BFS/posets/StableBFSPosetTracker.h"
#include "../BFSTraceOrderAssertions.h"

using namespace testing;

namespace
{
    auto no_successors = [](const std::string &) -> std::vector<std::string>
    { return {}; };
    auto no_conflicts = [](const std::string &) -> std::vector<std::string>
    { return {}; };

    std::string posetToString(const Poset<std::string> &poset)
    {
        std::string result = "{";
        for (const auto &event : poset.events)
        {
            result += event + ",";
        }
        result += "}, ";

        for(const auto &rel : poset.order)
        {
            result += rel.first + "->" + rel.second + ",";
        }
        
        return result;
    }
    std::string posetsToString(const std::vector<Poset<std::string>> &posets)
    {
        std::string result;
        for (const auto &poset : posets)
        {
            result += posetToString(poset) + "\n";
        }
        return result;
    }
}


TEST(StableBFSPosetTrackerTest, InitialRegistrationAndMissingCounts)
{
    auto get_histories = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e") return {{"a", "b"}, {"c"}};
        return {};
    };
    StableBFSPosetTracker<std::string, decltype(get_histories), decltype(no_successors), decltype(no_conflicts)> tracker(get_histories, no_successors, no_conflicts);

    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");
    tracker.register_discovered_node("c");
    tracker.register_discovered_node("e");
    EXPECT_FALSE(tracker.is_enabled("e"));
}

TEST(StableBFSPosetTrackerTest, StableOrAndEnablingRecordsTheChosenHistory)
{
    auto get_histories = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e") return {{"a", "b"}, {"c"}};
        return {{}};    //Rooted events with one empty enabling set
    };
    auto get_successors = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a" || n == "b" || n == "c") return {"e"};
        return {};
    };
    StableBFSPosetTracker<std::string, decltype(get_histories), decltype(get_successors), decltype(no_conflicts)> tracker(get_histories, get_successors, no_conflicts);

    for (const auto *event : {"a", "b", "c"}) tracker.register_discovered_node(event);
    tracker.register_discovered_node("e");
    EXPECT_TRUE(tracker.fire_and_propagate("a").newly_enabled.empty());
    EXPECT_FALSE(tracker.is_enabled("e"));

    auto [preds_b, enabled_b] = tracker.fire_and_propagate("b");
    EXPECT_THAT(preds_b, ElementsAre());
    EXPECT_THAT(enabled_b, ElementsAre("e"));
    EXPECT_TRUE(tracker.is_enabled("e"));

    auto [preds_e, enabled_e] = tracker.fire_and_propagate("e");
    EXPECT_THAT(preds_e, UnorderedElementsAre("a", "b"));
    EXPECT_THAT(enabled_e, ElementsAre());
}

TEST(StableBFSPosetTrackerTest, DoesNotReportAnAlreadyEnabledSuccessorAgain)
{
    auto histories = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"a", "b"}, {"c"}};
        return {{}};
    };
    auto successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "b" || event == "c") return {"d"};
        return {};
    };
    auto conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "b") return {"c"};
        if (event == "c") return {"b"};
        return {};
    };
    StableBFSPosetTracker<std::string, decltype(histories), decltype(successors), decltype(conflicts)>
        tracker(histories, successors, conflicts);
    for (const auto *event : {"a", "b", "c"}) tracker.register_discovered_node(event);

    auto [preds_c, enabled_c] = tracker.fire_and_propagate("c");
    EXPECT_THAT(enabled_c, ElementsAre("d"));
    EXPECT_TRUE(tracker.is_enabled("d"));

    auto [preds_a, enabled_a] = tracker.fire_and_propagate("a");
    EXPECT_THAT(enabled_a, ElementsAre());
    EXPECT_TRUE(tracker.is_enabled("d"));
}

TEST(StableBFSPosetTrackerTest, ConflictInhibitsAnOtherwiseEnabledSuccessor)
{
    auto get_histories = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e") return {{"a"}};
        return {{}};    //Rooted events with one empty enabling set
    };
    auto get_successors = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a") return {"e"};
        return {};
    };
    auto conflicts = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a") return {"e"};
        if (n == "e") return {"a"};
        return {};
    };
    StableBFSPosetTracker<std::string, decltype(get_histories), decltype(get_successors), decltype(conflicts)> tracker(get_histories, get_successors, conflicts);

    tracker.register_discovered_node("a");
    EXPECT_TRUE(tracker.is_enabled("a"));
    EXPECT_FALSE(tracker.is_enabled("e"));
    auto [preds, newly_enabled] = tracker.fire_and_propagate("a");
    EXPECT_THAT(preds, ElementsAre());
    EXPECT_THAT(newly_enabled, ElementsAre());
    EXPECT_FALSE(tracker.is_enabled("e"));

    auto &inhibited_state = tracker.register_discovered_node("e");
    EXPECT_TRUE(inhibited_state.get_inhibited());
    EXPECT_TRUE(inhibited_state.missing_counts_per_set.empty());
}

TEST(StableBFSPosetTrackerTest, InhibitionSetterClearsEnablingCounters)
{
    auto histories = [](const std::string &) -> std::vector<std::vector<std::string>> { return {}; };
    using Tracker = StableBFSPosetTracker<std::string, decltype(histories), decltype(no_successors), decltype(no_conflicts)>;
    Tracker::EventState state;
    state.missing_counts_per_set = {2, 1};

    EXPECT_FALSE(state.get_inhibited());
    state.set_inhibited();

    EXPECT_TRUE(state.get_inhibited());
    EXPECT_TRUE(state.missing_counts_per_set.empty());
    EXPECT_FALSE(state.is_enabled());
}

TEST(StableBFSPosetTrackerTest, HandlesEnablingCycles)
{
    auto histories = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "a") return {{"e"}};
        if (n == "e") return {{"a"}};
        return {};
    };
    auto successors = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a") return {"e"};
        if (n == "e") return {"a"};
        return {};
    };
    StableBFSPosetTracker<std::string, decltype(histories), decltype(successors), decltype(no_conflicts)> tracker(histories, successors, no_conflicts);
    tracker.register_discovered_node("a");
    EXPECT_FALSE(tracker.is_enabled("a"));
    EXPECT_FALSE(tracker.is_enabled("e"));
}

TEST(StableBFSPosetTrackerTest, GeneratesPosetsWithStableAlternativeHistories)
{
    // d is enabled by either {a,b} or {c}; b and c conflict, so both histories
    // can occur on different branches. The recorded order edges must come from
    // the first satisfied history on each branch.
    auto histories = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "d") return {{"a", "b"}, {"c"}};
        return {{}};    //Rooted events with one empty enabling set
    };
    auto successors = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a" || n == "b" || n == "c") return {"d"};
        return {};
    };
    auto conflicts = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "b") return {"c"};
        if (n == "c") return {"b"};
        return {};
    };
    using Tracker = StableBFSPosetTracker<std::string, decltype(histories), decltype(successors), decltype(conflicts)>;
    auto generator = exploreInfiniteHybridBFSPosets(std::vector<std::string>{"a", "b", "c"}, Tracker(histories, successors, conflicts));

    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"a"}, {}}, {{"b"}, {}}, {{"c"}, {}},
        {{"c", "d"}, {{"c", "d"}}}, //for c,d trace
        {{"a", "b"}, {}}, {{"a", "b"}, {}}, //for a,b and b,a traces
        {{"a", "c"}, {}}, {{"a", "c"}, {}},   //for c,a and a,c traces
        {{"a", "b", "d"}, {{"a", "d"}, {"b", "d"}}}, //a,b,d trace
        {{"a", "b", "d"}, {{"a", "d"}, {"b", "d"}}}, //b,a,d trace
        {{"a", "c", "d"}, {{"c", "d"}}}, //a,c,d trace
        {{"a", "c", "d"}, {{"c", "d"}}}, //c,a,d trace
        {{"a", "c", "d"}, {{"c", "d"}}} //c,d,a trace
    };
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected)) << "The generated posets do not match the expected posets:\nExpected: " << posetsToString(expected) << "\nActual: " << posetsToString(posets);
    EXPECT_TRUE(has_breadth_first_trace_order(posets | std::views::transform([](const Poset<std::string> &p) { return p.events; })));
}
