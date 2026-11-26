#pragma once

#include <algorithm>
#include <concepts>
#include <functional>
#include <coroutine>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>
#include <unordered_set>

/** Materialize a range as a vector, moving an rvalue std::vector when possible. */
template <std::ranges::input_range Range>
auto materialize_range(Range &&range)
{
    using Value = std::ranges::range_value_t<Range>;
    if constexpr (std::is_same_v<std::remove_cvref_t<Range>, std::vector<Value>> &&
                  !std::is_lvalue_reference_v<Range>)
    {
        return std::forward<Range>(range);
    }
    else
    {
        return std::vector<Value>(std::ranges::begin(range), std::ranges::end(range));
    }
}

template <typename Result>
struct Generator
{
    struct promise_type
    {
        const Result *current_value = nullptr;
        auto get_return_object() { return Generator{handle_type::from_promise(*this)}; }
        auto initial_suspend() { return std::suspend_always{}; }
        auto final_suspend() noexcept { return std::suspend_always{}; }
        void unhandled_exception() { std::terminate(); }
        auto yield_value(Result &value)
        {
            current_value = std::addressof(value);
            return std::suspend_always{};
        }
        void return_void() {}
    };
    
    using handle_type = std::coroutine_handle<promise_type>;
    handle_type h;
    
    Generator(handle_type h) : h(h) {}
    ~Generator() { if (h) h.destroy(); }

    //MANDATORY SAFETY LAYER: Prevent double-destruction handle bugs
    Generator(const Generator&) = delete;
    Generator& operator=(const Generator&) = delete;

    // Support moving the generator out of factory context scopes cleanly
    Generator(Generator&& other) noexcept : h(other.h) { other.h = nullptr; }
    Generator& operator=(Generator&& other) noexcept {
        if (this != &other) {
            if (h) h.destroy();
            h = other.h;
            other.h = nullptr;
        }
        return *this;
    }

    bool next()
    {
        if (!h) return false;
        h.resume();
        return !h.done();
    }
    
    // Marked const so that the wrapper method itself can be invoked on const generator instances
    const Result &get_value() const { return *h.promise().current_value; }
};

// Keep the trace-specific name as a compatibility alias while using the same
// coroutine owner and value access implementation for traces and other results.
template <typename Node>
using TraceGenerator = Generator<std::vector<Node>>;

template <class Event>
struct Poset{
    std::vector<Event> events;
    std::vector<std::pair<Event, Event>> order;  // Represents the partial order as a set of pairs (a, b) where a < b
    
    void sortAndProjectOrderOnEvents() {
        std::sort(events.begin(), events.end());
        
        //Remove any pairs that reference events not in the event set
        auto end = std::remove_if(order.begin(), order.end(), [&](const std::pair<Event, Event>& p) {
            return !std::ranges::binary_search(events, p.first) || !std::ranges::binary_search(events, p.second);
        });
        order.erase(end, order.end());

        //Sort the relation to insure a consistent order for comparison and testing
        std::sort(order.begin(), order.end());
    }

    void clear() {
        events.clear();
        order.clear();
    }

    bool operator==(const Poset<Event>& other) const = default;
};

namespace generator_detail
{
inline void combine_hash(std::size_t &seed, std::size_t value)
{
    seed ^= value + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

template <typename Result>
std::size_t hash_result(const Result &result)
{
    return std::hash<Result>{}(result);
}

template <typename Value, typename Allocator>
std::size_t hash_result(const std::vector<Value, Allocator> &values)
{
    std::size_t seed = values.size();
    for (const auto &value : values)
        combine_hash(seed, std::hash<Value>{}(value));
    return seed;
}

template <typename Event>
std::size_t hash_result(const Poset<Event> &poset)
{
    std::size_t seed = hash_result(poset.events);
    combine_hash(seed, poset.order.size());
    for (const auto &[predecessor, event] : poset.order)
    {
        combine_hash(seed, std::hash<Event>{}(predecessor));
        combine_hash(seed, std::hash<Event>{}(event));
    }
    return seed;
}
}

/** Yield results with distinct hashes; hash collisions can suppress unequal results. */
template <typename Result>
Generator<Result> uniqueGenerator(Generator<Result> source)
{
    std::unordered_set<std::size_t> seen_hashes;
    while (source.next())
    {
        const auto &value = source.get_value();
        if (seen_hashes.insert(generator_detail::hash_result(value)).second)
        {
            Result yielded_value = value;
            co_yield yielded_value;
        }
    }
}
