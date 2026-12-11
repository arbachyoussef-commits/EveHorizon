#pragma once

#include "InfiniteES/DFS/DFSTraceGenerator.h"

template <typename EventSet, typename TrackerFactory, typename LimitPredicate>
    requires GenerativeDFSTrackerFactory<TrackerFactory, EventSet> &&
             TraceLimitPredicate<LimitPredicate, std::vector<std::ranges::range_value_t<EventSet>>>
auto getInfiniteDFSPosetGenFactory(TrackerFactory trackerFactory, LimitPredicate limitPredicate)
{
    return [trackerFactory, limitPredicate](auto &&initialRoots)
    {
        return DFSTraceGenEngine<EventSet, TrackerFactory, LimitPredicate, true>(
            std::forward<decltype(initialRoots)>(initialRoots),
            trackerFactory,
            limitPredicate);
    };
}
