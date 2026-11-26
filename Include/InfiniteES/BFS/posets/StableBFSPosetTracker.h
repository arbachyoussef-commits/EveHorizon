#pragma once

#include "InfiniteES/BFS/StableBFSTracker.h"

/** Stable BFS tracker with selected enabling-set predecessor output for posets. */
template <typename Event, class EnablingSetsGetter, class SuccessorGetter, class ConflictsGetter>
    requires NestedEventRangeGetter<EnablingSetsGetter, Event> &&
             EventRangeGetter<SuccessorGetter, Event> &&
             EventRangeGetter<ConflictsGetter, Event>
using StableBFSPosetTracker = StableBFSTracker<Event, EnablingSetsGetter, SuccessorGetter, ConflictsGetter, true>;
