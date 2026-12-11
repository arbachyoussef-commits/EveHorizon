#pragma once

#include <string>
#include <vector>

#include "Util.h"

namespace poset_uniqueness_test
{
using Event = std::string;
using EventSet = std::vector<Event>;

inline const EventSet roots{"e1", "e2", "e3"};

inline auto get_bundles(const Event &event) -> std::vector<std::vector<Event>>
{
    if (event == "e4") return {{"e1", "e2"}, {"e3", "e2"}};
    if (event == "e5") return {{"e4"}};
    return {};
}

inline auto get_successors(const Event &event) -> EventSet
{
    if (event == "e1" || event == "e2" || event == "e3") return {"e4"};
    if (event == "e4") return {"e5"};
    return {};
}

inline auto get_conflicts(const Event &event) -> EventSet
{
    if (event == "e1") return {"e2"};
    if (event == "e2") return {"e1", "e3"};
    if (event == "e3") return {"e2"};
    return {};
}

inline const std::vector<Poset<Event>> expected_unique{
    {},
    {{"e1"}, {}},
    {{"e3"}, {}},
    {{"e2"}, {}},
    {{"e1", "e3"}, {}},
    {{"e2", "e4"}, {{"e2", "e4"}}},
    {{"e1", "e3", "e4"}, {{"e1", "e4"}, {"e3", "e4"}}},
    {{"e1", "e3", "e4", "e5"}, {{"e1", "e4"}, {"e3", "e4"}, {"e4", "e5"}}},
    {{"e2", "e4", "e5"}, {{"e2", "e4"}, {"e4", "e5"}}},
};

template <typename PosetGenerator>
auto collect(PosetGenerator generator)
{
    std::vector<Poset<Event>> posets;
    while (generator.next())
        posets.push_back(generator.get_value());
    return posets;
}
}
