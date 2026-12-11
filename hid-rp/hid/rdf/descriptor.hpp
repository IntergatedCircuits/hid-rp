// SPDX-License-Identifier: MPL-2.0
#pragma once

// this header provides the complete descriptor building syntax
#include <cstddef>
#include "hid/rdf/global_items.hpp" // IWYU pragma: export
#include "hid/rdf/local_items.hpp"  // IWYU pragma: export
#include "hid/rdf/main_items.hpp"   // IWYU pragma: export
#include "hid/rdf/short_item.hpp"   // IWYU pragma: export

namespace hid::rdf
{
/// @brief  This function puts the input HID report descriptor elements into a single descriptor.
/// @tparam sz: deduced template parameter
/// @param  items: either individual items, or item collections
/// @return The HID report descriptor as an std::array
template <std::size_t... sz>
constexpr auto descriptor(array<sz>... items)
    requires(sizeof...(items) > 0)
{
    return join(items...);
}

} // namespace hid::rdf
