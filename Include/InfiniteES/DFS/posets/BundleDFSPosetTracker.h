#pragma once

#include <utility>

#include "InfiniteES/DFS/BundleDFSTracker.h"

template <typename EventSet, class BundleGetter, class SuccessorGetter, class InhibitorGetter>
class BundleDFSPosetTracker : public BundleDFSTracker<EventSet, BundleGetter, SuccessorGetter, InhibitorGetter>
{
    using Base = BundleDFSTracker<EventSet, BundleGetter, SuccessorGetter, InhibitorGetter>;

public:
    using Base::Base;

    void poset_predecessors(const typename Base::Event &event,
                            std::vector<typename Base::Event> &predecessors) const
    {
        for (const auto &bundle : this->get_bundles_(event))
            predecessors.insert(predecessors.end(), std::begin(bundle), std::end(bundle));

        auto &&inhibited = this->get_inhibited_by_(event);
        predecessors.insert(predecessors.end(), std::begin(inhibited), std::end(inhibited));
    }
};

template <typename EventSet, class BundleGetter, class SuccessorGetter, class InhibitorGetter>
auto getBundleDFSPosetTrackerFactory(BundleGetter bundles,
                                     SuccessorGetter successors,
                                     InhibitorGetter inhibitors)
{
    return [bundles = std::move(bundles), successors = std::move(successors),
            inhibitors = std::move(inhibitors)](const EventSet &events)
    {
        return BundleDFSPosetTracker<EventSet, BundleGetter, SuccessorGetter, InhibitorGetter>(
            events, bundles, successors, inhibitors);
    };
}
