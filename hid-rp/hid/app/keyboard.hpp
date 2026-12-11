// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include "hid/page/consumer.hpp"
#include "hid/page/generic_desktop.hpp"
#include "hid/page/keyboard_keypad.hpp"
#include "hid/page/leds.hpp"
#include "hid/rdf/descriptor.hpp"
#include "hid/report.hpp"
#include "hid/report_array.hpp"
#include "hid/report_bitset.hpp"
#include "sized_unsigned.hpp"

namespace hid::app::keyboard
{
template <std::uint8_t REPORT_ID = 0, std::size_t ROLLOVER_LIMIT = 6>
struct keys_input_report : hid::report::base<hid::report::type::INPUT, REPORT_ID>
{
    using modifiers_t = hid::report_bitset_range<page::keyboard_keypad::KEYBOARD_LEFT_CONTROL,
                                                 page::keyboard_keypad::KEYBOARD_RIGHT_GUI>;
    using scancodes_t = hid::report_array<page::keyboard_keypad, ROLLOVER_LIMIT>;

    modifiers_t modifiers;
    std::uint8_t reserved{};
    scancodes_t scancodes;

    constexpr keys_input_report() = default;

    [[nodiscard]] static constexpr auto descriptor()
    {
        using namespace hid::page;
        using namespace hid::rdf;

        // clang-format off
        return rdf::descriptor(
            conditional_report_id<REPORT_ID>(),
            usage_page<keyboard_keypad>(),
            modifiers_t::template descriptor<report::type::INPUT>(),
            input::padding(8),
            scancodes_t::template descriptor<report::type::INPUT>(keyboard_keypad::KEYPAD_HEXADECIMAL)
        );
        // clang-format on
    }

    /// @brief  Updates the report with a key's new state.
    /// @param  key: the key that was pressed or released
    /// @param  pressed: the key's new state
    /// @return true if the report holds the key's new state, false if the report entered or left
    ///         the rollover error state, or the released key wasn't in the report
    /// @note   The report itself can't remember more keys than ROLLOVER_LIMIT: after a rollover
    ///         error, releasing any key clears the error, and keys that are still held are only
    ///         reported again when they're pressed again.
    constexpr bool set_key_state(page::keyboard_keypad key, bool pressed)
    {
        using namespace hid::page;

        if (modifiers.set(key, pressed))
        {
            return true;
        }
        if (scancodes.set(key, pressed))
        {
            return true;
        }
        if (pressed)
        {
            // scancodes buffer full, need to raise rollover error
            scancodes.fill(keyboard_keypad::ERROR_ROLLOVER);
        }
        else if (in_rollover())
        {
            // clear rollover error when a key is released
            scancodes.reset();
        }
        // else: a key that isn't in the report was released, nothing to do
        return false;
    }

    /// @return true if the report is in the rollover error state
    [[nodiscard]] constexpr bool in_rollover() const
    {
        return scancodes.test(page::keyboard_keypad::ERROR_ROLLOVER);
    }

    [[nodiscard]] static constexpr boot::mode boot_mode()
    {
        if constexpr ((REPORT_ID == 0) and (ROLLOVER_LIMIT == 6))
        {
            return boot::mode::KEYBOARD;
        }
        else
        {
            return boot::mode::NONE;
        }
    }
};

// Boot protocol has predefined report layout
struct boot_input_report final : keys_input_report<0, 6>
{
    using keys_input_report::keys_input_report;
};

template <uint8_t REPORT_ID = 0>
struct output_report : hid::report::base<hid::report::type::OUTPUT, REPORT_ID>
{
    using leds_t = hid::report_bitset_range<page::leds::NUM_LOCK, page::leds::KANA>;
    leds_t leds;

    [[nodiscard]] static constexpr boot::mode boot_mode()
        requires(REPORT_ID == 0)
    {
        return boot::mode::KEYBOARD;
    }

