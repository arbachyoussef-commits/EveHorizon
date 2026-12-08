#pragma once

#include <concepts>
#include <ranges>
#include <type_traits>
#include <vector>

#include "CommonConcepts.h"

template <typename Predicate, typename Trace>
concept TraceLimitPredicate = std::predicate<Predicate &, const Trace &>;

template <typename Tracker, typename Event>
concept GenerativeDFSTracker = requires(
    Tracker tracker, const Tracker constTracker, const Event &event, std::vector<Event> &newly_enabled) {
    { constTracker.is_enabled(event) } -> std::convertible_to<bool>;
    { tracker.push(event, newly_enabled) } -> std::same_as<void>;
    { tracker.pop(event) } -> std::same_as<void>;
};

template <typename Factory, typename EventRange>
concept GenerativeDFSTrackerFactory = std::ranges::input_range<EventRange> &&
    requires(Factory factory, const EventRange &events) {
        requires GenerativeDFSTracker<
            decltype(factory(events)), std::ranges::range_value_t<EventRange>>;
};
