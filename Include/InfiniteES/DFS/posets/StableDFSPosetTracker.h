#pragma once

#include <utility>

#include "InfiniteES/DFS/StableDFSTracker.h"

template <typename EventSet, class EnablersGetter, class SuccessorGetter, class ConflictGetter>
using StableDFSPosetTracker = StableDFSTracker<EventSet, EnablersGetter, SuccessorGetter, ConflictGetter>;

template <typename EventSet, class EnablersGetter, class SuccessorGetter, class ConflictGetter>
auto getStableDFSPosetTrackerFactory(EnablersGetter enablers,
                                     SuccessorGetter successors,
                                     ConflictGetter conflicts)
{
    return getStableDFSTrackerFactory<EventSet>(
        std::move(enablers), std::move(successors), std::move(conflicts));
}
