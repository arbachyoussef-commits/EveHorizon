#pragma once

#include <utility>

#include "InfiniteES/BFS/posets/BundleBFSPosetTracker.h"

template <typename Event, class BundleGetter, class SuccessorGetter, class InhibitedGetter,
          BundleBFSPredecessorPolicy Policy = BundleBFSPredecessorPolicy::TrackFired>
using ExtendedBundleBFSPosetTracker =
    BundleBFSPosetTracker<Event, BundleGetter, SuccessorGetter, InhibitedGetter, Policy>;

template <typename Event, class BundleGetter, class SuccessorGetter, class InhibitedGetter,
          BundleBFSPredecessorPolicy Policy = BundleBFSPredecessorPolicy::TrackFired>
auto getExtendedBundleBFSPosetTrackerFactory(BundleGetter bundles,
                                             SuccessorGetter successors,
                                             InhibitedGetter inhibitors)
{
    return getBundleBFSPosetTrackerFactory<Event, BundleGetter, SuccessorGetter, InhibitedGetter, Policy>(
        std::move(bundles), std::move(successors), std::move(inhibitors));
}
