#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <string>
#include <vector>
#include "InfiniteES/BFS/posets/BFSPosetGenerator.h"
#include "InfiniteES/BFS/posets/BundleBFSPosetTracker.h"
#include "../BFSTraceOrderAssertions.h"

using namespace testing;

namespace
{
    // Define simple mock getters for testing the tracker logic
    auto no_bundles = [](const std::string &) -> std::vector<std::vector<std::string>>
    { return {}; };
    auto no_succ = [](const std::string &) -> std::vector<std::string>
    { return {}; };
    auto no_conf = [](const std::string &) -> std::vector<std::string>
    { return {}; };
}

TEST(BundleBFSPosetTrackerTest, InitialRegistrationAndMissingCounts)
{
    // Event 'e' is enabled by bundles {a, b} AND {c}
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e")
            return {{"a", "b"}, {"c"}};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(no_succ), decltype(no_conf)>
        tracker(get_bundles, no_succ, no_conf);

    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");
    tracker.register_discovered_node("c");

    // It should not be enabled initially because neither bundle is satisfied
    EXPECT_FALSE(tracker.is_enabled("e"));
}

TEST(BundleBFSPosetTrackerTest, FireAndPropagateBundleEnabling)
{
    // 'e' enabled by bundles {a, b} AND {c}
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e")
            return {{"a", "b"}, {"c"}};
        return {};
    };
    // 'a' and 'c' both lead to 'e'
    auto get_succ = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a" || n == "c")
            return {"e"};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_succ), decltype(no_conf)>
        tracker(get_bundles, get_succ, no_conf);

    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");
    tracker.register_discovered_node("c");

    // Firing 'a' satisfies the first bundle {a, b}, but 'e' still needs the bundle {c} to be satisfied
    auto [predecessors, newly_enabled] = tracker.fire_and_propagate("a");
    EXPECT_TRUE(newly_enabled.empty());
    EXPECT_TRUE(predecessors.empty());
    EXPECT_FALSE(tracker.is_enabled("e"));

    // Firing 'c' satisfies the second bundle. Now all bundles are satisfied.
    auto [predecessors2, newly_enabled2] = tracker.fire_and_propagate("c");
    EXPECT_THAT(newly_enabled2, ElementsAre("e"));
    EXPECT_THAT(predecessors2, ElementsAre());
    EXPECT_TRUE(tracker.is_enabled("e"));
}

TEST(BundleBFSPosetTrackerTest, DoesNotReportAnAlreadyEnabledSuccessorAgain)
{
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"a", "b"}};
        return {};
    };
    auto successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "b") return {"d"};
        return {};
    };
    BundleBFSPosetTracker<std::string, decltype(bundles), decltype(successors), decltype(no_conf)>
        tracker(bundles, successors, no_conf);
    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");

    auto [preds_a, enabled_a] = tracker.fire_and_propagate("a");
    EXPECT_THAT(enabled_a, ElementsAre("d"));

    auto [preds_b, enabled_b] = tracker.fire_and_propagate("b");
    EXPECT_THAT(enabled_b, ElementsAre());
    EXPECT_TRUE(tracker.is_enabled("d"));

    auto [preds_d, enabled_d] = tracker.fire_and_propagate("d");
    EXPECT_THAT(preds_d, ElementsAre("a"));
    EXPECT_THAT(enabled_d, ElementsAre());
}

TEST(BundleBFSPosetTrackerTest, ConflictVaporization)
{
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e")
            return {{"a"}};
        return {};
    };
    auto get_succ = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a")
            return {"e"};
        return {};
    };
    // 'x' is in conflict with 'e'
    auto get_conf = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "x")
            return {"e"};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_succ), decltype(get_conf)>
        tracker(get_bundles, get_succ, get_conf);

    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");
    tracker.register_discovered_node("c");

    // First enable e and give it a pending predecessor witness.
    auto [predecessors_a, newly_enabled_a] = tracker.fire_and_propagate("a");
    EXPECT_THAT(newly_enabled_a, ElementsAre("e"));
    EXPECT_THAT(tracker.register_discovered_node("e").fired_predecessors, ElementsAre("a"));

    // Firing x inhibits e; its pending predecessor vector is now unnecessary.
    tracker.fire_and_propagate("x");
    EXPECT_FALSE(tracker.is_enabled("e"));
    auto &inhibited_state = tracker.register_discovered_node("e");
    EXPECT_TRUE(inhibited_state.get_inhibited());
    EXPECT_TRUE(inhibited_state.fired_predecessors.empty());
}

