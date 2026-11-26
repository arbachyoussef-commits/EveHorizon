#pragma once

#include <vector>
#include <unordered_map>
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include "EveHorizonConcepts.h"

template <typename Event, class EnablingSetsGetter, class SuccessorGetter, class ConflictsGetter, bool TrackPredecessors = false>
    requires NestedEventRangeGetter<EnablingSetsGetter, Event> &&
             EventRangeGetter<SuccessorGetter, Event> &&
             EventRangeGetter<ConflictsGetter, Event>
class StableBFSTracker
{
public:
    using PropagationResult = std::conditional_t<TrackPredecessors, FireResult<Event>, std::vector<Event>>;

    struct EventState
    {
        // Tracks how many nodes of EACH enabling set have fired. Once any element in this vector hits 0, that event is enabled.
        std::vector<std::size_t> missing_counts_per_set;

    private:
        bool inhibited_ = false;

    public:
        void set_inhibited()
        {
            inhibited_ = true;
            missing_counts_per_set = {};
        }

        bool get_inhibited() const { return inhibited_; }

        size_t get_satisfied_set_index() const
        {
            for (size_t i = 0; i < missing_counts_per_set.size(); ++i)
                if (missing_counts_per_set[i] == 0)
                    return i;
            throw std::runtime_error("No enabling set is satisfied.");
        }

        bool is_enabled() const
        {
            //Use a function object for cleaner code: std::logical_not(x) returns true iff x == 0
            return !get_inhibited() && std::ranges::any_of(missing_counts_per_set, std::logical_not{});
        }
    };

private:
    // Stable Causality: Node -> List of alternative histories (OR of ANDs)
    EnablingSetsGetter get_enabling_sets_;
    SuccessorGetter get_successors_;
    ConflictsGetter get_conflicts_;

    // Standard hash map layout: intuitive, robust, and clean
    std::unordered_map<Event, EventState> active_watch_list_;

    std::vector<Event> get_satisfied_set_of(const Event &event) const
        requires TrackPredecessors
    {
        const auto it = active_watch_list_.find(event);
        if (it == active_watch_list_.end())
            throw std::runtime_error("Event not found in active watch list.");

        const auto satisfied_index = it->second.get_satisfied_set_index();
        auto enabling_sets = get_enabling_sets_(event);
        //Take the nth set, where n is the index of the first satisfied enabling set, and return it as a vector.
        const auto set = std::ranges::next(std::ranges::begin(enabling_sets), satisfied_index, std::ranges::end(enabling_sets));
        return materialize_range(*set);
    }

public:
    /**
     * Constructor for the StableBFSTracker.
     * @param enabling_sets_getter A callable that retrieves the enabling sets for a given event. It must return the exact same enabling sets for an event (in the same order) if it is called multiple times, as the tracker relies on consistent indexing to update missing counts correctly.
     * @param successores_getter A callable that retrieves the successors for a given event.
     * @param conflicts_getter A callable that retrieves the conflicts for a given event.
     */
    StableBFSTracker(auto enabling_sets_getter, auto successores_getter, auto conflicts_getter)
        : get_enabling_sets_(enabling_sets_getter), get_successors_(successores_getter), get_conflicts_(conflicts_getter) {}

    EventState &register_discovered_node(const Event &n)
    {
        auto itr = active_watch_list_.find(n);

        if (itr != active_watch_list_.end()) // Already watching
            return itr->second;

        const auto &enablers = get_enabling_sets_(n);
        EventState state;

        // Little optimization: reserve vector capacity upfront based on the number of enabling sets. This is a minor detail but it can save us some reallocations in cases where events have many alternative enabling sets.
        if constexpr (std::ranges::forward_range<decltype(enablers)>)
        { // Otherwise we cannot iterate twice on the same range
            state.missing_counts_per_set.reserve(std::size(enablers));
        }

        // For each alternative history, store the number of missing predecessors
        for (const auto &set : enablers)
            state.missing_counts_per_set.push_back(std::size(set));

        return active_watch_list_.emplace(n, std::move(state)).first->second; // TODO check the failure
    }

    // O(1) condition: At least one enabling set has 0 missing requirements, and no active conflicts
    bool is_enabled(const Event &n) const
    {
        auto it = active_watch_list_.find(n);
        return it != active_watch_list_.end() && it->second.is_enabled();
    }

    /**
     * Incremental Stable Step
     * Mutates local branch counters and removes elements aggressively.
     */
    PropagationResult fire_and_propagate(const Event &firedEvent)
    {
        std::vector<Event> predecessors;
        if constexpr (TrackPredecessors)
            predecessors = get_satisfied_set_of(firedEvent);

        std::vector<Event> newly_enabled;

        // 1. Clean up memory: The event has fired, drop it from the watcher
        active_watch_list_.erase(firedEvent);

        // 2. Propagate Symmetric Conflicts. Do it before setting the enablement counters, as there might be an event {a}->b & b#a
        for (const auto &conf : get_conflicts_(firedEvent))
            // FiredEvent has occurred, meaning everything in symmetric conflict with it is now inhibited.
            active_watch_list_[conf].set_inhibited(); // If no state, create a fresh one and mark it as inhibited.

        // 3. Propagate causality to potential successors
        for (const auto &succ : get_successors_(firedEvent))
        {
            auto &state = register_discovered_node(succ);
            const bool was_enabled = state.is_enabled();

            if (state.get_inhibited())
                continue; // No need to update enabling sets for inhibited events, they cannot be enabled anyway. Besides, the vector might not be filled with values.

            // We fetch enabling sets (assuming they are returned in the same order as when we registered the node) and decrement the corresponding counters for each set that contains the fired event.
            // We need the index to know which counter to decrement, but we cannot use an index on the enabling-sets range as it might not be a random-access range. Instead, we can just maintain a separate index variable that increments each time we move to the next enabling set.
            for (std::size_t set_index = 0; const auto &set : get_enabling_sets_(succ))
            {
                // If the fired event satisfies a component of this specific history path...
                if (std::ranges::find(set, firedEvent) != std::end(set))
                    // Find the corresponding missing count and decrement it
                    --state.missing_counts_per_set[set_index];
                ++set_index;
            }

            if (!was_enabled && state.is_enabled())
                newly_enabled.push_back(succ);
        }

        if constexpr (TrackPredecessors)
            return {std::move(predecessors), std::move(newly_enabled)};
        else
            return newly_enabled;
    }
};
