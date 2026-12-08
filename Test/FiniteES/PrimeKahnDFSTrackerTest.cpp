#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <string>
#include <vector>
#include "FiniteES/PrimeKahnDFSTracker.h"
#include "FiniteES/DFSTraceGenerator.h"

using testing::UnorderedElementsAreArray;

TEST(PrimeKahnTrackerTest, EnablementPushPopTransitions)
{
    std::vector<std::string> events = {"A", "B"};
    auto pred = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "B")
            return {"A"};
        return {};
    };
    auto conflicts = [](const std::string &) -> std::vector<std::string>
    {
        return {};
    };

    PrimeKahnDFSTracker tracker(events, pred, conflicts);

    EXPECT_TRUE(tracker.is_enabled("A"));
    EXPECT_FALSE(tracker.is_enabled("B"));

    tracker.push("A");
    EXPECT_FALSE(tracker.is_enabled("A"));
    EXPECT_TRUE(tracker.is_enabled("B"));

    tracker.pop("A");
    EXPECT_TRUE(tracker.is_enabled("A"));
    EXPECT_FALSE(tracker.is_enabled("B"));
}

TEST(PrimeKahnTrackerTest, EnablementPushPopTransitionsWorksWithSubsets)
{
    std::vector<std::string> events = {"A", "B", "C", "D"};
    auto pred = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "B")
            return {"A"};
        return {};
    };
    auto conflicts = [](const std::string &e) -> std::vector<std::string>
    {
        if (e == "C")
            return {"D"};
        if (e == "D")
            return {"C"};
        return {};
    };

    PrimeKahnDFSTracker tracker(events, pred, conflicts),
        trackerBC(std::vector<std::string>{"B", "C"}, pred, conflicts);

    EXPECT_EQ(tracker.is_enabled("B"), trackerBC.is_enabled("B"));
    EXPECT_EQ(tracker.is_enabled("C"), trackerBC.is_enabled("C"));

    tracker.push("A");
    trackerBC.push("A");
    EXPECT_EQ(tracker.is_enabled("B"), trackerBC.is_enabled("B"));
    EXPECT_EQ(tracker.is_enabled("C"), trackerBC.is_enabled("C"));

    tracker.push("D");
    trackerBC.push("D");
    EXPECT_EQ(tracker.is_enabled("B"), trackerBC.is_enabled("B"));
    EXPECT_EQ(tracker.is_enabled("C"), trackerBC.is_enabled("C"));

    tracker.pop("D");
    trackerBC.pop("D");
    EXPECT_EQ(tracker.is_enabled("B"), trackerBC.is_enabled("B"));
    EXPECT_EQ(tracker.is_enabled("C"), trackerBC.is_enabled("C"));
}

TEST(PrimeKahnTraceExplorerTest, ComplexCausalityAndConflictProducesExpectedTraces)
{
    std::vector<std::string> events = {"e1", "e2", "e3", "e4"};

    auto pred = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e3")
            return {"e1", "e2"};
        return {};
    };

    auto conflicts = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e4")
            return {"e3"};
        if (n == "e3")
            return {"e4"};
        return {};
    };

    auto trackerFactory = getPrimeKahnDFSTrackerFactory(pred, conflicts);
    auto engine = getDFSTraceGenFactory(trackerFactory)(events);
    auto generator = engine();

    std::vector<std::vector<std::string>> maximalTraces, traces;
    while (generator.next())
    {
        auto result = generator.move_value();
        traces.push_back(result.path);
        if (result.is_maximal)
        {
            maximalTraces.push_back(std::move(result.path));
        }
    }

    auto expected = std::vector<std::vector<std::string>>{
        {}, {"e1"}, {"e2"}, {"e4"}, {"e2", "e4"}, {"e4", "e2"}, {"e1", "e4"}, {"e4", "e1"}, {"e1", "e2"}, {"e2", "e1"}, {"e1", "e2", "e3"}, {"e2", "e1", "e3"}, {"e1", "e2", "e4"}, {"e1", "e4", "e2"}, {"e2", "e1", "e4"}, {"e2", "e4", "e1"}, {"e4", "e1", "e2"}, {"e4", "e2", "e1"}};
    auto expectedMaximal = std::vector<std::vector<std::string>>{
        {"e1", "e2", "e3"},
        {"e2", "e1", "e3"},
        {"e1", "e2", "e4"},
        {"e1", "e4", "e2"},
        {"e2", "e1", "e4"},
        {"e2", "e4", "e1"},
        {"e4", "e1", "e2"},
        {"e4", "e2", "e1"}};

    ASSERT_THAT(traces, UnorderedElementsAreArray(expected));
    ASSERT_THAT(maximalTraces, UnorderedElementsAreArray(expectedMaximal));
}

