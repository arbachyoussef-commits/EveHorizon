#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "InfiniteES/DFS/posets/BundleDFSPosetTracker.h"
#include "InfiniteES/DFS/posets/DFSPosetGenerator.h"
#include "BundlePosetUniquenessFixture.h"
#include "Util.h"

TEST(PosetGeneratorUniquenessTest, DeduplicatesInfiniteDfsBundlePosets)
{
    using namespace poset_uniqueness_test;
    auto tracker_factory = getBundleDFSPosetTrackerFactory<EventSet>(
        get_bundles, get_successors, get_conflicts);
    auto engine_factory = getInfiniteDFSPosetGenFactory<EventSet>(
        tracker_factory, NeverPruneTrace{});
    auto engine = engine_factory(roots);

    const auto all_posets = collect(engine());
    auto unique_generator = uniqueGenerator(engine());
    const auto unique_posets = collect(std::move(unique_generator));

    ASSERT_LT(unique_posets.size(), all_posets.size());
    EXPECT_THAT(unique_posets, testing::UnorderedElementsAreArray(expected_unique));
}
