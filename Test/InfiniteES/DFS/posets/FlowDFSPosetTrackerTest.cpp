#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "InfiniteES/DFS/posets/DFSPosetGenerator.h"
#include "InfiniteES/DFS/posets/PosetTrackers.h"

TEST(FlowDfsPosetExplorerTest, GeneratesFlowPosetsAndProjectsUnfiredPredecessors)
{
    using Event = std::string;
    using EventSet = std::vector<Event>;
    const EventSet roots{"a", "b", "c"};
    auto predecessors = [](const Event &event) -> EventSet
    {
        return event == "e" ? EventSet{"a", "b", "c"} : EventSet{};
    };
    auto successors = [](const Event &event) -> EventSet
    {
        return event == "a" || event == "b" || event == "c" ? EventSet{"e"} : EventSet{};
    };
    auto conflicts = [](const Event &event) -> EventSet
    {
        if (event == "a") return {"b"};
        if (event == "b") return {"a", "c"};
        if (event == "c") return {"b"};
        return {};
    };

    auto tracker_factory = getFlowDFSPosetTrackerFactory<EventSet>(predecessors, successors, conflicts);
    auto make_engine = getInfiniteDFSPosetGenFactory<EventSet>(tracker_factory, NeverPruneTrace{});
    auto engine = make_engine(roots);
    auto generator = engine();
    std::vector<Poset<Event>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<Event>> expected{
        {},
        {{"a"}, {}},
        {{"a", "c"}, {}},
        {{"a", "c", "e"}, {{"a", "e"}, {"c", "e"}}},
        {{"b"}, {}},
        {{"b", "e"}, {{"b", "e"}}},
        {{"c"}, {}},
        {{"a", "c"}, {}},
        {{"a", "c", "e"}, {{"a", "e"}, {"c", "e"}}},
    };
    EXPECT_EQ(posets, expected);
}
