#pragma once
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <functional>
#include <memory>
#include <type_traits>
#include "InfiniteES/BFS/concepts.h"

/** Selects how a bundle BFS poset tracker derives predecessor information. */
enum class BundleBFSPredecessorPolicy
{
    /** Store only fired bundle witnesses in each branch's pending state. */
    TrackFired,
    /** Return all bundle members at fire time and rely on poset projection. */
    ReturnCandidates
};

namespace bundle_bfs_detail
{
template <typename Event, bool Track>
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
    std::size_t required_bundles = 0;

    BundleSatisfactionHistory() = default;
    explicit BundleSatisfactionHistory(std::size_t count) : required_bundles(count) {}
    bool mark_satisfied(std::size_t)
    {
        --required_bundles;
        return true;
    }
    bool all_satisfied() const { return required_bundles == 0; }
};

template <>
struct BundleSatisfactionHistory<true>
{
    std::size_t required_bundles = 0;
    std::vector<bool> satisfied_bundles;

    BundleSatisfactionHistory() = default;
    explicit BundleSatisfactionHistory(std::size_t count)
        : required_bundles(count), satisfied_bundles(count, false) {}
    bool mark_satisfied(std::size_t index)
    {
        if (satisfied_bundles[index])
            return false;
        satisfied_bundles[index] = true;
        --required_bundles;
        return true;
    }
    bool all_satisfied() const { return required_bundles == 0; }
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
 * When predecessor tracking is enabled, `PredecessorMode` selects between
 * recording fired bundle witnesses in branch state and returning all bundle
 * members as candidates for projection. `CountBundleOnce` changes bundle
 * accounting for dual ESs, where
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
 * @tparam TrackPredecessors When true, return predecessors from `fire_and_propagate`.
 * @tparam CountBundleOnce When true, track satisfaction per bundle so multiple
 *         compatible members cannot satisfy the same bundle condition twice.
 * @tparam PredecessorMode Chooses history tracking or candidate projection.
 */
template <typename Node, class BundleGetter, class SuccessorGetter, class InhibitedGetter,
          bool TrackPredecessors = false, bool CountBundleOnce = false,
          BundleBFSPredecessorPolicy PredecessorMode = BundleBFSPredecessorPolicy::TrackFired>
    requires NestedEventRangeGetter<BundleGetter, Node> &&
             EventRangeGetter<SuccessorGetter, Node> &&
             EventRangeGetter<InhibitedGetter, Node>
class BundleBFSTracker
{
public:
    using PredecessorResult = std::conditional_t<TrackPredecessors, std::vector<Node>, void>;

    /** Branch-local enabling state for one discovered event. */
    static constexpr bool StoreFiredPredecessors = TrackPredecessors &&
        PredecessorMode == BundleBFSPredecessorPolicy::TrackFired;

    struct PendingState : bundle_bfs_detail::PredecessorHistory<Node, StoreFiredPredecessors>,
                          bundle_bfs_detail::BundleSatisfactionHistory<CountBundleOnce>
    {
    private:
        bool inhibited_ = false;

    public:
        PendingState() = default;
        explicit PendingState(std::size_t requiredBundles)
            : bundle_bfs_detail::BundleSatisfactionHistory<CountBundleOnce>(requiredBundles) {}

        void set_inhibited()
        {
            inhibited_ = true;
            if constexpr (StoreFiredPredecessors)
                std::vector<Node>().swap(this->fired_predecessors);
        }

        bool get_inhibited() const { return inhibited_; }

        bool is_enabled() const
        {
            return !get_inhibited() && this->all_satisfied();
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
     * Removes the fired event from pending state, applies inhibition, and updates
     * successor bundle conditions. Newly enabled successors are written to
     * the caller-provided buffer; predecessors are returned when tracking is on.
     */
    auto fire_and_propagate(const Node &firedNode, std::vector<Node> &newly_enabled) -> PredecessorResult
    {
        newly_enabled.clear();
        std::vector<Node> predecessors;

        if constexpr (TrackPredecessors)
        {
            if constexpr (PredecessorMode == BundleBFSPredecessorPolicy::TrackFired)
            {
                const auto &fired_predecessors = active_watch_list[firedNode].fired_predecessors;
                predecessors.insert(predecessors.end(), fired_predecessors.begin(), fired_predecessors.end());
            }
            else
                for (const auto &bundle : get_bundles(firedNode))
                    predecessors.insert(predecessors.end(), std::begin(bundle), std::end(bundle));
        }

        // 1. Clean up the fired event itself
        active_watch_list.erase(firedNode);

        // 2. Disable conflicting events before updating the enablement relation as there can be an event {a}->b and a#b
        if constexpr (TrackPredecessors)
        {
            const auto inhibited_events = get_inhibited(firedNode);
            predecessors.insert(predecessors.end(), std::begin(inhibited_events), std::end(inhibited_events));
            for (const auto &inh : inhibited_events)
                // If no state exists, create one; its enabling counter is irrelevant once inhibited.
                active_watch_list[inh].set_inhibited();
        }
        else
        {
            for (const auto &inh : get_inhibited(firedNode))
                // If no state exists, create one; its enabling counter is irrelevant once inhibited.
                active_watch_list[inh].set_inhibited();
        }

        // 3. Discover and update successors
        for (const auto &succ : get_successors(firedNode))
        {
            auto &state = register_discovered_node(succ);

            if (state.get_inhibited())
                continue; // No need to update enabling sets for inhibited events, they cannot be enabled anyway. Besides, the counter might not have the right value.

            // Once enabled, further members of an already satisfied bundle
            // must not update its satisfaction state or re-enqueue succ.
            if (state.is_enabled())
                continue;

            bool satisfied_a_bundle = false;
            // Get the bundles of the successor and see which ones contain the fired node.
            for (std::size_t bundle_index = 0; const auto &b : get_bundles(succ))
            {
                if (std::ranges::find(b, firedNode) != std::end(b))
                    satisfied_a_bundle = state.mark_satisfied(bundle_index) || satisfied_a_bundle;
                ++bundle_index;
            }

            if constexpr (StoreFiredPredecessors)
                if (satisfied_a_bundle)
                    state.fired_predecessors.push_back(firedNode);

            if (state.is_enabled())
                newly_enabled.push_back(succ);
        }

        if constexpr (TrackPredecessors)
            return predecessors;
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
