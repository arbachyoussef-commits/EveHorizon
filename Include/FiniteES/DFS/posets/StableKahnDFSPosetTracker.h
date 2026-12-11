#pragma once

#include <utility>
#include <ranges>
#include <type_traits>

#include "FiniteES/DFS/StableKahnDFSTracker.h"

template <std::ranges::input_range EventSet, class EnablersGetter, class ConflictGetter>
using StableKahnDFSPosetTracker =
    StableKahnDFSTracker<EventSet, EnablersGetter, ConflictGetter, true>;

template <class EnablersGetter, class ConflictGetter>
auto getStableKahnDFSPosetTrackerFactory(EnablersGetter enablers, ConflictGetter conflicts)
{
    return getStableKahnDFSTrackerFactory<true>(
        std::move(enablers), std::move(conflicts));
}
