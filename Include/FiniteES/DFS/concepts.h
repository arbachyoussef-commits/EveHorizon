#pragma once

#include <concepts>
#include <ranges>
#include <type_traits>

#include "CommonConcepts.h"

template <typename Tracker, typename Event>
concept DFSTracker = requires(Tracker t, const Tracker ct, const Event &e) {
    { t.push(e) } -> std::same_as<void>;
    { t.pop(e) } -> std::same_as<void>;
    { ct.is_enabled(e) } -> std::convertible_to<bool>;
};

template <typename Tracker, typename Event>
concept DFSPosetTracker = DFSTracker<Tracker, Event> && requires(const Tracker ct, const Event &e) {
    { ct.poset_predecessors(e) } -> std::ranges::range;
    requires std::same_as<std::ranges::range_value_t<decltype(ct.poset_predecessors(e))>, Event>;
};

template <typename Factory, typename EventRange>
concept DFSTrackerFactory =
    DFSTracker<std::invoke_result_t<Factory, EventRange>, std::ranges::range_value_t<EventRange>>;

template <typename Factory, typename EventRange>
concept DFSPosetTrackerFactory =
    DFSPosetTracker<std::invoke_result_t<Factory, EventRange>, std::ranges::range_value_t<EventRange>>;
