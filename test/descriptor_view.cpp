#include <array>
#include <list>
#include <span>
#include <vector>
#include "hid/rdf/descriptor.hpp"
#include "hid/rdf/descriptor_view.hpp"
#include "test_framework.hpp"

using namespace hid::rdf;

SUITE(descriptor_view_)
{
    TEST_CASE("descriptor view - has valid bounds")
    {
        constexpr auto a0_0 = std::to_array<std::uint8_t>({0x00});
        static_assert(ce_descriptor_view(a0_0).begin()->data_size() == 0);
        static_assert(ce_descriptor_view(a0_0).has_valid_bounds());
        CHECK(descriptor_view(a0_0).begin()->data_size() == 0);
        CHECK(descriptor_view(a0_0).has_valid_bounds());

        constexpr auto a1_1 = std::to_array<std::uint8_t>({0x01, 42});
        static_assert(ce_descriptor_view(a1_1).begin()->data_size() == 1);
        static_assert(ce_descriptor_view(a1_1).has_valid_bounds());
        CHECK(descriptor_view(a1_1).begin()->data_size() == 1);
        CHECK(descriptor_view(a1_1).has_valid_bounds());

        constexpr auto a2_2 = std::to_array<std::uint8_t>({0x02, 0xa, 0xb});
        static_assert(ce_descriptor_view(a2_2).begin()->data_size() == 2);
        static_assert(ce_descriptor_view(a2_2).has_valid_bounds());
        CHECK(descriptor_view(a2_2).begin()->data_size() == 2);
        CHECK(descriptor_view(a2_2).has_valid_bounds());

        constexpr auto a3_4 = std::to_array<std::uint8_t>({0x03, 0xc, 0xd, 0xe, 0xf});
        static_assert(ce_descriptor_view(a3_4).begin()->data_size() == 4);
        static_assert(ce_descriptor_view(a3_4).has_valid_bounds());
        CHECK(descriptor_view(a3_4).begin()->data_size() == 4);
        CHECK(descriptor_view(a3_4).has_valid_bounds());

        constexpr auto a0 = std::to_array<std::uint8_t>({0x00, 0xff});
        CHECK(!descriptor_view(a0).has_valid_bounds());
        constexpr auto a1 = std::to_array<std::uint8_t>({0x01});
        CHECK(!descriptor_view(a1).has_valid_bounds());
        constexpr auto a2 = std::to_array<std::uint8_t>({0x02});
        CHECK(!descriptor_view(a2).has_valid_bounds());
        constexpr auto a3 = std::to_array<std::uint8_t>({0x03, 0x01, 0x23, 0x45});
        CHECK(!descriptor_view(a3).has_valid_bounds());

        // long items: the size byte must be checked before it's read
        constexpr auto long_ok = std::to_array<std::uint8_t>({0x05, 0x01, 0xfe, 0x01, 0x10, 0x00});
        static_assert(ce_descriptor_view(long_ok).has_valid_bounds());
        CHECK(descriptor_view(long_ok).has_valid_bounds());
        constexpr auto long_prefix = std::to_array<std::uint8_t>({0x05, 0x01, 0xfe});
        static_assert(!ce_descriptor_view(long_prefix).has_valid_bounds());
        CHECK(!descriptor_view(long_prefix).has_valid_bounds());
        constexpr auto long_header = std::to_array<std::uint8_t>({0xfe, 0x00});
        static_assert(!ce_descriptor_view(long_header).has_valid_bounds());
        constexpr auto long_data = std::to_array<std::uint8_t>({0xfe, 0x02, 0x10, 0x00});
        static_assert(!ce_descriptor_view(long_data).has_valid_bounds());
        CHECK(!descriptor_view(long_data).has_valid_bounds());
    };
    TEST_CASE("descriptor view - construction")
    {
        // contiguous byte ranges
        static_assert(std::is_constructible_v<descriptor_view, std::array<std::uint8_t, 2>>);
        static_assert(std::is_constructible_v<descriptor_view, hid::rdf::array<2>>);
        static_assert(std::is_constructible_v<descriptor_view, std::span<const std::uint8_t>>);
        static_assert(std::is_constructible_v<descriptor_view, std::vector<std::uint8_t>>);
        static_assert(std::is_constructible_v<ce_descriptor_view, std::array<std::uint8_t, 2>>);
        // anything else
        static_assert(!std::is_constructible_v<descriptor_view, std::array<int, 2>>);
        static_assert(!std::is_constructible_v<descriptor_view, std::list<std::uint8_t>>);
        static_assert(!std::is_constructible_v<descriptor_view, int>);
        static_assert(!std::is_constructible_v<descriptor_view, std::list<std::uint8_t>::iterator,
                                               std::list<std::uint8_t>::iterator>);

        constexpr auto arr = std::to_array<std::uint8_t>({0x05, 0x01, 0x09, 0x02});
        static_assert(ce_descriptor_view(arr).size() == 4);
        static_assert(ce_descriptor_view(arr.begin(), arr.end()).size() == 4);
        static_assert(ce_descriptor_view(arr.begin(), arr.begin()).size() == 0);
        CHECK(descriptor_view(std::span(arr)).size() == 4);
        CHECK(descriptor_view(arr.begin() + 2, arr.end()).data() == arr.data() + 2);

        // an empty range isn't dereferenced
        std::vector<std::uint8_t> empty;
        descriptor_view empty_view(empty.begin(), empty.end());
        CHECK(empty_view.size() == 0);
        const bool begin_is_end = (empty_view.begin() == empty_view.end());
        CHECK(begin_is_end);
        CHECK(empty_view.has_valid_bounds());
        CHECK(descriptor_view(empty).size() == 0);
    };

    TEST_CASE("descriptor view - forward iteration")
    {
        static_assert(std::forward_iterator<reinterpret_iterator>);
        static_assert(std::forward_iterator<copy_iterator>);
        static_assert(std::ranges::forward_range<descriptor_view>);
        static_assert(std::ranges::forward_range<ce_descriptor_view>);

        constexpr auto arr =
            std::to_array<std::uint8_t>({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0});
        // multi-pass: a copy of the iterator gives the same items again
        constexpr auto count_twice = [](const auto& view)
        {
            auto first = view.begin();
            const auto second = first;
            std::size_t n = 0;
            for (; first != view.end(); ++first)
            {
                n++;
            }
            for (auto it = second; it != view.end(); ++it)
            {
                n++;
            }
            return n;
        };
        static_assert(count_twice(ce_descriptor_view(arr)) == 8);
        CHECK(count_twice(descriptor_view(arr)) == 8U);

        // dereferencing a const iterator
        const auto it = descriptor_view(arr).begin();
        CHECK((*it).data_size() == 1);
        CHECK(it->data_size() == 1);
        constexpr auto ce_size = []()
        {
            const auto data = std::to_array<std::uint8_t>({0x06, 0x01, 0xff});
            const auto ce_it = ce_descriptor_view(data).begin();
            return ce_it->data_size();
        }();
        static_assert(ce_size == 2);
    };
};
