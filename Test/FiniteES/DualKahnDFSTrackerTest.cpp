#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <algorithm>
#include <string>
#include <vector>

#include "FiniteES/DFS/BundleKahnDFSTracker.h"
#include "FiniteES/DFS/DFSTraceGenerator.h"

using testing::UnorderedElementsAreArray;

TEST(DualKahnDFSTrackerTest, CompatibleBundleMembersSatisfyTheirBundleOnlyOnce)
{
    const std::vector<std::string> events{"a", "b", "x", "d"};
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"a", "b"}, {"x"}};
        return {};
    };
    auto no_inhibited = [](const std::string &) -> std::vector<std::string>
    {
        return {};
    };

    DualKahnDFSTracker tracker(events, bundles, no_inhibited);
    EXPECT_TRUE(tracker.is_enabled("a"));
    EXPECT_TRUE(tracker.is_enabled("b"));
    EXPECT_TRUE(tracker.is_enabled("x"));
    EXPECT_FALSE(tracker.is_enabled("d"));

    tracker.push("a");
    EXPECT_TRUE(tracker.is_enabled("b"));
    tracker.push("b");

    // Firing both compatible members satisfies {a,b} once, so d still needs x.
    EXPECT_FALSE(tracker.is_enabled("d"));
    tracker.push("x");
    EXPECT_TRUE(tracker.is_enabled("d"));

    // Backtracking restores the independent bundle condition.
    tracker.pop("x");
    EXPECT_FALSE(tracker.is_enabled("d"));
    tracker.push("x");
    EXPECT_TRUE(tracker.is_enabled("d"));
}

TEST(DualKahnDFSTrackerTest, InhibitionRemainsIndependentOfBundleCompatibility)
{
    const std::vector<std::string> events{"a", "b", "d"};
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"a", "b"}};
        return {};
    };
    auto inhibited = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "b") return {"d"};
        return {};
    };

    DualKahnDFSTracker tracker(events, bundles, inhibited);
    tracker.push("a");
    EXPECT_TRUE(tracker.is_enabled("d"));

    // b is compatible with a, but independently inhibits d when it fires.
    tracker.push("b");
    EXPECT_FALSE(tracker.is_enabled("d"));
    tracker.pop("b");
    EXPECT_TRUE(tracker.is_enabled("d"));
    tracker.pop("a");
    EXPECT_FALSE(tracker.is_enabled("d"));
}

TEST(DualKahnDFSTrackerTest, GeneratesAllFiniteTracesWithoutRepeatingEvents)
{
    const std::vector<std::string> events{"a", "b", "x", "d"};
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"a", "b"}, {"x"}};
        return {};
    };
    auto no_inhibited = [](const std::string &) -> std::vector<std::string>
    {
        return {};
    };

    auto tracker_factory = getDualKahnDFSTrackerFactory(bundles, no_inhibited);
    auto engine = getFiniteDFSTraceGenFactory(tracker_factory)(events);
    auto generator = engine();

    std::vector<std::vector<std::string>> traces;
    while (generator.next())
        traces.push_back(generator.move_value().path);

    const std::vector<std::vector<std::string>> expected{
        {},
        {"a"}, {"b"}, {"x"},
        {"a", "b"}, {"a", "x"}, {"b", "a"}, {"b", "x"}, {"x", "a"}, {"x", "b"},
        {"a", "b", "x"}, {"a", "x", "b"}, {"b", "a", "x"}, {"b", "x", "a"},
        {"x", "a", "b"}, {"x", "b", "a"},
        {"a", "x", "d"}, {"x", "a", "d"}, {"b", "x", "d"}, {"x", "b", "d"},
        {"a", "b", "x", "d"}, {"a", "x", "b", "d"}, {"b", "a", "x", "d"},
        {"b", "x", "a", "d"}, {"x", "a", "b", "d"}, {"x", "b", "a", "d"},
        {"a", "x", "d", "b"}, {"x", "a", "d", "b"}, {"b", "x", "d", "a"}, {"x", "b", "d", "a"}};

    EXPECT_THAT(traces, UnorderedElementsAreArray(expected));
    for (const auto &trace : traces)
        EXPECT_LE(std::ranges::count(trace, "d"), 1);
}
