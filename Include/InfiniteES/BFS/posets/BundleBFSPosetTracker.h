#pragma once

#include <ranges>
#include <vector>

#include "InfiniteES/BFS/BundleBFSTracker.h"

/** Bundle BFS tracker with run-specific predecessor recording for poset output. */
template <typename Event, class BundleGetter, class SuccessorGetter, class InhibitedGetter, BundleBFSPredecessorPolicy PredecessorMode = BundleBFSPredecessorPolicy::TrackFired>
    requires NestedEventRangeGetter<BundleGetter, Event> &&
             EventRangeGetter<SuccessorGetter, Event> &&
             EventRangeGetter<InhibitedGetter, Event>
using BundleBFSPosetTracker = BundleBFSTracker<Event, BundleGetter, SuccessorGetter, InhibitedGetter, true, false, PredecessorMode>;