TEST(BundleBFSPosetTrackerTest, SelfCleanupAfterFire)
{
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e")
            return {{"a"}};
        return {};
    };
    auto get_succ = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a")
            return {"e"};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_succ), decltype(no_conf)>
        tracker(get_bundles, get_succ, no_conf);

    tracker.register_discovered_node("a");
    tracker.register_discovered_node("b");
    tracker.register_discovered_node("c");

    tracker.fire_and_propagate("a");
    EXPECT_TRUE(tracker.is_enabled("e"));

    // Firing 'e' itself should remove it from the watch list
    tracker.fire_and_propagate("e");
    EXPECT_FALSE(tracker.is_enabled("e"));
}

TEST(BundleBFSPosetTrackerTest, HandlesEnablingCycles)
{
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e")
            return {{"a"}};
        if (n == "a")
            return {{"e"}};
        return {};
    };

    auto get_succ = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a")
            return {"e"};
        if (n == "e")
            return {"a"};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_succ), decltype(no_conf)>
        tracker(get_bundles, get_succ, no_conf);

    tracker.register_discovered_node("a");

    EXPECT_FALSE(tracker.is_enabled("a"));
    EXPECT_FALSE(tracker.is_enabled("e"));
}

TEST(BundleBFSPosetTrackerTest, HandlesConflictsWithSuccessors)
{
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e")
            return {{"a"}};
        return {};
    };

    auto get_succ = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a")
            return {"e"};
        return {};
    };

    auto conflicts = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "a")
            return {"e"};
        if (n == "e")
            return {"a"};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_succ), decltype(conflicts)>
        tracker(get_bundles, get_succ, conflicts);

    tracker.register_discovered_node("a");

    EXPECT_TRUE(tracker.is_enabled("a"));
    EXPECT_FALSE(tracker.is_enabled("e"));

    auto [predecessors, newly_enabled] = tracker.fire_and_propagate("a");
    EXPECT_THAT(newly_enabled, ElementsAre());
    EXPECT_FALSE(tracker.is_enabled("e"));
}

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

TEST(BundleBFSPosetTrackerTest, ProducesExpectedBundlePosets)
{
    std::vector<std::string> events = {"e1", "e2", "e3", "e4", "e5"};

    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e4")
        {
            return {
                {"e1", "e2"},
                {"e3", "e2"}};
        }
        if( n == "e5")
        {
            return {
                {"e4"}};
        }
        return {};
    };

    auto get_successors = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e1")
            return {"e4"};
        if (n == "e2")
            return {"e4"};
        if (n == "e3")
            return {"e4"};
        if (n == "e4")
            return {"e5"};
        return {};
    };

    auto get_conflicts = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e1")
            return {"e2"};
        if (n == "e2")
            return {"e1", "e3"};
        if (n == "e3")
            return {"e2"};
        return {};
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_successors), decltype(get_conflicts)> tracker(get_bundles, get_successors, get_conflicts);
    auto generator = exploreInfiniteHybridBFSPosets(std::vector<std::string>{"e1", "e2", "e3"}, tracker);

    std::vector<Poset<std::string>> posets;
    while (generator.next())
    {
        posets.push_back(generator.get_value());
    }

    auto expected = std::vector<Poset<std::string>>{
        {},
        {{"e1"}, {}},
        {{"e3"}, {}},
        {{"e2"}, {}},
        {{"e1", "e3"}, {}}, //trace e1,e3
        {{"e1", "e3"}, {}}, //trace e3,e1
        {{"e2", "e4"}, {{"e2", "e4"}}},
        {{"e1", "e3", "e4"}, {{"e1", "e4"}, {"e3", "e4"}}}, //e3,e1,e4
        {{"e1", "e3", "e4"}, {{"e1", "e4"}, {"e3", "e4"}}}, //e1,e3,e4
        {{"e1", "e3", "e4", "e5"}, {{"e1", "e4"}, {"e3", "e4"}, {"e4", "e5"}}}, //e1,e3,e4,e5
        {{"e1", "e3", "e4", "e5"}, {{"e1", "e4"}, {"e3", "e4"}, {"e4", "e5"}}}, //e3,e1,e4,e5
        {{"e2", "e4", "e5"}, {{"e2", "e4"}, {"e4", "e5"}}}, //trace e2,e4,e5
    };
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected)) << "The generated posets do not match the expected posets:\nExpected: " << posetsToString(expected) << "\nActual: " << posetsToString(posets);
    EXPECT_TRUE(has_breadth_first_trace_order(posets | std::views::transform([](const Poset<std::string> &p) { return p.events; })));
}

