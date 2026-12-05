#pragma once

#include <unordered_map>
#include <vector>
#include <memory>
#include <functional>
#include "EveHorizonConcepts.h"

template<bool TrackPredecessors_>
struct EnablingSetMetadata
{
    // If we iterate over the enabling sets of a target event, this is the index of this enabling set in that list.
    std::size_t set_index_wrt_target;
};

template<>
struct EnablingSetMetadata<false>
{

};

template <bool TrackPredecessors_>
struct NodePredecessorInfo
{
    std::vector<std::size_t> satisfied_sets; // Indices of enabling sets satisfied so far. If non-empty, causality is met

    bool sets_satisfied() const
    {
        return !satisfied_sets.empty();
    }

    void mark_set_satisfied(std::size_t set_index)
    {
        satisfied_sets.push_back(set_index);
    }

    void mark_set_unsatisfied(std::size_t set_index)
    {
        auto it = std::ranges::find(satisfied_sets, set_index);
        if (it != std::end(satisfied_sets))
            satisfied_sets.erase(it);
    }

};

template <>
struct NodePredecessorInfo<false>
{
    std::size_t satisfied_sets = 0; // If > 0, causality is met

    bool sets_satisfied() const
    {
        return satisfied_sets > 0;
    }

    void mark_set_satisfied(std::size_t)
    {
        ++satisfied_sets;
    }

    void mark_set_unsatisfied(std::size_t)
    {
        --satisfied_sets;
    }
};

/**
 * StableKahnDFSTracker is a state tracker used for Kahn's algorithm of generating traces specific to Stable Event Structures, which have a more complex enabling condition than Prime ES. In a Stable ES, an event can be enabled by multiple "enabling sets" of events, where each set is an AND-set of events (i.e., all events in the set must have fired for that set to be satisfied), and the overall enabling condition is an OR over those sets (i.e., at least one enabling set must be satisfied for the event to be enabled).
 * The StableKahnDFSTracker maintains the state of which events have fired, how many enabling sets for each event have been satisfied, and how many conflicts are currently active for each event. This allows it to efficiently determine which events are currently enabled and to update the state when events are fired or retracted.
 * This tracker can be used to explore traces of a sub-set of events (say a configuration), or the whole set of events.
 * The enabling sets are represented as a vector of vectors, where each inner vector represents an AND-set of events that can enable the target event. The tracker keeps track of how many events in each enabling set have fired, and when an enabling set becomes fully satisfied (all its events have fired), it increments the count of satisfied sets for the target event. An event is enabled if at least one of its enabling sets is satisfied.
 * The tracker also handles conflicts by keeping a count of how many conflicting events have fired for each event, and an event is not enabled if it has any active conflicts.
 * Note: this tracker does not check the stability condition of the event structure (i.e., that no two enabling sets of the same event can be satisfied at the same time), as it assumes that the input event structure is already a valid Stable ES. It simply implements the enabling and conflict logic according to the definition of Stable ES.
 */
template <std::ranges::input_range EventSet, typename EnablersGetter, typename ConflictGetter, bool TrackPredecessors = false>
    requires NestedEventRangeGetter<EnablersGetter, std::ranges::range_value_t<EventSet>> &&
             EventRangeGetter<ConflictGetter, std::ranges::range_value_t<EventSet>>
class StableKahnDFSTracker
{

    using Event = std::ranges::range_value_t<EventSet>;

    struct EnablingSet : EnablingSetMetadata<TrackPredecessors>
    {
        Event target;
        std::size_t remaining; // How many nodes in this AND-set still need to fire
        const std::size_t initial_count;

        EnablingSet(Event target, std::size_t remaining, std::size_t initial_count)
            : target(target), remaining(remaining), initial_count(initial_count) {}
    };

    struct NodeState : NodePredecessorInfo<TrackPredecessors>
    {
        //std::size_t satisfied_sets = 0; // If > 0, causality is met
        std::size_t conflict_count = 0;
        bool fired = false;
        std::vector<std::size_t> sets_i_belong_to;

        bool is_enabled() const
        {
            return !fired && conflict_count == 0 && NodePredecessorInfo<TrackPredecessors>::sets_satisfied();
        }
    };

    std::unordered_map<Event, NodeState> registry;
    std::vector<EnablingSet> all_sets;
    ConflictGetter get_conflicts;
    EnablersGetter get_enablers;

public:
    StableKahnDFSTracker(const EventSet &events, EnablersGetter get_enablers, ConflictGetter get_conf) : get_conflicts(get_conf), get_enablers(get_enablers)
    {
        for (const auto &e : events)
        {
            for (std::size_t idex = 0; const auto &set : get_enablers(e))
            {
                auto &s = all_sets.emplace_back(e, set.size(), set.size());
                
                if constexpr (TrackPredecessors){
                    s.set_index_wrt_target = idex++;
                }

                if (s.initial_count == 0)
                    registry[e].mark_set_satisfied(all_sets.size() - 1); // If the enabling set is empty, it is satisfied by default
                else
                    for (const auto &dep : set)
                        registry[dep].sets_i_belong_to.push_back(all_sets.size() - 1);
            }
        }
    }

    bool is_enabled(const Event &e) const
    {
        auto it = registry.find(e);
        return it != registry.end() && it->second.is_enabled();
    }

    void push(const Event &e)
    {
        auto &s = registry[e];
        s.fired = true;
        for (const auto &set_idx : s.sets_i_belong_to)
        {
            auto &set = all_sets[set_idx];
            if (--set.remaining == 0)
                registry[set.target].mark_set_satisfied(set_idx);
        }
        for (const auto &c : get_conflicts(e))
            ++registry[c].conflict_count;
    }

    void pop(const Event &e)
    {
        auto &s = registry[e];
        for (const auto &c : get_conflicts(e))
            --registry[c].conflict_count;
        for (const auto &set_idx : s.sets_i_belong_to)
        {
            auto &set = all_sets[set_idx];
            if (set.remaining == 0)
                registry[set.target].mark_set_unsatisfied(set_idx);
            ++set.remaining;
        }
        s.fired = false;
    }
    
    auto poset_predecessors(const Event &e) const requires TrackPredecessors
    {
        auto & state = registry.at(e);
        if (!state.fired)
            throw std::runtime_error("Event is not fired"); // No enabling set satisfied, no predecessors to return
        
        auto idx = state.satisfied_sets.front(); // If more than one enabling set is satisfied (which shall not be the case for stable structures), consider the first satisfied set index
        
        // Return the target of that enabling set as the predecessor
        for (auto idex_wrt_target = all_sets[idx].set_index_wrt_target; const auto &set : get_enablers(e))
        {
            if (idex_wrt_target-- == 0)
                return materialize_range(set);
        }
        throw std::runtime_error("The enabling set index is out of bounds. get_enablers might be returning different results upon each call"); // Should not reach here if the enabling sets are consistent
    }
};

template<bool TrackPredecessors = false, class EnablersGetter, class ConflictGetter>
auto getStableKahnDFSTrackerFactory(EnablersGetter get_enablers, ConflictGetter get_confs)
{
    return [get_enablers, get_confs](auto &&events)
    {
        return StableKahnDFSTracker<decltype(events), EnablersGetter, ConflictGetter, TrackPredecessors>(std::forward<decltype(events)>(events), get_enablers, get_confs);
    };
}
