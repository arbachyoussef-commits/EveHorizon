#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "FiniteES/DFS/posets/DFSPosetGenerator.h"
#include "FiniteES/DFS/posets/PosetTrackers.h"

using testing::UnorderedElementsAreArray;

TEST(StableKahnTraceExplorerTest, ProducesExpectedStablePosets)
{
    const std::vector<std::string> events{"R1", "R2", "S", "A", "B", "C"};
    auto enablers = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "R1" || event == "R2" || event == "S") return {{}};
        if (event == "A") return {{"R1"}, {"R2"}};
        if (event == "B") return {{"A", "S"}};
        if (event == "C") return {{"R1", "R2"}};
        return {};
    };
    auto conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "R1") return {"R2"};
        if (event == "R2") return {"R1"};
        if (event == "A") return {"S"};
        if (event == "S") return {"A"};
        if (event == "C") return {"B"};
        if (event == "B") return {"C"};
        return {};
    };

    auto tracker_factory = getStableKahnDFSPosetTrackerFactory(enablers, conflicts);
    auto engine = getFiniteDFSPosetGenFactory(tracker_factory)(events);
    auto generator = engine();
    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.move_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"R1"}, {}}, {{"R2"}, {}}, {{"S"}, {}},
        {{"R1", "S"}, {}}, {{"R1", "S"}, {}},
        {{"R2", "S"}, {}}, {{"R2", "S"}, {}},
        {{"A", "R1"}, {{"R1", "A"}}}, {{"A", "R2"}, {{"R2", "A"}}},
    };
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected))
        << "The generated posets do not match the expected posets:\nExpected: "
        << posetsToString(expected) << "\nActual: " << posetsToString(posets);
}
