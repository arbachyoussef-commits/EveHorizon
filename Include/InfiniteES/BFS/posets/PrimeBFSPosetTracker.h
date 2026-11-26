#include <utility>

#include "InfiniteES/BFS/PrimeBFSTracker.h"
#include "InfiniteES/Util.h"

/**
 * We can make use of one of the trackers for event structures like bundle and stable ESs that are more expressive.
 * However the bundle tracker would be more effecient as it would be similar wrt EventState inner structure, while
 * the stable tracker would have more complex event state structure.
 */
template <typename Node, class EnablersGetter, class SuccessorGetter, class InhibitedGetter>
    requires EventRangeGetter<EnablersGetter, Node> &&
             EventRangeGetter<SuccessorGetter, Node> &&
             EventRangeGetter<InhibitedGetter, Node>
struct PrimePosetBFSTracker : PrimeBFSTracker<Node, EnablersGetter, SuccessorGetter, InhibitedGetter>
{
    using Base = PrimeBFSTracker<Node, EnablersGetter, SuccessorGetter, InhibitedGetter>;

private:
    EnablersGetter get_causal_predecessors_;

public:

    PrimePosetBFSTracker(EnablersGetter e, SuccessorGetter s, InhibitedGetter i)
        : Base(e, std::move(s), std::move(i)),
          get_causal_predecessors_(std::move(e)) {}

    FireResult<Node> fire_and_propagate(const Node &fired_event)
    {
        auto newly_enabled = Base::fire_and_propagate(fired_event);

        auto predecessors = materialize_range(get_causal_predecessors_(fired_event));
        return {std::move(predecessors), std::move(newly_enabled)};
    }
};
