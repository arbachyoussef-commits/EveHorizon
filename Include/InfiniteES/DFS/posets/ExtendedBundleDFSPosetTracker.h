#pragma once

#include <utility>

#include "InfiniteES/DFS/posets/BundleDFSPosetTracker.h"

template <typename EventSet, class BundleGetter, class SuccessorGetter, class InhibitorGetter>
using ExtendedBundleDFSPosetTracker =
    BundleDFSPosetTracker<EventSet, BundleGetter, SuccessorGetter, InhibitorGetter>;

template <typename EventSet, class BundleGetter, class SuccessorGetter, class InhibitorGetter>
auto getExtendedBundleDFSPosetTrackerFactory(BundleGetter bundles,
                                             SuccessorGetter successors,
                                             InhibitorGetter inhibitors)
{
    return getBundleDFSPosetTrackerFactory<EventSet>(
        std::move(bundles), std::move(successors), std::move(inhibitors));
}
