#include "gtest/gtest.h"
#include "FiniteES/DFS/posets/PosetChecker.h"
#include "FiniteES/DFS/DFSTraceGenerator.h"
#include "FiniteES/DFS/PrimeKahnDFSTracker.h"
#include "FiniteES/DFS/posets/DFSPosetGenerator.h"
#include "FiniteES/DFS/posets/PosetTrackers.h"

namespace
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

    auto trackerFactory = getPrimeKahnDFSPosetTrackerFactory(pred, conflicts);
    auto engineFactory = getFiniteDFSPosetGenFactory(trackerFactory);
}

TEST(PosetCheckerTest, EmptyPosetIsPoset)
{
    Poset<std::string> empty_poset;
    
    EXPECT_TRUE(isPoset(empty_poset, engineFactory));
}

TEST(PosetCheckerTest, WrongEventSetIsNotPoset)
{
    Poset<std::string> wrong_order_poset({"e1", "e3"}, {{"e1", "e3"}}); //e2 is missing

    auto result = isPoset(wrong_order_poset, engineFactory);

    EXPECT_FALSE(result);
    
    EXPECT_FALSE(result.right_order); //No order returned for the same event set as the event set is not a configuration
}

TEST(PosetCheckerTest, SameEventSetWithWrongOrderIsNotPoset)
{
    Poset<std::string> wrong_order_poset({"e1", "e2", "e3"}, {{"e3", "e1"}, {"e2", "e3"}}); //wrong order, e1 should be before e3

    auto expected_order = std::vector<std::pair<std::string, std::string>>{{"e1", "e3"}, {"e2", "e3"}};

    auto result = isPoset(wrong_order_poset, engineFactory);

    EXPECT_FALSE(result);
    EXPECT_TRUE(result.right_order); //the right order returned 
    EXPECT_EQ(*result.right_order, expected_order);
}

TEST(PosetCheckerTest, SameEventSetWithRightOrderIsPoset)
{
    Poset<std::string> right_order_poset({"e1", "e2", "e3"}, {{"e1", "e3"}, {"e2", "e3"}});

    EXPECT_TRUE(isPoset(right_order_poset, engineFactory));
}
