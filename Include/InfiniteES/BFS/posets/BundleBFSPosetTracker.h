#pragma once

#include <ranges>
#include <utility>
#include <vector>

#include "InfiniteES/BFS/BundleBFSTracker.h"

/** Bundle BFS tracker with run-specific predecessor recording for poset output. */
template <typename Event, class BundleGetter, class SuccessorGetter, class InhibitedGetter, BundleBFSPredecessorPolicy PredecessorMode = BundleBFSPredecessorPolicy::TrackFired>
    requires NestedEventRangeGetter<BundleGetter, Event> &&
             EventRangeGetter<SuccessorGetter, Event> &&
             EventRangeGetter<InhibitedGetter, Event>
using BundleBFSPosetTracker = BundleBFSTracker<Event, BundleGetter, SuccessorGetter, InhibitedGetter, true, false, PredecessorMode>;

template <typename Event, class BundleGetter, class SuccessorGetter, class InhibitedGetter,
          BundleBFSPredecessorPolicy Policy = BundleBFSPredecessorPolicy::TrackFired>
auto getBundleBFSPosetTrackerFactory(BundleGetter bundles,
                                     SuccessorGetter successors,
                                     InhibitedGetter inhibitors)
{
    return [bundles = std::move(bundles),
            successors = std::move(successors),
            inhibitors = std::move(inhibitors)]
    {
        return BundleBFSPosetTracker<Event, BundleGetter, SuccessorGetter, InhibitedGetter, Policy>(
            bundles, successors, inhibitors);
    };
}
