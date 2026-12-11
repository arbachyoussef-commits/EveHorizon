#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "InfiniteES/DFS/posets/DFSPosetGenerator.h"
#include "InfiniteES/DFS/posets/PosetTrackers.h"

namespace
{
using Event = std::string;
using EventSet = std::vector<Event>;
using Bundles = std::vector<std::vector<Event>>;

Bundles get_bundle_enablers(const Event &event)
{
    if (event == "c") return {{"a", "b"}};
    if (event == "d") return {{"c"}};
    return {};
}

EventSet get_bundle_successors(const Event &event)
{
    if (event == "a" || event == "b") return {"c"};
    if (event == "c") return {"d"};
    return {};
}

EventSet get_bundle_inhibitors(const Event &event)
{
    if (event == "a") return {"b"};
    if (event == "b") return {"a"};
    return {};
}

Bundles get_extended_enablers(const Event &event)
{
    if (event == "c") return {{"b"}};
    return {};
}

EventSet get_extended_successors(const Event &event)
{
    return event == "b" ? EventSet{"c"} : EventSet{};
}

EventSet get_extended_inhibitors(const Event &event)
{
    return event == "a" ? EventSet{"b"} : EventSet{};
}
}

TEST(BundleDfsPosetExplorerTest, GeneratesBundlePosets)
{
    const EventSet roots{"a", "b"};
    auto tracker_factory = getBundleDFSPosetTrackerFactory<EventSet>(
        get_bundle_enablers, get_bundle_successors, get_bundle_inhibitors);
    auto make_engine = getInfiniteDFSPosetGenFactory<EventSet>(tracker_factory, NeverPruneTrace{});
    auto engine = make_engine(roots);
    auto generator = engine();

    std::vector<Poset<Event>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<Event>> expected{
        {},
        {{"a"}, {}},
        {{"a", "c"}, {{"a", "c"}}},
        {{"a", "c", "d"}, {{"a", "c"}, {"c", "d"}}},
        {{"b"}, {}},
        {{"b", "c"}, {{"b", "c"}}},
        {{"b", "c", "d"}, {{"b", "c"}, {"c", "d"}}},
    };
    EXPECT_EQ(posets, expected);
}

TEST(ExtendedBundleDfsPosetExplorerTest, InhibitionCreatesTheExpectedPosetPrecedence)
{
    const EventSet roots{"a", "b"};
    auto tracker_factory = getExtendedBundleDFSPosetTrackerFactory<EventSet>(
        get_extended_enablers, get_extended_successors, get_extended_inhibitors);
    auto make_engine = getInfiniteDFSPosetGenFactory<EventSet>(tracker_factory, NeverPruneTrace{});
    auto engine = make_engine(roots);
    auto generator = engine();

    std::vector<Poset<Event>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<Event>> expected{
        {},
        {{"a"}, {}},
        {{"b"}, {}},
        {{"a", "b"}, {{"b", "a"}}},
        {{"a", "b", "c"}, {{"b", "a"}, {"b", "c"}}},
        {{"b", "c"}, {{"b", "c"}}},
        {{"a", "b", "c"}, {{"b", "a"}, {"b", "c"}}},
    };
    EXPECT_EQ(posets, expected);
}
