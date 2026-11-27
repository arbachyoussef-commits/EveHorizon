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

template <bool TrackBundleSatisfaction>
struct BundleSatisfactionHistory
{
    BundleSatisfactionHistory() = default;
    explicit BundleSatisfactionHistory(std::size_t) {}
    bool is_satisfied(std::size_t) const { return false; }
    void mark_satisfied(std::size_t) {}
};

template <>
struct BundleSatisfactionHistory<true>
{
    std::vector<bool> satisfied_bundles;

    BundleSatisfactionHistory() = default;
    explicit BundleSatisfactionHistory(std::size_t count) : satisfied_bundles(count, false) {}
    bool is_satisfied(std::size_t index) const { return satisfied_bundles[index]; }
    void mark_satisfied(std::size_t index) { satisfied_bundles[index] = true; }
};
}

/** Incremental branch-local tracker for BFS over bundle-based event structures.
 *
 * The tracker maintains discovered but unfired events. For an event with N
 * enabling bundles, each fired member that belongs to one of those bundles
 * reduces its remaining bundle count. The event becomes enabled when that
 * count reaches zero, unless it has been inhibited.
 *
 * With the default `CountBundleOnce = false`, the tracker uses ordinary
 * bundle-ES accounting, where members of a bundle are pairwise conflicting.
 * `TrackPredecessors` enables run-specific predecessor recording for poset
 * generation. `CountBundleOnce` changes bundle accounting for dual ESs, where
 * compatible members of a bundle can all fire: each bundle condition is then
 * counted only on the first member fired from that bundle.
 *
 * The tracker is copied by the BFS generator for each branch, so its pending
 * counters and histories describe only that branch. The getters describe the
 * structure itself and are copied into each tracker instance.
 *
 * @tparam Node Event identifier type.
 * @tparam BundleGetter Returns the enabling bundles for an event.
 * @tparam SuccessorGetter Returns events whose enabling conditions may be
 *         updated when an event fires.
 * @tparam InhibitedGetter Returns events inhibited by a fired event.
 * @tparam TrackPredecessors When true, return the fired enabling witnesses
 *         and inhibited events in a `FireResult`, for poset construction.
 * @tparam CountBundleOnce When true, track satisfaction per bundle so multiple
 *         compatible members cannot satisfy the same bundle condition twice.
 */
template <typename Node, class BundleGetter, class SuccessorGetter, class InhibitedGetter,
          bool TrackPredecessors = false, bool CountBundleOnce = false>
    requires NestedEventRangeGetter<BundleGetter, Node> &&
             EventRangeGetter<SuccessorGetter, Node> &&
             EventRangeGetter<InhibitedGetter, Node>
class BundleBFSTracker
{
public:
    using PropagationResult = std::conditional_t<TrackPredecessors, FireResult<Node>, std::vector<Node>>;

    /** Branch-local enabling state for one discovered event. */
    struct PendingState : bundle_bfs_detail::PredecessorHistory<Node, TrackPredecessors>,
                          bundle_bfs_detail::BundleSatisfactionHistory<CountBundleOnce>
    {
        std::size_t required_bundles = 0; // Will hold the number of bundles enabling this event initially, and will be decremented as we fire events that satisfy those bundles. Once it hits 0, this event is enabled.

    private:
        bool inhibited_ = false;

    public:
        PendingState() = default;
        explicit PendingState(std::size_t requiredBundles)
            : bundle_bfs_detail::BundleSatisfactionHistory<CountBundleOnce>(requiredBundles),
              required_bundles(requiredBundles) {}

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

    /** Register an initial root or newly discovered event for this branch.
     * Re-registering an event preserves its existing enabling progress.
     */
    PendingState &register_discovered_node(const Node &n)
    {
        auto itr = active_watch_list.find(n);
        if (itr != active_watch_list.end())
            return itr->second;

        // else create a new state and set the required bundle count to the number of bundles for this node.
        return active_watch_list.insert({n, PendingState{std::size(get_bundles(n))}}).first->second;
    }

    /** Return whether a registered event has all bundle conditions satisfied
     * and has not been inhibited. This is an O(1) lookup.
     */
    bool is_enabled(const Node &n) const
    {
        auto it = active_watch_list.find(n);
        return it != active_watch_list.end() && it->second.is_enabled();
    }

    /** Record an enabled event firing.
     * Removes the fired event from pending state, applies inhibition, updates
     * successor bundle conditions, and returns newly enabled successors. When
     * `TrackPredecessors` is true, returns a `FireResult` containing the fired
     * predecessor witnesses and newly enabled successors instead.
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
            for (std::size_t bundle_index = 0; const auto &b : get_bundles(succ))
            {
                if constexpr (CountBundleOnce)
                    if (state.is_satisfied(bundle_index))
                    {
                        ++bundle_index;
                        continue;
                    }
                if (std::ranges::find(b, firedNode) != std::end(b))
                {
                    if constexpr (CountBundleOnce)
                        state.mark_satisfied(bundle_index);
                    --state.required_bundles;
                    satisfied_a_bundle = true;
                }
                ++bundle_index;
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
/** Bundle tracker alias for extended bundle ESs with asymmetric inhibition. */
using ExtendedBundleBFSTracker = BundleBFSTracker<Node, BundleGetter, SuccessorGetter, InhibitedGetter>;

template <typename Node, class BundleGetter, class SuccessorGetter, class InhibitedGetter>
    requires NestedEventRangeGetter<BundleGetter, Node> &&
                 EventRangeGetter<SuccessorGetter, Node> &&
                 EventRangeGetter<InhibitedGetter, Node>
/** Bundle tracker variant for dual ESs; each enabling bundle is counted once. */
using DualBFSTracker = BundleBFSTracker<Node, BundleGetter, SuccessorGetter, InhibitedGetter, false, true>;
