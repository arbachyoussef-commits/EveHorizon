#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "FiniteES/DFS/posets/DFSPosetGenerator.h"
#include "FiniteES/DFS/posets/PosetTrackers.h"

using testing::UnorderedElementsAreArray;

TEST(BundleTraceExplorerTest, ProducesExpectedBundlePosets)
{
    const std::vector<std::string> events{"e1", "e2", "e3", "e4"};
    auto bundles = [](const std::string &event) -> std::vector<std::vector<std::string>>
    {
        if (event == "e4") return {{"e1", "e2"}, {"e3", "e2"}};
        return {};
    };
    auto conflicts = [](const std::string &event) -> std::vector<std::string>
    {
        if (event == "e1") return {"e2"};
        if (event == "e2") return {"e1", "e3"};
        if (event == "e3") return {"e2"};
        return {};
    };

    auto tracker_factory = getBundleKahnDFSPosetTrackerFactory(bundles, conflicts);
    auto engine = getFiniteDFSPosetGenFactory(tracker_factory)(events);
    auto generator = engine();
    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.move_value());

    const std::vector<Poset<std::string>> expected{
        {},
        {{"e1"}, {}}, {{"e3"}, {}}, {{"e2"}, {}},
        {{"e1", "e3"}, {}}, {{"e1", "e3"}, {}},
        {{"e2", "e4"}, {{"e2", "e4"}}},
        {{"e1", "e3", "e4"}, {{"e1", "e4"}, {"e3", "e4"}}},
        {{"e1", "e3", "e4"}, {{"e1", "e4"}, {"e3", "e4"}}},
    };
    ASSERT_THAT(posets, UnorderedElementsAreArray(expected))
        << "The generated posets do not match the expected posets:\nExpected: "
        << posetsToString(expected) << "\nActual: " << posetsToString(posets);
}
