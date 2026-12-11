## EveHorizon
A high-performance, C++20 library for the on-the-fly linearization, verification, and configuration analysis of concurrent event systems.
Designed specifically for massive event volumes and robust integration into broader model checkers, simulation environments, and formal verification pipelines.
------------------------------
## 🌌 The Philosophy & Core Pillars
Distributed and concurrent systems often generate vast state spaces where the order and legitimacy of execution are difficult to verify. EveHorizon is built around a singular metaphor: the Horizon represents the precise boundary of events sitting on the threshold of execution. By tracking and managing this local wavefront, EveHorizon explores complex event structures without drowning in global state graphs.
The design philosophy of EveHorizon is built upon four fundamental architectural choices:
## 1. Three Trace-Generation Models
EveHorizon provides three coroutine-based generators. Each can yield prefixes on demand and each has an explicit poset-generation entry point. The generators differ in the structure they expect, traversal order, and how they maintain search state.

| Generator | Intended input | Traversal order | Search state | Useful properties and trade-offs |
| --- | --- | --- | --- | --- |
| **Finite ES: Kahn-style DFS** (`Include/FiniteES/DFS/DFSTraceGenerator.h`) | A supplied, complete finite event range | Depth first; emits a prefix before exploring its extensions | One tracker is updated with `push`/`pop`; enabled candidates are selected from the supplied events at each prefix | `getFiniteDFSTraceGenFactory` emits `TraceResult` values; `getFiniteDFSPosetGenFactory` emits `Poset<Event>` values. It does not avoid the potentially exponential number of traces. |
| **Infinite ES: hybrid BFS** (`Include/InfiniteES/BFS/BFSTraceGenerator.h`) | Initial roots and a BFS tracker that discovers successors as events fire | Breadth first by trace length | Queue of branch states; each queued branch carries a copied tracker and its local frontier | `getInfiniteBFSTraceGenFactory` emits traces; `getInfiniteBFSPosetGenFactory` emits posets. With finite branching, it will not spend all its time down one infinite branch. Memory can grow with the breadth of the explored levels and the size of copied tracker states. |
| **Infinite ES: generative DFS** (`Include/InfiniteES/DFS/DFSTraceGenerator.h`) | Initial roots, a generative DFS tracker, and a trace-limit predicate | Depth first; explores a branch before its siblings | One tracker is advanced and rolled back with `push`/`pop`; successors are discovered as the search proceeds | `getInfiniteDFSTraceGenFactory` emits event sequences; `getInfiniteDFSPosetGenFactory` emits posets. A matching limit predicate prunes that prefix and its descendants. `NeverPruneTrace{}` is available for explicitly unbounded traversal; DFS may follow an infinite branch indefinitely, so it does not provide BFS's fairness. |

Trace and poset generation use separate named APIs throughout. The finite generator receives the complete event range and can report maximality in trace mode; poset mode yields the event set and order relation instead. The infinite generators start from roots and obtain newly enabled events incrementally, without a maximality flag. The finite and infinite names describe the intended model/input, not a guarantee that exploration terminates.

Poset tracker types, factories, and generator entry points live in a `posets/` subdirectory for each traversal: `InfiniteES/BFS/posets`, `InfiniteES/DFS/posets`, and `FiniteES/DFS/posets`. Each contains a `PosetTrackers.h` aggregator and a dedicated tracker header per supported ES type. These types are aliases or thin adapters over the trace tracker implementations, so enablement and backtracking logic stays shared.

Choose **finite Kahn-style DFS** when the event set is known and finite and maximal-trace information is useful. Choose **infinite BFS** when reaching prefixes in increasing length matters and the frontier can fit in memory. Choose **infinite DFS** when exploring deeply with lower queue pressure is preferable and the model or a trace limiter gives adequate control over long or infinite branches. Performance depends on the event structure, tracker, and branching pattern; these trade-offs should be measured on representative workloads.

For infinite BFS over bundle-based structures, `BundleBFSTracker` handles ordinary Bundle ES semantics, where members of an enabling bundle are pairwise conflicting. `DualBFSTracker` reuses the same tracker implementation with bundle counting enabled: compatible members may both occur, but they satisfy their shared bundle condition only once. Both trackers generate traces through `getInfiniteBFSTraceGenFactory`.