    [[nodiscard]] static constexpr auto descriptor()
    {
        using namespace hid::page;
        using namespace hid::rdf;

        // clang-format off
        return rdf::descriptor(
            conditional_report_id<REPORT_ID>(),
            usage_page<page::leds>(),
            leds_t::template descriptor<report::type::OUTPUT>()
        );
        // clang-format on
    }
};

// Boot protocol has predefined report layout
struct boot_output_report final : output_report<0>
{
    using output_report::output_report;
};

template <std::uint8_t REPORT_ID = 0, std::size_t... sz>
[[nodiscard]] constexpr auto app_report_descriptor(rdf::array<sz>... items)
{
    using namespace hid::page;
    using namespace hid::rdf;

    // clang-format off
    return descriptor(
        usage_page<generic_desktop>(),
        usage(generic_desktop::KEYBOARD),
        collection::application(
            conditional_report_id<REPORT_ID>(),
            keys_input_report<>::descriptor(),
            output_report<>::descriptor(),
            items...
        )
    );
    // clang-format on
}

enum struct form_factor : std::uint8_t
{
    UNKNOWN = 0,
    FULL_SIZE = 1,
    COMPACT = 2,
};

enum struct key_type : std::uint8_t
{
    UNKNOWN = 0,
    FULL_TRAVEL = 1,
    LOW_TRAVEL = 2,
    ZERO_TRAVEL = 3,
};

enum struct layout : std::uint8_t
{
    UNKNOWN = 0,
    _101 = 1,
    _103 = 2,
    _102 = 3,
    _104 = 4,
    _106 = 5,
    VENDOR_SPECIFIC = 6,
};

enum struct input_assist_support : std::uint8_t
{
    NONE = 0,
    PREVIOUS_SUGGESTION = 1,
    NEXT_SUGGESTION = 2,
    PREVIOUS_SUGGESTION_GROUP = 4,
    NEXT_SUGGESTION_GROUP = 8,
    ACCEPT_SUGGESTION = 16,
    CANCEL_SUGGESTION = 32,
};

// https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/keyboard-backlight-implementation-guide
namespace backlight
{
template <std::uint8_t REPORT_ID = 0>
struct input_report : hid::report::base<hid::report::type::INPUT, REPORT_ID>
{
    using controls_t = hid::report_bitset<
        page::consumer::KEYBOARD_BRIGHTNESS_INCREMENT,
        page::consumer::KEYBOARD_BRIGHTNESS_DECREMENT, page::consumer::KEYBOARD_BACKLIGHT_TOGGLE,
        page::consumer::KEYBOARD_BACKLIGHT_AUTO, page::consumer::KEYBOARD_BACKLIGHT_SET_MINIMUM,
        page::consumer::KEYBOARD_BACKLIGHT_SET_MAXIMUM, page::consumer::KEYBOARD_BRIGHTNESS_NEXT,
        page::consumer::KEYBOARD_BRIGHTNESS_PREVIOUS>;

    controls_t controls;

    constexpr input_report() = default;

    [[nodiscard]] static constexpr auto descriptor()
    {
        using namespace hid::page;
        using namespace hid::rdf;
        // clang-format off
        return rdf::descriptor(
            conditional_report_id<REPORT_ID>(),
            controls_t::template descriptor<report::type::INPUT>()
        );
        // clang-format on
    }
};

template <std::uint8_t REPORT_ID = 0>
struct output_report : hid::report::base<hid::report::type::OUTPUT, REPORT_ID>
{
    uint8_t brightness_level{};

    [[nodiscard]] static constexpr auto descriptor()
    {
        using namespace hid::page;
        using namespace hid::rdf;
        // clang-format off
        return rdf::descriptor(
            conditional_report_id<REPORT_ID>(),
            // the unit doesn't apply to the following fields
            push_globals(),
            unit::nit(),
            logical_limits<1, 2>(0, std::numeric_limits<std::uint8_t>::max()),
            report_size(8),
            report_count(1),
            usage(consumer::KEYBOARD_BACKLIGHT_SET_LEVEL),
            output::absolute_variable(),
            pop_globals()
        );
        // clang-format on
    }
};

template <std::size_t SIZE, std::uint8_t REPORT_ID = 0>
struct presets_report : hid::report::base<hid::report::type::FEATURE, REPORT_ID>
{
    std::array<uint8_t, SIZE> presets{};

    [[nodiscard]] static constexpr auto descriptor()
    {
        using namespace hid::page;
        using namespace hid::rdf;
        // clang-format off
        return rdf::descriptor(
            conditional_report_id<REPORT_ID>(),
            // the unit doesn't apply to the following fields
            push_globals(),
            unit::nit(),
            logical_limits<1, 2>(0, std::numeric_limits<std::uint8_t>::max()),
            report_size(8),
            report_count<byte_width(SIZE)>(SIZE),
            usage(consumer::KEYBOARD_BACKLIGHT_LEVEL_SUGGESTION),
            feature::absolute_constant(),
            pop_globals()
        );
        // clang-format on
    }
};

template <std::uint8_t REPORT_ID = 0, std::size_t... sz>
[[nodiscard]] constexpr auto report_descriptor(rdf::array<sz>... items)
{
    using namespace hid::page;
    using namespace hid::rdf;

    // clang-format off
    return descriptor(
        usage_page<consumer>(),
        usage(consumer::KEYBOARD_BACKLIGHT),
        collection::application(
            conditional_report_id<REPORT_ID>(),
            input_report<>::descriptor(),
            output_report<>::descriptor(),
            items...
        )
    );
    // clang-format on
}

} // namespace backlight

} // namespace hid::app::keyboard
