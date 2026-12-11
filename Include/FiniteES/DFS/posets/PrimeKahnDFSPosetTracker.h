#pragma once

#include <utility>
#include <ranges>
#include <vector>
#include <type_traits>

#include "FiniteES/DFS/PrimeKahnDFSTracker.h"

template <std::ranges::input_range EventSet, class ConflictGetter, class PredecessorGetter>
class PrimeKahnDFSPosetTracker : public PrimeKahnDFSTracker<EventSet, ConflictGetter, PredecessorGetter>
{
    using Base = PrimeKahnDFSTracker<EventSet, ConflictGetter, PredecessorGetter>;
    using Event = std::ranges::range_value_t<EventSet>;

public:
    using Base::Base;

    auto poset_predecessors(const Event &event) const
    {
        return this->get_predecessors(event);
    }
};

template <class PredecessorGetter, class ConflictGetter>
auto getPrimeKahnDFSPosetTrackerFactory(PredecessorGetter predecessors, ConflictGetter conflicts)
{
    return [predecessors = std::move(predecessors), conflicts = std::move(conflicts)](auto &&events)
    {
        return PrimeKahnDFSPosetTracker<std::remove_cvref_t<decltype(events)>, ConflictGetter, PredecessorGetter>(
            std::forward<decltype(events)>(events), predecessors, conflicts);
    };
}
