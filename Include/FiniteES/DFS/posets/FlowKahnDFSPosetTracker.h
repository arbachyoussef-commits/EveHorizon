#pragma once

#include <utility>
#include <ranges>
#include <type_traits>

#include "FiniteES/DFS/FlowKahnDFSTracker.h"

template <std::ranges::input_range EventSet, class PredecessorGetter, class ConflictGetter>
class FlowKahnDFSPosetTracker : public FlowKahnDFSTracker<EventSet, PredecessorGetter, ConflictGetter>
{
    using Base = FlowKahnDFSTracker<EventSet, PredecessorGetter, ConflictGetter>;
    using Event = std::ranges::range_value_t<EventSet>;

public:
    using Base::Base;

    auto poset_predecessors(const Event &event) const
    {
        return this->get_predecessors(event);
    }
};

template <class PredecessorGetter, class ConflictGetter>
auto getFlowKahnDFSPosetTrackerFactory(PredecessorGetter predecessors, ConflictGetter conflicts)
{
    return [predecessors = std::move(predecessors), conflicts = std::move(conflicts)](const auto &events)
    {
        return FlowKahnDFSPosetTracker<std::remove_cvref_t<decltype(events)>, PredecessorGetter, ConflictGetter>(
            events, predecessors, conflicts);
    };
}