## Configuration Generation from Traces
`Include/TraceBasedConfigGenEngine.h` provides `TraceBasedConfigGenEngine` and `getTraceBasedConfigGenFactory` for lazily generating configurations from a trace generator. The engine converts each yielded event sequence into an unordered event set and retains a compact 128-bit fingerprint to suppress duplicate outputs from different linearizations. This reduces deduplication memory to a fixed-size fingerprint per emitted set instead of retaining every full set.

The factory defaults to `AutomaticTraceAdapter`, which recognizes finite `TraceResult` values with a `.path` and infinite generators that expose `get_value()` directly. `FiniteTraceAdapter{}` and `EventSequenceTraceAdapter{}` are available when an explicit adapter is useful. The factory may return either a trace engine callable with `operator()`, or a trace generator directly. For example, with a finite trace factory:

```cpp
auto trace_factory = getFiniteDFSTraceGenFactory(tracker_factory);
auto config_factory = getTraceBasedConfigGenFactory(trace_factory);

auto config_engine = config_factory(events);
auto configurations = config_engine();
while (configurations.next())
{
    const auto configuration = configurations.move_value();
    // Consume configuration.events as an unordered_set<Event>.
}
```

The generated configuration does not include a maximality flag. Fingerprint-based deduplication is probabilistic: a collision, while unlikely with the 128-bit fingerprint, can cause a distinct configuration to be suppressed. This is a trace-based adapter: it still explores every source trace, then deduplicates the resulting sets. It does not save work by merging search states that have the same event set. This distinction matters for order-sensitive structures such as Extended Bundle ESs, where histories with the same events may have different future behavior. Use the output as a collection of likely unique event sets; do not infer that one set determines every reachable extension or maximality property.

## 2. Infinite ES BFS Poset Generation
The hybrid BFS engine can emit a `Poset<Event>` for every reachable trace prefix, in addition to emitting event sequences. Include `InfiniteES/BFS/posets/BFSPosetGenerator.h` and the header for the chosen tracker, then call `getInfiniteBFSPosetGenFactory` with the initial roots and a BFS poset tracker:

```cpp
auto tracker_factory = getPrimeBFSPosetTrackerFactory<Event>(
    get_predecessors, get_successors, get_conflicts);

auto engine = getInfiniteBFSPosetGenFactory(
    initial_roots,
    tracker_factory());
auto generator = engine();

while (generator.next())
{
    const Poset<Event> &poset = generator.get_value();
    // Consume poset.events and poset.order.
}
```

`Poset<Event>` contains the events in the prefix and an `order` vector of `(predecessor, event)` pairs. Whenever an event fires, the tracker returns predecessor candidates with the newly enabled events. The generator adds a pair from each candidate to the fired event, then projects the relation onto the events in that prefix: any pair with an endpoint outside the prefix is removed. The generator sorts the event list and order pairs for consistent output. It does not compute reflexive or transitive closure.

The way a tracker determines predecessor candidates depends on the event-structure type. Some relations are static, so the tracker can return the event's declared predecessors directly. Stable ESs have alternative enabling explanations whose selected set depends on the events fired in that run, so their trackers retain enough branch-local state to recover the set that enabled an event.

| Event structure | BFS poset tracker | How it obtains predecessor candidates |
| --- | --- | --- |
| Prime | `PrimeBFSPosetTracker` | Returns all declared causal predecessors. The causal relation is fixed, so no run-specific predecessor history is needed. |
| Bundle | `BundleBFSPosetTracker` | By default, tracks which bundle members actually fired and returns those witnesses. `ReturnCandidates` instead returns every member of the fired event's enabling bundles and all events it inhibits; projection filters candidates absent from the run. |
| Extended Bundle | `ExtendedBundleBFSPosetTracker` | Uses the bundle predecessor policy and includes inhibitor candidates for asymmetric conflicts. |
| Stable | `StableBFSPosetTracker` | Tracks enabling progress per alternative history. When the event fires, it returns the complete enabling set that was satisfied for that run; this preserves which history enabled it. |
| Flow | `FlowBFSPosetTracker` | Returns all declared causal predecessors, as for prime ESs. Flow enabling can allow some of them to remain unfired, so projection removes those absent from the run. |
| Dual (bundle-based) | Not provided | Dual ESs admit multiple possible definitions of their associated posets. Without a selected definition, there is no single predecessor relation for a tracker to emit. `DualBFSTracker` supports trace generation only. |

