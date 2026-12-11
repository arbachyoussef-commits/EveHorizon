#include <gtest/gtest.h>

#include <string>
#include <unordered_set>
#include <vector>

#include "InfiniteES/BFS/BFSTraceGenerator.h"
#include "InfiniteES/BFS/StableBFSTracker.h"
#include "TraceBasedConfigGenEngine.h"

TEST(TraceBasedConfigGenEngineTest, AdaptsInfiniteBfsTraceSequences)
{
    using Event = std::string;
    using EventSet = std::vector<Event>;
    const EventSet roots{"1", "2", "4"};

    auto get_enabling_sets = [](const Event &event) -> std::vector<std::vector<Event>>
    {
        if (event == "1" || event == "2" || event == "4")
            return {{}};
        if (event == "3")
            return {{"1"}, {"2"}}; // Stable disjunctive enabling: 1 OR 2.
        return {};
    };
    auto get_successors = [](const Event &event) -> EventSet
    {
        return event == "1" || event == "2" ? EventSet{"3"} : EventSet{};
    };
    auto get_conflicts = [](const Event &event) -> EventSet
    {
        if (event == "3")
            return {"4"};
        if (event == "4")
            return {"3"};
        if (event == "1")
            return {"2"};
        if (event == "2")
            return {"1"};
        return {};
    };

    using Tracker = StableBFSTracker<Event, decltype(get_enabling_sets), decltype(get_successors), decltype(get_conflicts)>;
    Tracker tracker(get_enabling_sets, get_successors, get_conflicts);
    auto traceFactory = [tracker](const EventSet &initialRoots)
    {
        return getInfiniteBFSTraceGenFactory(initialRoots, tracker);
    };
    auto configurationFactory = getTraceBasedConfigGenFactory(traceFactory);
    auto engine = configurationFactory(roots);
    auto generator = engine();

    std::vector<std::unordered_set<Event>> configurations;
    while (generator.next())
        configurations.push_back(generator.move_value().events);

    const std::vector<std::unordered_set<Event>> expected{
        {}, {"1"}, {"2"}, {"4"}, {"1", "4"}, {"1", "3"}, {"2", "4"}, {"2", "3"}};
    EXPECT_EQ(configurations, expected);
}