TEST(BundleBFSPosetTrackerTest, DoesNotDuplicatePosetWhenAlreadyEnabledSuccessorIsVisited)
{
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"c"}};
        return {};
    };
    auto successors = [](const std::string &event) -> std::vector<std::string>
    {
        // a can notify d again, but it is not a member of d's enabling bundle.
        if (event == "a" || event == "c") return {"d"};
        return {};
    };
    using Tracker = BundleBFSPosetTracker<std::string, decltype(bundles), decltype(successors), decltype(no_conf)>;
    auto generator = exploreInfiniteHybridBFSPosets(std::vector<std::string>{"a", "c"}, Tracker(bundles, successors, no_conf));

    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"a"}, {}}, {{"c"}, {}},
        {{"a", "c"}, {}}, {{"a", "c"}, {}},
        {{"c", "d"}, {{"c", "d"}}},
        {{"a", "c", "d"}, {{"c", "d"}}},
        {{"a", "c", "d"}, {{"c", "d"}}},
        {{"a", "c", "d"}, {{"c", "d"}}}};
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected))
        << "The generated posets do not match the expected posets:\nExpected: " << posetsToString(expected)
        << "\nActual: " << posetsToString(posets);
}

TEST(BundleBFSPosetTrackerTest, ProducesExpectedExtendedBundleTraces)
{
    std::vector<std::string> events = {"e1", "e2", "e3", "e4"};
    //e4 depends on e1 OR e2, where e1#e2 and e1->e3
    auto get_bundles = [](const std::string &n) -> std::vector<std::vector<std::string>>
    {
        if (n == "e4")
        {
            return {
                {"e1", "e2"}};
        }
        return {};
    };

    auto get_successors = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e1")
            return {"e4"};
        if (n == "e2")
            return {"e4"};
        return {};
    };

    auto get_inhibited_by = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e1")
            return {"e2"};
        if (n == "e2")
            return {"e1"};
        if (n == "e3")
            return {"e1"};
        return {};
    };

    auto expected = std::vector<Poset<std::string>>{
        {},
        {{"e1"},{}},
        {{"e3"},{}},
        {{"e2"},{}},
        {{"e1", "e3"},{{"e1", "e3"}}}, //{"e3", "e1"}, not valid because e3 inhibits e1
        {{"e2", "e3"},{}},
        {{"e2", "e3"},{}},  // for the trace "e3", "e2"
        {{"e2", "e4"}, {{"e2", "e4"}}},
        {{"e1", "e4"}, {{"e1", "e4"}}},
        {{"e1", "e3", "e4"}, {{"e1", "e3"}, {"e1", "e4"}}},
        {{"e1", "e3", "e4"}, {{"e1", "e3"}, {"e1", "e4"}}},     //e1,e4,e3 trace
        {{"e2", "e3", "e4"}, {{"e2", "e4"}}},
        {{"e2", "e3", "e4"}, {{"e2", "e4"}}},   //e2,e4,e3 trace
        {{"e2", "e3", "e4"}, {{"e2", "e4"}}},   //e3,e2,e4 trace
    };

    BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_successors), decltype(get_inhibited_by)> tracker(get_bundles, get_successors, get_inhibited_by);
    auto generator = exploreInfiniteHybridBFSPosets(std::vector<std::string>{"e1", "e2", "e3"}, tracker);

    std::vector<Poset<std::string>> posets;
    while (generator.next())
    {
        posets.push_back(generator.get_value());
    }
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected)) << "The generated posets do not match the expected posets:\nExpected: " << posetsToString(expected) << "\nActual: " << posetsToString(posets);
    EXPECT_TRUE(has_breadth_first_trace_order(posets | std::views::transform([](const Poset<std::string> &p) { return p.events; })));
}
