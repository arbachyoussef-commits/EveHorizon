#pragma once

#include <ranges>

template <typename R>
struct RequiresRange
{
    static constexpr bool value = std::ranges::range<R>;
};

template <typename R>
struct RequiresForwardRange
{
    static constexpr bool value = std::ranges::forward_range<R>;
};

template <typename R>
struct RequiresBidirectional
{
    static constexpr bool value = std::ranges::bidirectional_range<R>;
};

template <typename R>
struct RequiresRandomAccess
{
    static constexpr bool value = std::ranges::random_access_range<R>;
};

template <typename Getter, typename Node,
          template <typename> class OuterTrait = RequiresRange,
          template <typename> class InnerTrait = RequiresRange>
concept NestedEventRangeGetter = requires(const Getter g, const Node &n) {
    requires OuterTrait<std::invoke_result_t<Getter, const Node &>>::value;
    requires InnerTrait<std::ranges::range_value_t<std::invoke_result_t<Getter, const Node &>>>::value;
    requires std::same_as<
        std::ranges::range_value_t<std::ranges::range_value_t<std::invoke_result_t<Getter, const Node &>>>, Node>;
};

template <typename Getter, typename Node, template <typename> class ConstraintTrait = RequiresRange>
concept EventRangeGetter = requires(const Getter g, const Node &n) {
    requires ConstraintTrait<std::invoke_result_t<Getter, const Node &>>::value;
    requires std::same_as<std::ranges::range_value_t<std::invoke_result_t<Getter, const Node &>>, Node>;
};
