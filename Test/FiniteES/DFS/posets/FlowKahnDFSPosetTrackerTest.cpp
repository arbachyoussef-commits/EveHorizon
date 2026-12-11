#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "FiniteES/DFS/posets/DFSPosetGenerator.h"
#include "FiniteES/DFS/posets/PosetTrackers.h"

using testing::UnorderedElementsAreArray;

TEST(FlowTraceExplorerTest, ProducesExpectedFlowPosets)
{
    const std::vector<std::string> events{"A", "B", "C", "E"};
    auto predecessors = [](const std::string &event) -> std::vector<std::string>
    {
        return event == "E" ? std::vector<std::string>{"A", "B", "C"} : std::vector<std::string>{};
    };
    auto conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "A") return {"B"};
        if (event == "B") return {"A", "C"};
        if (event == "C") return {"B"};
        return {};
    };

    auto tracker_factory = getFlowKahnDFSPosetTrackerFactory(predecessors, conflicts);
    auto engine = getFiniteDFSPosetGenFactory(tracker_factory)(events);
    auto generator = engine();
    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.move_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"A"}, {}}, {{"C"}, {}}, {{"B"}, {}},
        {{"A", "C"}, {}}, {{"A", "C"}, {}},
        {{"B", "E"}, {{"B", "E"}}},
        {{"A", "C", "E"}, {{"A", "E"}, {"C", "E"}}},
        {{"A", "C", "E"}, {{"A", "E"}, {"C", "E"}}},
    };
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected))
        << "The generated posets do not match the expected posets:\nExpected: "
        << posetsToString(expected) << "\nActual: " << posetsToString(posets);
}
