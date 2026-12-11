#include <gtest/gtest.h>

#include <string>
#include <unordered_set>
#include <vector>

#include "InfiniteES/DFS/DFSTraceGenerator.h"
#include "InfiniteES/DFS/BundleDFSTracker.h"
#include "TraceBasedConfigGenEngine.h"

TEST(TraceBasedConfigGenEngineTest, AdaptsInfiniteDfsTraceSequences)
{
    using Event = std::string;
    using EventSet = std::vector<Event>;
    const EventSet roots{"a", "b"};

    auto get_bundles = [](const Event &event) -> std::vector<std::vector<Event>>
    {
        return event == "c" ? std::vector<std::vector<Event>>{{"b"}} : std::vector<std::vector<Event>>{};
    };
    auto get_successors = [](const Event &event) -> EventSet
    {
        return event == "b" ? EventSet{"c"} : EventSet{};
    };
    auto get_inhibitors = [](const Event &event) -> EventSet
    {
        return event == "a" ? EventSet{"b"} : EventSet{}; // Asymmetric
    };

    auto trackerFactory = getBundleDFSTrackerFactory<EventSet>(
        get_bundles, get_successors, get_inhibitors);
    auto traceFactory = getInfiniteDFSTraceGenFactory<EventSet>(
        trackerFactory, [](const std::vector<Event> &) { return false; });
    auto configurationFactory = getTraceBasedConfigGenFactory(traceFactory);
    auto engine = configurationFactory(roots);
    auto generator = engine();

    std::vector<std::unordered_set<Event>> configurations;
    while (generator.next())
        configurations.push_back(generator.move_value().events);

    const std::vector<std::unordered_set<Event>> expected{
        {}, {"a"}, {"b"}, {"a", "b"}, {"a", "b", "c"}, {"b", "c"}};
    EXPECT_EQ(configurations, expected);
}

