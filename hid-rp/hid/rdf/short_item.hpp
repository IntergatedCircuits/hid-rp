// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include "hid/rdf/constants.hpp"
#include "hid/rdf/exception.hpp"
#include "hid/rdf/item.hpp"
#include <type_traits>

namespace hid::rdf
{
/// @brief  Checks whether a value can be stored in an item's data field without truncation.
///         Negative values must fit the signed range of the data size,
///         non-negative values the unsigned range.
/// @tparam DATA_SIZE: the item's data size in bytes
/// @param  val: the value to store (integral, enumeration, or a type convertible to uint32_t)
/// @return true if the value fits, false if it would be truncated
template <std::size_t DATA_SIZE, typename T>
constexpr bool item_value_fits(T val)
{
    static_assert(DATA_SIZE <= 4, "short items carry at most 4 bytes of data");
    if constexpr (std::is_enum_v<T>)
    {
        return item_value_fits<DATA_SIZE>(static_cast<std::underlying_type_t<T>>(val));
    }
    else if constexpr (std::is_integral_v<T>)
    {
        if constexpr (DATA_SIZE == 0)
        {
            return val == 0;
        }
        else
        {
            constexpr std::size_t BITS = 8 * DATA_SIZE;
            if constexpr (std::is_signed_v<T>)
            {
                if (val < 0)
                {
                    constexpr auto MIN = -static_cast<std::int64_t>(std::uint64_t{1} << (BITS - 1));
                    return static_cast<std::int64_t>(val) >= MIN;
                }
            }
            constexpr auto MAX = (std::uint64_t{1} << BITS) - 1;
            return static_cast<std::uint64_t>(val) <= MAX;
        }
    }
    else
    {
        return item_value_fits<DATA_SIZE>(static_cast<std::uint32_t>(val));
    }
}

template <std::size_t SIZE>
class array;

/// @brief  Concatenates byte arrays into a single one, copying each byte once.
/// @tparam SIZES: deduced template parameters
/// @param  parts: the byte arrays (or items) to concatenate, in order
/// @return The concatenated byte array
template <std::size_t... SIZES>
[[nodiscard]] constexpr array<(SIZES + ... + 0)> join(const array<SIZES>&... parts);

/// @brief A byte array that concatenates with another using the comma operator.
template <std::size_t SIZE>
class [[nodiscard]] array : public std::array<byte_type, SIZE>
{
    template <std::size_t Repeats, std::size_t M, std::size_t... I>
    static constexpr hid::rdf::array<M * Repeats>
    repeat_array_impl(const hid::rdf::array<M>& src,
                      [[maybe_unused]] std::index_sequence<I...> parts)
    {
        return {src[I % M]...};
    }

  public:
    /// @note  Folding many arrays with this operator copies the accumulated array each time,
    ///        use @ref join for concatenating more than two.
    template <std::size_t SIZE_2>
    constexpr array<SIZE + SIZE_2> operator,(const array<SIZE_2>& a2) const
    {
        return join(*this, a2);
    }

    template <std::size_t Repeats>
    constexpr hid::rdf::array<SIZE * Repeats> repeat() const
    {
        return repeat_array_impl<Repeats, SIZE>(*this, std::make_index_sequence<SIZE * Repeats>{});
    }
};

template <std::size_t... SIZES>
constexpr array<(SIZES + ... + 0)> join(const array<SIZES>&... parts)
{
    array<(SIZES + ... + 0)> result{};
    std::size_t offset = 0;
    [[maybe_unused]] const auto append = [&result, &offset](const auto& part)
    {
        for (const byte_type byte : part)
        {
            result[offset] = byte;
            ++offset;
        }
    };
    (append(parts), ...);
    return result;
}

/// @brief This class stores exactly one HID report descriptor item.
template <byte_type DATA_SIZE>
class short_item : public array<1 + DATA_SIZE>
{
    static_assert((DATA_SIZE <= 4) and (DATA_SIZE != 3));

    using base_t = array<1 + DATA_SIZE>;
    using base_t::data;

  public:
    template <typename TTag>
    constexpr short_item(TTag tag)
        : base_t({
              static_cast<byte_type>((static_cast<unsigned>(tag) << 4U) |
                                     (static_cast<unsigned>(match_type<TTag>()) << 2U) |
                                     ((DATA_SIZE == 4) ? 3U : (DATA_SIZE & 3U))),
          })
    {
        static_assert(match_type<TTag>() != item_type::RESERVED);
    }

    template <typename TTag, typename TData>
    constexpr short_item(TTag tag, TData val)
        : short_item(tag)
    {
        HID_RP_ASSERT(item_value_fits<DATA_SIZE>(val), ex_item_value_overflow);
        // NOLINTNEXTLINE(bugprone-signed-char-misuse)
        auto value = static_cast<std::uint32_t>(val);
        for (byte_type i = 0; i < DATA_SIZE; ++i)
        {
            (*this)[1 + i] = static_cast<byte_type>(value);
            value >>= 8;
        }
    }

    // operator!= and the reversed operand order are synthesized from these
    [[nodiscard]] bool operator==(const item& rhs) const
    {
        // the header encodes the data size, only read the data if it matches
        return ((*this)[0] == rhs.header()) and
               std::equal(std::next(this->begin()), this->end(), rhs.data());
    }

    [[nodiscard]] constexpr bool operator==(const short_item_buffer& rhs) const
    {
        return ((*this)[0] == rhs.header()) and
               std::equal(std::next(this->begin()), this->end(), rhs.data());
    }

    [[nodiscard]] constexpr std::uint32_t value_unsigned() const
    {
        auto header = std::bit_cast<item_header>(*data());
        return item_header::get_unsigned_value(&header, data() + 1);
    }

    [[nodiscard]] constexpr std::int32_t value_signed() const
    {
        auto header = std::bit_cast<item_header>(*data());
        return item_header::get_signed_value(&header, data() + 1);
    }
};

} // namespace hid::rdf
