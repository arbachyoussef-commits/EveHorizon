#pragma once

#include "InfiniteES/BFS/StableBFSTracker.h"

/** Stable BFS tracker with selected enabling-set predecessor output for posets. */
template <typename Event, class EnablingSetsGetter, class SuccessorGetter, class ConflictsGetter>
    requires NestedEventRangeGetter<EnablingSetsGetter, Event> &&
             EventRangeGetter<SuccessorGetter, Event> &&
             EventRangeGetter<ConflictsGetter, Event>
using StableBFSPosetTracker = StableBFSTracker<Event, EnablingSetsGetter, SuccessorGetter, ConflictsGetter, true>;

template <typename Event, class EnablingSetsGetter, class SuccessorGetter, class ConflictsGetter>
auto getStableBFSPosetTrackerFactory(EnablingSetsGetter enablers,
                                     SuccessorGetter successors,
                                     ConflictsGetter conflicts)
{
    return [enablers = std::move(enablers),
            successors = std::move(successors),
            conflicts = std::move(conflicts)]
    {
        return StableBFSPosetTracker<Event, EnablingSetsGetter, SuccessorGetter, ConflictsGetter>(
            enablers, successors, conflicts);
    };
}
