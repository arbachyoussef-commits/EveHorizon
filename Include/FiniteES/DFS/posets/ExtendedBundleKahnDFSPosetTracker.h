#pragma once

#include <utility>

#include "FiniteES/DFS/posets/BundleKahnDFSPosetTracker.h"

template <std::ranges::input_range EventSet, class BundleGetter, class InhibitorGetter>
using ExtendedBundleKahnDFSPosetTracker =
    BundleKahnDFSPosetTracker<EventSet, BundleGetter, InhibitorGetter>;

template <class BundleGetter, class InhibitorGetter>
auto getExtendedBundleKahnDFSPosetTrackerFactory(BundleGetter bundles, InhibitorGetter inhibitors)
{
    return getBundleKahnDFSPosetTrackerFactory(
        std::move(bundles), std::move(inhibitors));
}
