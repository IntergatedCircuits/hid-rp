#include "hid/rdf/descriptor.hpp"
#include "hid/page/button.hpp"
#include "hid/page/generic_desktop.hpp"
#include "hid/page/keyboard_keypad.hpp"
#include "hid/page/leds.hpp"
#include "test_framework.hpp"

using namespace hid::page;
using namespace hid::rdf;

namespace
{
// a descriptor with many items, nested collections and delimited usage sets
// clang-format off
constexpr auto many_items_desc = descriptor(
    usage_page<generic_desktop>(),
    usage(generic_desktop::KEYBOARD),
    collection::application(
        report_id(1),
        usage_page<keyboard_keypad>(),
        usage_limits(keyboard_keypad::KEYBOARD_LEFT_CONTROL, keyboard_keypad::KEYBOARD_RIGHT_GUI),
        logical_limits<1, 1>(0, 1),
        report_size(1),
        report_count(8),
        input::absolute_variable(),
        input::padding(8),
        usage_page<leds>(),
        usage_limits(leds::NUM_LOCK, leds::KANA),
        report_count(5),
        output::absolute_variable(),
        output::padding(3),
        usage_page<keyboard_keypad>(),
        usage_limits(nullusage, keyboard_keypad::KEYPAD_HEXADECIMAL),
        logical_limits<1, 1>(0, 0xdd),
        report_size(8),
        report_count(6),
        input::array(),
        collection::logical(
            report_id(2),
            usage_page<button>(),
            usage_limits(button(1), button(16)),
            logical_limits<1, 1>(0, 1),
            report_size(1),
            report_count(16),
            input::absolute_variable()
        ),
        collection::physical(
            report_id(3),
            usage_page<generic_desktop>(),
            delimited(
                usage(generic_desktop::X),
                usage(generic_desktop::RX)
            ),
            delimited(
                usage(generic_desktop::Y),
                usage(generic_desktop::RY)
            ),
            logical_limits<2, 2>(-32767, 32767),
            report_size(16),
            report_count(2),
            input::relative_variable()
        )
    )
);
// clang-format on
} // namespace

SUITE(descriptor_)
{
    TEST_CASE("descriptor - join")
    {
        static_assert(join() == array<0>{});
        static_assert(join(report_size(8)) == std::to_array<std::uint8_t>({0x75, 0x08}));
        static_assert(join(report_size(8), report_count(3), report_id(1)) ==
                      std::to_array<std::uint8_t>({0x75, 0x08, 0x95, 0x03, 0x85, 0x01}));
        // the comma operator still works
        static_assert((report_size(8), report_count(3), report_id(1)) ==
                      join(report_size(8), report_count(3), report_id(1)));
    };

    TEST_CASE("descriptor - many items")
    {
        // the descriptor bytes as built by pairwise concatenation with the comma operator
        // clang-format off
        constexpr auto expected = std::to_array<std::uint8_t>({
            0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xe0, 0x29,
            0xe7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x95, 0x01,
            0x75, 0x08, 0x81, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x95, 0x05, 0x91,
            0x02, 0x95, 0x01, 0x75, 0x03, 0x91, 0x01, 0x05, 0x07, 0x19, 0x00, 0x29, 0xdd,
            0x15, 0x00, 0x25, 0xdd, 0x75, 0x08, 0x95, 0x06, 0x81, 0x00, 0xa1, 0x02, 0x85,
            0x02, 0x05, 0x09, 0x1a, 0x01, 0x00, 0x2a, 0x10, 0x00, 0x15, 0x00, 0x25, 0x01,
            0x75, 0x01, 0x95, 0x10, 0x81, 0x02, 0xc0, 0xa1, 0x00, 0x85, 0x03, 0x05, 0x01,
            0xa9, 0x01, 0x09, 0x30, 0x09, 0x33, 0xa9, 0x00, 0xa9, 0x01, 0x09, 0x31, 0x09,
            0x34, 0xa9, 0x00, 0x16, 0x01, 0x80, 0x26, 0xff, 0x7f, 0x75, 0x10, 0x95, 0x02,
            0x81, 0x06, 0xc0, 0xc0,
        });
        // clang-format on
        static_assert(many_items_desc == expected);
        CHECK(many_items_desc == expected);
    };
};
