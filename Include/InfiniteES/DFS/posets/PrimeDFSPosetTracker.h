#pragma once

#include <utility>

#include "InfiniteES/DFS/PrimeDFSTracker.h"

template <typename EventSet, class PredecessorGetter, class SuccessorGetter, class ConflictGetter>
class PrimeDFSPosetTracker : public PrimeDFSTracker<EventSet, PredecessorGetter, SuccessorGetter, ConflictGetter>
{
    using Base = PrimeDFSTracker<EventSet, PredecessorGetter, SuccessorGetter, ConflictGetter>;

public:
    using Base::Base;

    void poset_predecessors(const typename Base::Node &event,
                            std::vector<typename Base::Node> &predecessors) const
    {
        predecessors.clear();
        auto &&causal_predecessors = this->get_predecessors_(event);
        predecessors.insert(predecessors.end(), std::begin(causal_predecessors), std::end(causal_predecessors));
    }
};

template <typename EventSet, class PredecessorGetter, class SuccessorGetter, class ConflictGetter>
auto getPrimeDFSPosetTrackerFactory(PredecessorGetter predecessors,
                                    SuccessorGetter successors,
                                    ConflictGetter conflicts)
{
    return [predecessors = std::move(predecessors), successors = std::move(successors),
            conflicts = std::move(conflicts)](const EventSet &events)
    {
        return PrimeDFSPosetTracker<EventSet, PredecessorGetter, SuccessorGetter, ConflictGetter>(
            events, predecessors, successors, conflicts);
    };
}
