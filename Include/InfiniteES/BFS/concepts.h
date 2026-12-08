#pragma once

#include <concepts>
#include <ranges>
#include <set>
#include <type_traits>
#include <vector>

#include "CommonConcepts.h"

template <typename Tracker, typename Node,
          template <typename> class ConstraintTrait = RequiresRange>
concept BFSStatelessTracker = requires(
    const Tracker t, const Node &n, const std::set<Node> &fired) {
    requires ConstraintTrait<std::invoke_result_t<decltype(&Tracker::get_newly_enabled),
        const Tracker *, const Node &, const std::set<Node> &>>::value;
    requires ConstraintTrait<std::invoke_result_t<decltype(&Tracker::get_inhibited_by),
        const Tracker *, const Node &>>::value;
    requires std::same_as<std::ranges::range_value_t<std::invoke_result_t<decltype(&Tracker::get_newly_enabled),
        const Tracker *, const Node &, const std::set<Node> &>>, Node>;
    requires std::same_as<std::ranges::range_value_t<std::invoke_result_t<decltype(&Tracker::get_inhibited_by),
        const Tracker *, const Node &>>, Node>;
};

template <typename Tracker, typename Node>
concept BFSTracker = std::copy_constructible<Tracker> && requires(
    Tracker t, const Tracker ct, const Node &n, std::vector<Node> &newly_enabled) {
    t.register_discovered_node(n);
    { ct.is_enabled(n) } -> std::convertible_to<bool>;
    { t.fire_and_propagate(n, newly_enabled) } -> std::same_as<void>;
};

template <typename Tracker, typename Node>
concept BFSPosetTracker = std::copy_constructible<Tracker> && requires(
    Tracker t, const Tracker ct, const Node &n, std::vector<Node> &newly_enabled) {
    t.register_discovered_node(n);
    { ct.is_enabled(n) } -> std::convertible_to<bool>;
    { t.fire_and_propagate(n, newly_enabled) } -> std::same_as<std::vector<Node>>;
};
