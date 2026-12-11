#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "FiniteES/DFS/posets/DFSPosetGenerator.h"
#include "FiniteES/DFS/posets/PosetTrackers.h"

using testing::UnorderedElementsAreArray;

TEST(PrimeKahnTraceExplorerTest, ComplexCausalityAndConflictProducesExpectedPosets)
{
    std::vector<std::string> events{"e1", "e2", "e3", "e4"};
    auto predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        return event == "e3" ? std::vector<std::string>{"e1", "e2"} : std::vector<std::string>{};
    };
    auto conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e4") return {"e3"};
        if (event == "e3") return {"e4"};
        return {};
    };

    auto tracker_factory = getPrimeKahnDFSPosetTrackerFactory(predecessors, conflicts);
    auto engine = getFiniteDFSPosetGenFactory(tracker_factory)(events);
    auto generator = engine();
    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.move_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"e1"}, {}}, {{"e2"}, {}}, {{"e4"}, {}},
        {{"e2", "e4"}, {}}, {{"e2", "e4"}, {}},
        {{"e1", "e4"}, {}}, {{"e1", "e4"}, {}},
        {{"e1", "e2"}, {}}, {{"e1", "e2"}, {}},
        {{"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}},
        {{"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}},
        {{"e1", "e2", "e4"}, {}}, {{"e1", "e2", "e4"}, {}},
        {{"e1", "e2", "e4"}, {}}, {{"e1", "e2", "e4"}, {}},
        {{"e1", "e2", "e4"}, {}}, {{"e1", "e2", "e4"}, {}},
    };
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected))
        << "The generated posets do not match the expected posets:\nExpected: "
        << posetsToString(expected) << "\nActual: " << posetsToString(posets);
}

TEST(PrimeKahnTraceExplorerTest, TransitiveCausalityProducesTransitivePosetOrder)
{
    const std::vector<std::string> events{"a", "b", "c"};
    auto predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "b") return {"a"};
        if (event == "c") return {"a", "b"};
        return {};
    };
    auto conflicts = [](const std::string &) -> std::vector<std::string> { return {}; };

    auto tracker_factory = getPrimeKahnDFSPosetTrackerFactory(predecessors, conflicts);
    auto engine = getFiniteDFSPosetGenFactory(tracker_factory)(events);
    auto generator = engine();
    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.move_value());

    const Poset<std::string> transitive_chain{
        {"a", "b", "c"}, {{"a", "b"}, {"a", "c"}, {"b", "c"}}};
    EXPECT_THAT(posets, testing::Contains(transitive_chain));
}