TEST(PrimeKahnTraceExplorerTest, ComplexCausalityAndConflictProducesExpectedPosets)
{
    std::vector<std::string> events = {"e1", "e2", "e3", "e4"};

    auto pred = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e3")
            return {"e1", "e2"};
        return {};
    };

    auto conflicts = [](const std::string &n) -> std::vector<std::string>
    {
        if (n == "e4")
            return {"e3"};
        if (n == "e3")
            return {"e4"};
        return {};
    };

    auto trackerFactory = getPrimeKahnDFSTrackerFactory<true>(pred, conflicts);
    auto engine = getDFSTraceGenFactory<true>(trackerFactory)(events);
    auto generator = engine();

    std::vector<Poset<std::string>> posets;
    while (generator.next())
    {
        auto result = generator.move_value();
        posets.push_back(result);
    }

    auto expected = std::vector<Poset<std::string>>{
        Poset<std::string>{},
        Poset<std::string>{{"e1"},{}},
        Poset<std::string>{{"e2"},{}},
        Poset<std::string>{{"e4"},{}},
        Poset<std::string>{{"e2", "e4"},{}},
        Poset<std::string>{{"e2", "e4"},{}},   //trace "e4", "e2"
        Poset<std::string>{{"e1", "e4"},{}},
        Poset<std::string>{{"e1", "e4"},{}},   //trace "e4", "e1"
        Poset<std::string>{{"e1", "e2"},{}},
        Poset<std::string>{{"e1", "e2"},{}},   //trace "e2", "e1"
        Poset<std::string>{{"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}},
        Poset<std::string>{{"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}}}, //trace "e2", "e1", "e3"
        Poset<std::string>{{"e1", "e2", "e4"},{}},
        Poset<std::string>{{"e1", "e2", "e4"},{}}, //trace "e1", "e4", "e2"
        Poset<std::string>{{"e1", "e2", "e4"},{}}, //trace "e2", "e1", "e4"
        Poset<std::string>{{"e1", "e2", "e4"},{}}, //trace "e2", "e4", "e1"
        Poset<std::string>{{"e1", "e2", "e4"},{}}, //trace "e4", "e1", "e2"
        Poset<std::string>{{"e1", "e2", "e4"},{}}};    //trace "e4", "e2", "e1"

    ASSERT_THAT(posets, UnorderedElementsAreArray(expected)) << "The generated posets do not match the expected posets:\nExpected: " << posetsToString(expected) << "\nActual: " << posetsToString(posets);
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
    auto conflicts = [](const std::string &) -> std::vector<std::string>
    { return {}; };

    auto tracker_factory = getPrimeKahnDFSTrackerFactory<true>(predecessors, conflicts);
    auto engine = getDFSTraceGenFactory<true>(tracker_factory)(events);
    auto generator = engine();

    std::vector<Poset<std::string>> posets;
    while (generator.next()) posets.push_back(generator.move_value());

    const Poset<std::string> transitive_chain{
        {"a", "b", "c"}, {{"a", "b"}, {"a", "c"}, {"b", "c"}}};
    EXPECT_THAT(posets, testing::Contains(transitive_chain));
}
