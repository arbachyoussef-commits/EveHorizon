#pragma once

#include <utility>
#include <ranges>
#include <vector>
#include <type_traits>

#include "FiniteES/DFS/BundleKahnDFSTracker.h"

template <std::ranges::input_range EventSet, class BundleGetter, class InhibitorGetter>
class BundleKahnDFSPosetTracker : public BundleKahnDFSTracker<EventSet, BundleGetter, InhibitorGetter>
{
    using Base = BundleKahnDFSTracker<EventSet, BundleGetter, InhibitorGetter>;
    using Event = std::ranges::range_value_t<EventSet>;

public:
    using Base::Base;

    auto poset_predecessors(const Event &event) const
    {
        std::vector<Event> predecessors;
        for (const auto &bundle : this->get_bundles(event))
            predecessors.insert(predecessors.end(), std::begin(bundle), std::end(bundle));
        for (const auto &inhibitor : this->inhibited_by(event))
            predecessors.push_back(inhibitor);
        return predecessors;
    }
};

template <class BundleGetter, class InhibitorGetter>
auto getBundleKahnDFSPosetTrackerFactory(BundleGetter bundles, InhibitorGetter inhibitors)
{
    return [bundles = std::move(bundles), inhibitors = std::move(inhibitors)](const auto &events)
    {
        return BundleKahnDFSPosetTracker<std::remove_cvref_t<decltype(events)>, BundleGetter, InhibitorGetter>(
            events, bundles, inhibitors);
    };
}
