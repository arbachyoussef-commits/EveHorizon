#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "InfiniteES/DFS/posets/DFSPosetGenerator.h"
#include "InfiniteES/DFS/posets/PosetTrackers.h"

TEST(PrimeDfsPosetExplorerTest, GeneratesPrimePosets)
{
    using Event = std::string;
    using EventSet = std::vector<Event>;
    const EventSet roots{"e1", "e2", "e4"};
    auto predecessors = [](const Event &event) -> EventSet
    {
        return event == "e3" ? EventSet{"e1", "e2"} : EventSet{};
    };
    auto successors = [](const Event &event) -> EventSet
    {
        return event == "e1" || event == "e2" ? EventSet{"e3"} : EventSet{};
    };
    auto conflicts = [](const Event &event) -> EventSet
    {
        if (event == "e1") return {"e4"};
        if (event == "e4") return {"e1"};
        return {};
    };

    auto tracker_factory = getPrimeDFSPosetTrackerFactory<EventSet>(predecessors, successors, conflicts);
    auto make_engine = getInfiniteDFSPosetGenFactory<EventSet>(tracker_factory, NeverPruneTrace{});
    auto engine = make_engine(roots);
    auto generator = engine();

    std::vector<Poset<Event>> posets;
    while (generator.next()) posets.push_back(generator.get_value());

    const Poset<Event> expected_causal_poset{
        {"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}};
    EXPECT_NE(std::find(posets.begin(), posets.end(), expected_causal_poset), posets.end());
}
