#pragma once
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <functional>
#include <memory>
#include <type_traits>
#include "EveHorizonConcepts.h"

namespace bundle_bfs_detail
{
template <typename Event, bool TrackPredecessors>
struct PredecessorHistory
{
};

template <typename Event>
struct PredecessorHistory<Event, true>
{
    std::vector<Event> fired_predecessors;
};
}

template <typename Node, class BundleGetter, class SuccessorGetter, class InhibitedGetter, bool TrackPredecessors = false>
    requires NestedEventRangeGetter<BundleGetter, Node> &&
             EventRangeGetter<SuccessorGetter, Node> &&
             EventRangeGetter<InhibitedGetter, Node>
class BundleBFSTracker
{
public:
    using PropagationResult = std::conditional_t<TrackPredecessors, FireResult<Node>, std::vector<Node>>;

    struct PendingState : bundle_bfs_detail::PredecessorHistory<Node, TrackPredecessors>
    {
        std::size_t required_bundles = 0; // Will hold the number of bundles enabling this event initially, and will be decremented as we fire events that satisfy those bundles. Once it hits 0, this event is enabled.

    private:
        bool inhibited_ = false;

    public:
        PendingState() = default;
        explicit PendingState(std::size_t requiredBundles) : required_bundles(requiredBundles) {}

        void set_inhibited()
        {
            inhibited_ = true;
            if constexpr (TrackPredecessors)
                std::vector<Node>().swap(this->fired_predecessors);
        }

        bool get_inhibited() const { return inhibited_; }

        bool is_enabled() const
        {
            return !get_inhibited() && required_bundles == 0;
        }
    };

private:
    // Captures your core system logic getters
    BundleGetter get_bundles;
    SuccessorGetter get_successors;
    InhibitedGetter get_inhibited;

    // The ACTIVE local memory of this specific execution branch
    // Only contains nodes that have been discovered (direct successors of fired events) but haven't fired yet.
    std::unordered_map<Node, PendingState> active_watch_list;

public:
    BundleBFSTracker(BundleGetter b, SuccessorGetter s, InhibitedGetter i)
        : get_bundles(std::forward<BundleGetter>(b)), get_successors(std::forward<SuccessorGetter>(s)), get_inhibited(std::forward<InhibitedGetter>(i)) {}

    // Bootstrap: seed the tracking system with an initial node
    PendingState &register_discovered_node(const Node &n)
    {
        auto itr = active_watch_list.find(n);
        if (itr != active_watch_list.end())
            return itr->second;

        // else create a new state and set the required bundle count to the number of bundles for this node.
        return active_watch_list.insert({n, PendingState{std::size(get_bundles(n))}}).first->second;
    }

    /**
     * Slashes computation to O(1) per node.
     * A discovered node is fully enabled if its causality is met and it isn't inhibited.
     */
    bool is_enabled(const Node &n) const
    {
        auto it = active_watch_list.find(n);
        return it != active_watch_list.end() && it->second.is_enabled();
    }

    /**
     * Incremental Step: Update local counters and garbage-collect fired memory.
     * Returns newly discovered and newly enabled nodes for the BFS frontier.
     */
    PropagationResult fire_and_propagate(const Node &firedNode)
    {
        std::vector<Node> predecessors;
        if constexpr (TrackPredecessors)
            predecessors = std::move(active_watch_list[firedNode].fired_predecessors);

        std::vector<Node> newly_enabled;

        // 1. Clean up the fired event itself
        active_watch_list.erase(firedNode);

        // 2. Disable conflicting events before updating the enablement relation as there can be an event {a}->b and a#b
        for (const auto &inh : get_inhibited(firedNode))
            // Mark it as inhibited. If no state, create a fresh one; we do not care about its enabling counter as it is inhibited anyway
            active_watch_list[inh].set_inhibited();

        // 3. Discover and update successors
        for (const auto &succ : get_successors(firedNode))
        {
            auto &state = register_discovered_node(succ);

            if (state.get_inhibited())
                continue; // No need to update enabling sets for inhibited events, they cannot be enabled anyway. Besides, the counter might not have the right value.

            // Once enabled, further members of an already satisfied bundle
            // must not decrement required_bundles again or re-enqueue succ.
            if (state.is_enabled())
                continue;

            bool satisfied_a_bundle = false;
            for (const auto &b : get_bundles(succ))
                if (std::ranges::find(b, firedNode) != std::end(b))
                {
                    state.required_bundles--;
                    satisfied_a_bundle = true;
                }

            if constexpr (TrackPredecessors)
                if (satisfied_a_bundle)
                    state.fired_predecessors.push_back(firedNode);

            if (state.is_enabled())
                newly_enabled.push_back(succ);
        }

        if constexpr (TrackPredecessors)
        {
            const auto inhibited = get_inhibited(firedNode);
            predecessors.insert(predecessors.end(), std::begin(inhibited), std::end(inhibited));
            return {std::move(predecessors), std::move(newly_enabled)};
        }
        else
            return newly_enabled;
    }
};

template <typename Node, class BundleGetter, class SuccessorGetter, class InhibitedGetter>
    requires NestedEventRangeGetter<BundleGetter, Node> &&
                 EventRangeGetter<SuccessorGetter, Node> &&
                 EventRangeGetter<InhibitedGetter, Node>
using ExtendedBundleBFSTracker = BundleBFSTracker<Node, BundleGetter, SuccessorGetter, InhibitedGetter>;

template <typename Node, class BundleGetter, class SuccessorGetter, class InhibitedGetter>
    requires NestedEventRangeGetter<BundleGetter, Node> &&
                 EventRangeGetter<SuccessorGetter, Node> &&
                 EventRangeGetter<InhibitedGetter, Node>
using DualBFSTracker = BundleBFSTracker<Node, BundleGetter, SuccessorGetter, InhibitedGetter>;
