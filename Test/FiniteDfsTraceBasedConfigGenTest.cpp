#include <gtest/gtest.h>

#include <unordered_set>
#include <vector>

#include "FiniteES/DFS/DFSTraceGenerator.h"
#include "FiniteES/DFS/PrimeKahnDFSTracker.h"
#include "TraceBasedConfigGenEngine.h"

TEST(TraceBasedConfigGenEngineTest, EmitsEachUnorderedConfigurationOnce)
{
    const std::vector<int> events{1, 2, 3, 4};
    auto get_predecessors = [](int event)
    {
        return event == 3 ? std::vector<int>{1, 2} : std::vector<int>{};
    };
    auto get_conflicts = [](int event)
    {
        if (event == 1)
            return std::vector<int>{4};
        if (event == 4)
            return std::vector<int>{1};
        return std::vector<int>{};
    };

    auto trackerFactory = getPrimeKahnDFSTrackerFactory(get_predecessors, get_conflicts);
    auto traceFactory = getFiniteDFSTraceGenFactory(trackerFactory);
    auto configurationFactory = getTraceBasedConfigGenFactory(traceFactory);
    auto engine = configurationFactory(events);
    auto generator = engine();

    std::vector<std::unordered_set<int>> configurations;
    while (generator.next())
        configurations.push_back(generator.move_value().events);

    const std::vector<std::unordered_set<int>> expected{
        {},
        {1},
        {1, 2},
        {1, 2, 3},
        {2},
        {2, 4},
        {4},
    };
    EXPECT_EQ(configurations, expected);
}

