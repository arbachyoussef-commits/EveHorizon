#pragma once

#include <utility>

#include "InfiniteES/DFS/FlowDFSTracker.h"

template <typename EventSet, class PredecessorGetter, class SuccessorGetter, class ConflictGetter>
class FlowDFSPosetTracker : public FlowDFSTracker<EventSet, PredecessorGetter, SuccessorGetter, ConflictGetter>
{
    using Base = FlowDFSTracker<EventSet, PredecessorGetter, SuccessorGetter, ConflictGetter>;

public:
    using Base::Base;

    void poset_predecessors(const typename Base::Event &event,
                            std::vector<typename Base::Event> &predecessors) const
    {
        auto &&causal_predecessors = this->get_predecessors_(event);
        predecessors.insert(predecessors.end(), std::begin(causal_predecessors), std::end(causal_predecessors));
    }
};

template <typename EventSet, class PredecessorGetter, class SuccessorGetter, class ConflictGetter>
auto getFlowDFSPosetTrackerFactory(PredecessorGetter predecessors,
                                   SuccessorGetter successors,
                                   ConflictGetter conflicts)
{
    return [predecessors = std::move(predecessors), successors = std::move(successors),
            conflicts = std::move(conflicts)](const EventSet &events)
    {
        return FlowDFSPosetTracker<EventSet, PredecessorGetter, SuccessorGetter, ConflictGetter>(
            events, predecessors, successors, conflicts);
    };
}
