#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "InfiniteES/BFS/posets/BFSPosetGenerator.h"
#include "InfiniteES/BFS/posets/BundleBFSPosetTracker.h"
#include "BundlePosetUniquenessFixture.h"
#include "Util.h"

TEST(PosetGeneratorUniquenessTest, DeduplicatesBfsBundlePosets)
{
    using namespace poset_uniqueness_test;
    auto tracker_factory = getBundleBFSPosetTrackerFactory<Event>(
        get_bundles, get_successors, get_conflicts);
    auto engine = getInfiniteBFSPosetGenFactory(roots, tracker_factory());
    const auto all_posets = collect(engine());

    auto unique_generator = uniqueGenerator(engine());
    const auto unique_posets = collect(std::move(unique_generator));

    EXPECT_EQ(all_posets.size(), 12);
    ASSERT_LT(unique_posets.size(), all_posets.size());
    EXPECT_THAT(unique_posets, testing::UnorderedElementsAreArray(expected_unique));
}
