#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "InfiniteES/DFS/posets/DFSPosetGenerator.h"
#include "InfiniteES/DFS/posets/PosetTrackers.h"

TEST(StableDfsPosetExplorerTest, GeneratesPosetsForSelectedStableEnablingHistories)
{
    using Event = std::string;
    using EventSet = std::vector<Event>;
    const EventSet roots{"e1", "e2", "e4"};
    auto enablers = [](const Event &event) -> std::vector<std::vector<Event>>
    {
        if (event == "e3") return {{"e1"}, {"e2"}};
        if (event == "e5") return {{"e2", "e4"}};
        return {{}};
    };
    auto successors = [](const Event &event) -> EventSet
    {
        if (event == "e1") return {"e3"};
        if (event == "e2") return {"e3", "e5"};
        if (event == "e4") return {"e5"};
        return {};
    };
    auto conflicts = [](const Event &event) -> EventSet
    {
        if (event == "e1") return {"e2"};
        if (event == "e2") return {"e1"};
        if (event == "e3") return {"e4"};
        if (event == "e4") return {"e3"};
        return {};
    };

    auto tracker_factory = getStableDFSPosetTrackerFactory<EventSet>(enablers, successors, conflicts);
    auto make_engine = getInfiniteDFSPosetGenFactory<EventSet>(tracker_factory, NeverPruneTrace{});
    auto engine = make_engine(roots);
    auto generator = engine();
    std::vector<Poset<Event>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const std::vector<Poset<Event>> expected{
        {},
        {{"e1"}, {}},
        {{"e1", "e4"}, {}},
        {{"e1", "e3"}, {{"e1", "e3"}}},
        {{"e2"}, {}},
        {{"e2", "e4"}, {}},
        {{"e2", "e4", "e5"}, {{"e2", "e5"}, {"e4", "e5"}}},
        {{"e2", "e3"}, {{"e2", "e3"}}},
        {{"e4"}, {}},
        {{"e1", "e4"}, {}},
        {{"e2", "e4"}, {}},
        {{"e2", "e4", "e5"}, {{"e2", "e5"}, {"e4", "e5"}}},
    };
    EXPECT_EQ(posets, expected);
}
