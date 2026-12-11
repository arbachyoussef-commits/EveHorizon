#pragma once

#include "FiniteES/DFS/DFSTraceGenerator.h"

template <class TrackerFactory>
auto getFiniteDFSPosetGenFactory(TrackerFactory trackerFactory)
{
    return [trackerFactory](auto &&events)
    {
        return DFSTraceGenEngine<decltype(events), TrackerFactory, true>(
            std::forward<decltype(events)>(events), trackerFactory);
    };
}
