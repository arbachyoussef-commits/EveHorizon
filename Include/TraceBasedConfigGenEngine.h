#pragma once

#include <coroutine>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <ranges>
#include <unordered_set>
#include <utility>

/** A lazy coroutine generator used for configuration results. */
template <typename T>
class ConfigurationGenerator
{
public:
    struct promise_type
    {
        T current_value;

        auto get_return_object()
        {
            return ConfigurationGenerator{std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        auto initial_suspend() noexcept { return std::suspend_always{}; }
        auto final_suspend() noexcept { return std::suspend_always{}; }
        void unhandled_exception() { std::terminate(); }
        auto yield_value(T &&value)
        {
            current_value = std::move(value);
            return std::suspend_always{};
        }
        void return_void() {}
    };

    using handle_type = std::coroutine_handle<promise_type>;

    explicit ConfigurationGenerator(handle_type handle) : handle_(handle) {}
    ConfigurationGenerator(const ConfigurationGenerator &) = delete;
    ConfigurationGenerator &operator=(const ConfigurationGenerator &) = delete;
    ConfigurationGenerator(ConfigurationGenerator &&other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}
    ConfigurationGenerator &operator=(ConfigurationGenerator &&other) noexcept
    {
        if (this != &other)
        {
            if (handle_)
                handle_.destroy();
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }
    ~ConfigurationGenerator()
    {
        if (handle_)
            handle_.destroy();
    }

    bool next()
    {
        if (!handle_)
            return false;
        handle_.resume();
        return !handle_.done();
    }
    T move_value() { return std::move(handle_.promise().current_value); }

private:
    handle_type handle_;
};

/** A configuration is represented as an unordered collection of events. */
template <typename Event>
struct ConfigurationResult
{
    std::unordered_set<Event> events;
};

namespace trace_based_config_detail
{
struct ConfigurationFingerprint
{
    std::uint64_t first = 0;
    std::uint64_t second = 0;
    std::size_t event_count = 0;

    bool operator==(const ConfigurationFingerprint &) const = default;
};

inline std::uint64_t mix64(std::uint64_t value)
{
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

template <typename Event>
ConfigurationFingerprint fingerprint(const std::unordered_set<Event> &events)
{
    // Mix each event hash with two distinct seeds. XOR and addition make both
    // accumulators independent of unordered_set iteration order. This is a
    // compact probabilistic fingerprint, not a collision-free set encoding.
    constexpr std::uint64_t first_seed = 0x243f6a8885a308d3ULL;
    constexpr std::uint64_t second_seed = 0x13198a2e03707344ULL;

    ConfigurationFingerprint result{};
    result.event_count = events.size();
    for (const auto &event : events)
    {
        const auto event_hash = static_cast<std::uint64_t>(std::hash<Event>{}(event));
        result.first ^= mix64(event_hash ^ first_seed);
        result.second += mix64(event_hash ^ second_seed);
    }
    return result;
}

struct FingerprintHash
{
    std::size_t operator()(const ConfigurationFingerprint &fingerprint) const
    {
        const auto combined = fingerprint.first ^ mix64(fingerprint.second) ^
            mix64(static_cast<std::uint64_t>(fingerprint.event_count));
        return static_cast<std::size_t>(mix64(combined));
    }
};
}

/** Adapter for finite DFS results, whose yielded value has a `.path` member. */
struct FiniteTraceAdapter
{
    template <typename Generator>
    bool next(Generator &generator) const { return generator.next(); }

    template <typename Generator>
    auto events(Generator &generator) const
    {
        auto result = generator.move_value();
        return std::move(result.path);
    }
};

/** Adapter for infinite trace generators yielding an event sequence directly. */
struct EventSequenceTraceAdapter
{
    template <typename Generator>
    bool next(Generator &generator) const { return generator.next(); }

    template <typename Generator>
    decltype(auto) events(Generator &generator) const { return generator.get_value(); }
};

/** Adapter that selects the bundled-generator result API from its interface. */
struct AutomaticTraceAdapter
{
    template <typename Generator>
    bool next(Generator &generator) const { return generator.next(); }

    template <typename Generator>
    auto events(Generator &generator) const
    {
        if constexpr (requires { generator.get_value(); })
        {
            return generator.get_value();
        }
        else
        {
            auto result = generator.move_value();
            if constexpr (requires { result.path; })
                return std::move(result.path);
            else
                return result;
        }
    }
};

/**
 * Trace-based configuration generator. It consumes traces through an adapter,
 * converts each event sequence to an unordered set, and deduplicates with a
 * compact 128-bit fingerprint. A fingerprint collision can suppress a
 * distinct configuration, so deduplication is probabilistic rather than
 * exact. The retained fingerprint memory is constant per emitted set.
 * It does not prune or memoize trace exploration; all source traces are still
 * visited. Thus event sets do not stand in for tracker states or histories.
 * This distinction matters for order-sensitive structures such as Extended
 * Bundle ESs. The yielded configurations also carry no maximality information.
 */
template <std::ranges::input_range EventSet, class TraceGenFactory, class TraceAdapter>
struct TraceBasedConfigGenEngine
{
    using Event = std::ranges::range_value_t<EventSet>;
    using EventSetType = std::unordered_set<Event>;

    EventSet events;
    TraceGenFactory traceGenFactory;
    TraceAdapter traceAdapter;

    TraceBasedConfigGenEngine(EventSet &&eventSet, TraceGenFactory factory, TraceAdapter adapter)
        : events(std::forward<EventSet>(eventSet)),
          traceGenFactory(std::move(factory)),
          traceAdapter(std::move(adapter)) {}

    ConfigurationGenerator<ConfigurationResult<Event>> operator()() &
    {
        // Retain only one compact fingerprint per emitted set, rather than
        // retaining every complete configuration. A collision is treated as
        // a duplicate, so this deliberately trades exactness for lower memory.
        std::unordered_set<trace_based_config_detail::ConfigurationFingerprint,
                           trace_based_config_detail::FingerprintHash> emitted;

        auto traceSource = traceGenFactory(events);
        // Some APIs return a trace engine that must be invoked; others (such
        // as a wrapped BFS explorer) return the generator directly.
        auto traces = [&]()
        {
            if constexpr (requires { traceSource.next(); })
                return std::move(traceSource);
            else
                return traceSource();
        }();
        while (traceAdapter.next(traces))
        {
            auto sourceTrace = traceAdapter.events(traces);
            EventSetType configuration;
            for (const auto &event : sourceTrace)
                configuration.insert(event);

            if (emitted.insert(trace_based_config_detail::fingerprint(configuration)).second)
                co_yield ConfigurationResult<Event>{std::move(configuration)};
        }
    }
};

template <class TraceGenFactory, class TraceAdapter = AutomaticTraceAdapter>
auto getTraceBasedConfigGenFactory(
    TraceGenFactory traceGenFactory,
    TraceAdapter traceAdapter = {})
{
    return [traceGenFactory = std::move(traceGenFactory), traceAdapter = std::move(traceAdapter)](auto &&events) mutable
    {
        return TraceBasedConfigGenEngine<decltype(events), TraceGenFactory, TraceAdapter>(
            std::forward<decltype(events)>(events), traceGenFactory, traceAdapter);
    };
}