The library does not provide proper poset generation for dual ESs. Multiple definitions are possible for the poset associated with a dual ES, so choosing one would impose semantics that are not canonical across those definitions. The `DualBFSTracker` is intended for trace generation; it should not be used as a dual ES poset tracker.

Projection is useful when a tracker can cheaply return a safe superset of candidates. For example, a prime or flow tracker can return the full static predecessor list, while the generator keeps only predecessors present in the current prefix. For bundles, `BundleBFSPredecessorPolicy::ReturnCandidates` returns all members of the fired event's enabling bundles: in a valid Bundle ES, members of each bundle conflict pairwise, so projection retains the member that fired in the run. Both policies include inhibitor candidates; projection keeps only inhibited events that occurred earlier in the run. Stable trackers still need to track which enabling set was satisfied, because projection cannot recover that choice.

`BundleBFSPosetTracker` supports two compile-time policies. The default `BundleBFSPredecessorPolicy::TrackFired` stores only bundle members that fired in each branch's pending tracker state. Choose it when bundles are large or many members will be absent from a run, and per-branch history remains affordable. `BundleBFSPredecessorPolicy::ReturnCandidates` stores no predecessor history in pending states, but constructs a temporary list containing every member of each fired event's bundles when that event fires. Choose it when copying tracker state across a wide BFS frontier is the main memory cost and bundles are modest. Both policies produce the same posets for valid Bundle ESs; `ReturnCandidates` relies on pairwise conflict within each bundle and is not a policy for Dual ES posets.

```cpp
using HistoryTracker = BundleBFSPosetTracker<Event, Bundles, Successors, Inhibitors>;
using CandidateTracker = BundleBFSPosetTracker<
    Event, Bundles, Successors, Inhibitors,
    BundleBFSPredecessorPolicy::ReturnCandidates>;
```

Different traces can produce the same poset. To filter repeated outputs, wrap the generator with `uniqueGenerator` from `InfiniteES/Util.h`:

```cpp
auto unique_posets = uniqueGenerator(
    getInfiniteBFSPosetGenFactory(initial_roots, tracker)());
```

The wrapper stores result hashes rather than full posets, reducing memory use. Hash collisions can cause distinct results to be treated as duplicates.

## 3. Infinite ES DFS Poset Generation

Infinite DFS uses a named poset generator factory and dedicated poset tracker factory. Include the DFS poset headers and choose the tracker factory for the ES type:

```cpp
auto tracker_factory = getPrimeDFSPosetTrackerFactory<EventSet>(
    get_predecessors, get_successors, get_conflicts);
auto poset_factory = getInfiniteDFSPosetGenFactory<EventSet>(
    tracker_factory, NeverPruneTrace{});
auto engine = poset_factory(initial_roots);
auto generator = engine();

while (generator.next())
{
    const Poset<Event> &poset = generator.get_value();
    // Consume poset.events() and poset.order().
}
```

The generator queries each event's `poset_predecessors` from the current DFS tracker state while building the poset. The tracker chooses the appropriate predecessor semantics for its ES type; Stable trackers retain the selected enabling history, while Prime and Flow trackers return their static causal predecessors. Bundle trackers return bundle and inhibitor candidates for projection.

## 4. Finite ES DFS Poset Generation and Validation
Finite DFS can emit a poset for each trace prefix. Use the event-structure-specific poset tracker factory and the dedicated poset generator factory:

```cpp
auto tracker_factory = getPrimeKahnDFSPosetTrackerFactory(get_predecessors, get_conflicts);
auto poset_generator_factory = getFiniteDFSPosetGenFactory(tracker_factory);
auto engine = poset_generator_factory(events);
auto generator = engine();

while (generator.next())
{
    Poset<Event> poset = generator.move_value();
    // Consume poset.events() and poset.order().
}
```

`getFiniteDFSPosetGenFactory` yields `Poset<Event>` values. The tracker supplies the predecessor candidates for each fired event; the generator builds the order relation and projects it onto the events in the current prefix. As with the BFS poset generator, it does not compute reflexive or transitive closure. Different traces may yield the same poset.

The finite tracker factories expose predecessor information in ways suited to each ES type:

