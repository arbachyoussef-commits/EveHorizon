#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <algorithm>
#include <string>
#include <vector>

#include "InfiniteES/BFS/BFSTraceGenerator.h"
#include "InfiniteES/BFS/BundleBFSTracker.h"

TEST(DualESBFSTrackerTest, CompatibleBundleMembersDoNotSatisfyTwoConditions)
{
    // d needs one member of {a, b} and the independent condition {x}.
    // a and b are compatible: the inhibition relation is empty.
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "d") return {{"a", "b"}, {"x"}};
        return {};
    };
    auto successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "a" || event == "b" || event == "x") return {"d"};
        return {};
    };
    auto no_inhibition = [](const std::string &) -> std::vector<std::string>
    {
        return {};
    };

    using Tracker = DualBFSTracker<std::string, decltype(bundles), decltype(successors), decltype(no_inhibition)>;
    auto engine = getInfiniteBFSTraceGenFactory(std::vector<std::string>{"a", "b", "x"},
                                                Tracker(bundles, successors, no_inhibition));
    auto generator = engine();
    std::vector<std::vector<std::string>> traces;
    while (generator.next()) traces.push_back(generator.get_value());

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

    EXPECT_THAT(traces, testing::UnorderedElementsAreArray(expected));
    for (const auto &trace : traces)
        EXPECT_LE(std::count(trace.begin(), trace.end(), "d"), 1)
            << "d must not occur more than once in a trace";
}
