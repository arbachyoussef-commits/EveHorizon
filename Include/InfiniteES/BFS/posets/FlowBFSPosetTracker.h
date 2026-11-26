#pragma once

#include <utility>

#include "InfiniteES/BFS/FlowBFSTracker.h"
#include "InfiniteES/Util.h"

/** Flow BFS tracker that attaches the fired event's causal predecessors for poset output. */
template <typename Event, class PredecessorGetter, class SuccessorGetter, class ConflictsGetter>
    requires EventRangeGetter<PredecessorGetter, Event> &&
             EventRangeGetter<SuccessorGetter, Event> &&
             EventRangeGetter<ConflictsGetter, Event>
struct FlowBFSPosetTracker : FlowBFSTracker<Event, PredecessorGetter, SuccessorGetter, ConflictsGetter>
{
    using Base = FlowBFSTracker<Event, PredecessorGetter, SuccessorGetter, ConflictsGetter>;

private:
    PredecessorGetter get_causal_predecessors_;

public:
    FlowBFSPosetTracker(PredecessorGetter predecessors, SuccessorGetter successors, ConflictsGetter conflicts)
        : Base(predecessors, std::move(successors), std::move(conflicts)),
          get_causal_predecessors_(std::move(predecessors)) {}

    FireResult<Event> fire_and_propagate(const Event &fired_event)
    {
        auto newly_enabled = Base::fire_and_propagate(fired_event);
        //Return all causal preds as poset preds. The later projection of the causal preds to the configuraion (event set that was fired) 
        //will be done in the poset generator, which will eliminate the causal predecessors that did not fire.
        auto causal_predecessors = materialize_range(get_causal_predecessors_(fired_event));
        return {std::move(causal_predecessors), std::move(newly_enabled)};
    }
};
