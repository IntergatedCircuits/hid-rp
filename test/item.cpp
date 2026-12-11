#include "hid/rdf/descriptor_view.hpp"
#include "hid/rdf/global_items.hpp"
#include "test_framework.hpp"
#include <type_traits>

using namespace hid::rdf;

namespace
{
constexpr auto report_size_8 = std::to_array<std::uint8_t>({0x75, 0x08});
constexpr auto report_count_3 = std::to_array<std::uint8_t>({0x95, 0x03});
constexpr auto report_count_4 = std::to_array<std::uint8_t>({0x95, 0x04});
constexpr auto report_count_3_wide = std::to_array<std::uint8_t>({0x96, 0x03, 0x00});
} // namespace

SUITE(item_)
{
    TEST_CASE("item - header is not implicitly convertible to bool")
    {
        static_assert(!std::is_convertible_v<short_item_buffer, bool>);
        static_assert(std::is_constructible_v<bool, short_item_buffer>);

        constexpr short_item_buffer none{};
        constexpr short_item_buffer size_8(report_size_8.data());
        static_assert(!none);
        static_assert(static_cast<bool>(size_8));
    };

    TEST_CASE("item - short_item_buffer comparison")
    {
        // two const items with a header used to compare equal through their bool conversion
        constexpr short_item_buffer size_8(report_size_8.data());
        constexpr short_item_buffer count_3(report_count_3.data());
        constexpr short_item_buffer count_3_copy(report_count_3.data());
        constexpr short_item_buffer count_4(report_count_4.data());
        constexpr short_item_buffer count_3_wide(report_count_3_wide.data());
        constexpr short_item_buffer none{};
        constexpr short_item_buffer none_copy{};

        static_assert(size_8 != count_3);
        static_assert(!(size_8 == count_3));
        static_assert(count_3 == count_3_copy);
        static_assert(count_3 != count_4);
        static_assert(count_3 != count_3_wide);

        // as used by the usage limit check: equal when both are absent,
        // unequal when only one is present
        static_assert(none == none_copy);
        static_assert(none != count_3);
        static_assert(count_3 != none);
    };

    TEST_CASE("item - short_item comparison")
    {
        constexpr short_item_buffer size_8(report_size_8.data());
        constexpr short_item_buffer count_3(report_count_3.data());

        static_assert(report_size(8) == size_8);
        static_assert(size_8 == report_size(8));
        static_assert(report_size(8) != count_3);
        static_assert(count_3 != report_size(8));
        static_assert(report_count(3) == count_3);
        static_assert(report_count(4) != count_3);
        static_assert(report_count<2>(3) != count_3);

        const auto desc = descriptor_view(report_count_3);
        const item& it = *desc.begin();
        CHECK((report_count(3) == it));
        CHECK((it == report_count(3)));
        CHECK((report_count(4) != it));
        CHECK((report_size(8) != it));
        CHECK((report_count<2>(3) != it));
    };

    TEST_CASE("item - item comparison")
    {
        const auto count_3 = descriptor_view(report_count_3);
        const auto count_3_bytes = std::to_array<std::uint8_t>({0x95, 0x03});
        const auto count_3_copy = descriptor_view(count_3_bytes);
        const auto count_4 = descriptor_view(report_count_4);
        const auto count_3_wide = descriptor_view(report_count_3_wide);
        const auto size_8 = descriptor_view(report_size_8);

        const item& a = *count_3.begin();
        const item& b = *count_3_copy.begin();
        CHECK((a == b));
        CHECK((!(a != b)));
        CHECK((a != *count_4.begin()));
        CHECK((a != *count_3_wide.begin()));
        CHECK((a != *size_8.begin()));
    };
};
