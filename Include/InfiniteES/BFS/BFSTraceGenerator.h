#pragma once

#include <algorithm>
#include <memory>
#include <queue>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

#include "InfiniteES/BFS/concepts.h"
#include "Util.h"

namespace bfs_generator_detail
{
template <typename Event, bool TrackPredecessors>
struct PathMetadata
{
};

template <typename Event>
struct PathMetadata<Event, true>
{
    std::vector<Event> predecessors;
};

template <typename Event, bool TrackPredecessors>
struct PathNode : PathMetadata<Event, TrackPredecessors>
{
    Event event;
    std::shared_ptr<PathNode> parent;

    PathNode(Event value, std::shared_ptr<PathNode> previous)
        : event(std::move(value)), parent(std::move(previous)) {}

    void flatten(std::vector<Event> &path) const
        requires(!TrackPredecessors)
    {
        path.clear();
        for (const PathNode *current = this; current != nullptr; current = current->parent.get())
            path.push_back(current->event);
        std::reverse(path.begin(), path.end());
    }

    void flatten(Poset<Event> &poset) const
        requires(TrackPredecessors)
    {
        poset.clear();
        auto events = std::move(poset).events();
        auto order = std::move(poset).order();
        for (const PathNode *current = this; current != nullptr; current = current->parent.get())
        {
            events.push_back(current->event);
            for (const auto &predecessor : current->predecessors)
                order.push_back({predecessor, current->event});
        }
        poset = Poset<Event>(std::move(events), std::move(order));
    }
};

template <typename Event, typename Tracker, bool TrackPredecessors>
struct BranchState
{
    std::shared_ptr<PathNode<Event, TrackPredecessors>> path_tail;
    std::vector<Event> frontier;
    Tracker local_tracker;
};

template <typename Event, bool TrackPredecessors>
using OutputGenerator = std::conditional_t<
    TrackPredecessors,
    Generator<Poset<Event>>,
    TraceGenerator<Event>>;

template <bool TrackPredecessors, std::ranges::input_range InitialRoots, typename Tracker>
    requires(
        (TrackPredecessors && BFSPosetTracker<Tracker, std::ranges::range_value_t<InitialRoots>>) ||
        (!TrackPredecessors && BFSTracker<Tracker, std::ranges::range_value_t<InitialRoots>>))
auto explore(InitialRoots initial_roots, Tracker initial_tracker)
    -> OutputGenerator<std::ranges::range_value_t<InitialRoots>, TrackPredecessors>
{
    using Event = std::ranges::range_value_t<InitialRoots>;
    using Branch = BranchState<Event, Tracker, TrackPredecessors>;
    using Output = std::conditional_t<TrackPredecessors, Poset<Event>, std::vector<Event>>;

    std::queue<Branch> branches;
    Output result;
    std::vector<Event> newly_enabled; // Reused as tracker output across every branch.

    std::vector<Event> roots;
    for (auto &&root : initial_roots)
        roots.emplace_back(std::forward<decltype(root)>(root));

    Branch root_branch{nullptr, std::move(roots), std::move(initial_tracker)};
    for (const auto &root : root_branch.frontier)
        root_branch.local_tracker.register_discovered_node(root);
    branches.push(std::move(root_branch));

    while (!branches.empty())
    {
        auto current = std::move(branches.front());
        branches.pop();

        if (current.path_tail)
            current.path_tail->flatten(result);
        else
            result.clear();

        co_yield result;

        for (const auto &next_event : current.frontier)
        {
            Branch next{std::make_shared<PathNode<Event, TrackPredecessors>>(next_event, current.path_tail), {}, current.local_tracker};

            if constexpr (TrackPredecessors)
                next.path_tail->predecessors = next.local_tracker.fire_and_propagate(next_event, newly_enabled);
            else
                next.local_tracker.fire_and_propagate(next_event, newly_enabled);

            for (const auto &candidate : current.frontier)
                if (candidate != next_event && next.local_tracker.is_enabled(candidate))
                    next.frontier.push_back(candidate);

            next.frontier.insert(next.frontier.end(), std::make_move_iterator(newly_enabled.begin()), std::make_move_iterator(newly_enabled.end()));
            
            branches.push(std::move(next));
        }
    }
}
}

template <typename Node>
using PathNode = bfs_generator_detail::PathNode<Node, false>;

template <typename Node, typename LocalBFSTracker>
using BFSBranchState = bfs_generator_detail::BranchState<Node, LocalBFSTracker, false>;

template <typename Event, typename LocalBFSTracker, bool TrackPredecessors>
class BFSGenEngine
{
    std::vector<Event> initial_roots_;
    LocalBFSTracker initial_tracker_;

public:
    BFSGenEngine(std::vector<Event> initial_roots, LocalBFSTracker initial_tracker)
        : initial_roots_(std::move(initial_roots)), initial_tracker_(std::move(initial_tracker)) {}

    auto operator()() const
    {
        return bfs_generator_detail::explore<TrackPredecessors>(initial_roots_, initial_tracker_);
    }
};

/** Generate BFS prefixes as event sequences. */
template <typename Node, typename LocalBFSTracker>
    requires BFSTracker<LocalBFSTracker, Node>
auto getInfiniteBFSTraceGenFactory(
    std::vector<Node> initialRoots,
    LocalBFSTracker initialTracker)
{
    return BFSGenEngine<Node, LocalBFSTracker, false>(
        std::move(initialRoots), std::move(initialTracker));
}
