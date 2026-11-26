#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "InfiniteES/BFS/posets/BFSPosetGenerator.h"
#include "InfiniteES/BFS/posets/BundleBFSPosetTracker.h"

using namespace testing;

TEST(BFSPosetGeneratorUniquenessTest, DeduplicatesTheBundleExamplePosets)
{
    auto get_bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "e4") return {{"e1", "e2"}, {"e3", "e2"}};
        if (event == "e5") return {{"e4"}};
        return {};
    };
    auto get_successors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e1" || event == "e2" || event == "e3") return {"e4"};
        if (event == "e4") return {"e5"};
        return {};
    };
    auto get_conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e1") return {"e2"};
        if (event == "e2") return {"e1", "e3"};
        if (event == "e3") return {"e2"};
        return {};
    };

    using Tracker = BundleBFSPosetTracker<std::string, decltype(get_bundles), decltype(get_successors), decltype(get_conflicts)>;
    auto make_generator = [&]
    {
        return exploreInfiniteHybridBFSPosets(std::vector<std::string>{"e1", "e2", "e3"},
                                               Tracker(get_bundles, get_successors, get_conflicts));
    };

    std::vector<Poset<std::string>> all_posets;
    auto all_generator = make_generator();
    while (all_generator.next()) all_posets.push_back(all_generator.get_value());

    std::vector<Poset<std::string>> unique_posets;
    auto unique_generator = uniqueGenerator(make_generator());
    while (unique_generator.next()) unique_posets.push_back(unique_generator.get_value());

    const std::vector<Poset<std::string>> expected_unique{
        {},
        {{"e1"}, {}},
        {{"e3"}, {}},
        {{"e2"}, {}},
        {{"e1", "e3"}, {}},
        {{"e2", "e4"}, {{"e2", "e4"}}},
        {{"e1", "e3", "e4"}, {{"e1", "e4"}, {"e3", "e4"}}},
        {{"e1", "e3", "e4", "e5"}, {{"e1", "e4"}, {"e3", "e4"}, {"e4", "e5"}}},
        {{"e2", "e4", "e5"}, {{"e2", "e4"}, {"e4", "e5"}}},
    };

    EXPECT_EQ(all_posets.size(), 12);
    ASSERT_THAT(unique_posets, UnorderedElementsAreArray(expected_unique));
}
