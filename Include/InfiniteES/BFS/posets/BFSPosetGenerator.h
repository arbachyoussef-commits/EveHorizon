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
auto getInfiniteBFSPosetGenFactory(
    InitialRoots initialRoots,
    LocalBFSTracker initialTracker)
{
    using Event = std::ranges::range_value_t<InitialRoots>;
    return BFSGenEngine<Event, LocalBFSTracker, true>(
        materialize_range(std::move(initialRoots)), std::move(initialTracker));
}