| Event structure | Tracker factory | Predecessor information |
| --- | --- | --- |
| Prime | `getPrimeKahnDFSPosetTrackerFactory` | Returns the declared causal predecessors. |
| Stable | `getStableKahnDFSPosetTrackerFactory` | Tracks the satisfied enabling history and returns that history's events. |
| Bundle | `getBundleKahnDFSPosetTrackerFactory` | Returns members of the event's enabling bundles and applicable inhibitor events; projection keeps the ones present in the prefix. |
| Flow | `getFlowKahnDFSPosetTrackerFactory` | Returns the declared causal predecessors; projection removes those absent from the prefix. |

For Prime and Flow, the causal relation is static, so no run-specific predecessor history is needed. Stable must track which enabling set became satisfied. Bundle can return all bundle members and let projection filter absent events; it also provides inhibitor candidates for asymmetric conflict order.

`isPoset` in `Include/FiniteES/DFS/posets/PosetChecker.h` checks a candidate against the posets generated by a finite DFS factory. Pass a factory configured for the event-structure type and with poset output enabled:

```cpp
auto tracker_factory = getPrimeKahnDFSPosetTrackerFactory(get_predecessors, get_conflicts);
auto poset_generator_factory = getFiniteDFSPosetGenFactory(tracker_factory);
auto check = isPoset(candidate, poset_generator_factory);

if (check)
{
    // candidate is generated by this event structure on candidate.events().
}
else if (check.right_order)
{
    // The event set is reachable, and right_order is a generated order relation.
}
```

`PosetCheckResult` converts to `bool` through `is_poset`. If the event set is reachable but the candidate's order differs, `right_order` contains a generated order for that event set. If no generated poset reaches the full event set, `right_order` is empty. The supplied order must contain only the predecessor pairs emitted by the tracker: `isPoset` does not add reflexive pairs or compute transitive closure, so reflexive or transitive pairs in the candidate relation make it differ from the generated relation. The check explores traces over the supplied event set, so its worst-case work can grow with the number of event orderings.

## 4. Structural Extensibility: Decoupling Trackers from Search Engines
EveHorizon completely separates how an event structure evaluates rules from how the search space is navigated.

* The Trackers: Trackers serve as pure, encapsulated logic backends. They handle the mathematical constraints of various event structure types—whether it's the strict precedence of Prime Structures, the alternative enabling histories of Stable Structures, the complex AND-of-ORs constraints of Bundle Structures, or the non-inherited local restrictions of Flow Event Structures. For each type of event structures, there is a tracker implemented that represents that kind of structure.
* The Explorers: The explorers are universal, algorithmic drivers. They consume trackers via compile-time interfaces, remaining entirely oblivious to whether they are traversing an Extended Bundle system or a standard Petri Net unfolding.
* Graph Representation: To abstract from the way an event structure is represented, ie how the graphs of causality and conflict are represented (eg through a 2D array, a map, etc), getters are used. For instance, causality is represented through a function that given an event, it returns the list of predecessors in case of a prime event structure, or the list of enabling bundles in case of a bundle event structure, and so on. The same applies to the conflict relation.


       [ Custom Event Logic Functors / Getters ]
                         │
                         ▼
        [ Stateless / Stateful Trackers ] ◄── Encapsulated Rules
                         │
                         ▼  (Verified by C++20 Concepts)
       [ Universal Trace / Poset Generation Engines ] ◄── Reusable Algorithms
                         │
                         ▼
       [ Traces / Posets / Deadlock Reports ] ◄── The application

## 5. High-Performance Engineering: Zero-Allocation and Modern C++
EveHorizon is engineered for modern hardware, optimizing execution speed and minimizing memory overhead through standard C++ semantics:

* Asynchronous Coroutines: Search loops use lazy coroutine generators. Computation pauses at every co_yield suspension boundary, generating data only when requested. This gives the caller control over when to stop generating traces or posets.
* Move Semantics & Lifetime Isolation: Generated values are exposed through the generator while its coroutine is suspended, avoiding generation of later results until requested.
* Reference-Qualified Engines: Member execution boundaries use reference qualifiers (eg explore() & vs explore() && = delete). The compiler actively forbids launching executions on rvalue temporaries, catching dangling-pointer vulnerabilities at compile time.
* Contiguous Cache Alignment: Wherever possible, scattered tree lookups are replaced with binary searches over sorted std::vector chunks.

------------------------------
## 📈 Integration & Verification Use Case
EveHorizon is explicitly structured to act as an underlying validation framework. Higher-level analysis routines, such as configuration checkers and deadlock detectors, can consume this module with minimal integration overhead.

