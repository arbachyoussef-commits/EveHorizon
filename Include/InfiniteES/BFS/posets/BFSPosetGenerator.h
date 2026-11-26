#pragma once

#include <ranges>
#include <utility>

#include "InfiniteES/BFS/BFSTraceGenerator.h"

template <typename Event>
using PathEvent = bfs_generator_detail::PathNode<Event, true>;

template <typename Event, typename LocalBFSTracker>
using BFSPosetBranchState = bfs_generator_detail::BranchState<Event, LocalBFSTracker, true>;

/** Generate BFS prefixes as event posets. */
template <typename InitialRoots, typename LocalBFSTracker>
    requires BFSPosetTracker<LocalBFSTracker, std::ranges::range_value_t<InitialRoots>> &&
             std::ranges::input_range<InitialRoots>
Generator<Poset<std::ranges::range_value_t<InitialRoots>>> exploreInfiniteHybridBFSPosets(
    InitialRoots initialRoots,
    LocalBFSTracker initialTracker)
{
    return bfs_generator_detail::explore<true>(std::move(initialRoots), std::move(initialTracker));
}
