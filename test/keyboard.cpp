#include "hid/app/keyboard.hpp"
#include "hid/rdf/formatter.hpp"
#include "hid/report_protocol.hpp"
#include "test_framework.hpp"

using namespace hid::app::keyboard;
using namespace hid::page;

SUITE(keyboard_)
{
    TEST_CASE("keyboard report descriptor")
    {
        constexpr auto rp0 = hid::report_protocol::from_descriptor<app_report_descriptor<0>()>();
        static_assert(rp0.input_report_count == 1);
        static_assert(rp0.max_input_size == 8);
        static_assert(sizeof(keys_input_report<0>) == 8);
        static_assert(rp0.feature_report_count == 0);
        static_assert(rp0.max_feature_size == 0);
        static_assert(rp0.output_report_count == 1);
        static_assert(rp0.max_output_size == 1);
        static_assert(sizeof(output_report<0>) == 1);
        static_assert(not rp0.uses_report_ids());

        constexpr auto table0 = hid::make_report_properties_table<app_report_descriptor<0>()>();
        static_assert(table0.size() == 2);
        static_assert(table0[0].selector == keys_input_report<0>::selector());
        static_assert(table0[0].size == sizeof(keys_input_report<0>));
        static_assert(table0[1].selector == output_report<0>::selector());
        static_assert(table0[1].size == sizeof(output_report<0>));

        // test both compile-time and runtime
        static_assert(hid::rdf::get_application_usage_id(rp0.descriptor) ==
                      hid::page::generic_desktop::KEYBOARD);
        CHECK(hid::rdf::get_application_usage_id(
                  hid::rdf::descriptor_view::from_descriptor<app_report_descriptor<0>()>()) ==
              hid::page::generic_desktop::KEYBOARD);

        static constexpr auto desc5 = app_report_descriptor<5>();
        constexpr auto rp5 = hid::report_protocol(desc5);
        static_assert(rp5.input_report_count == 1);
        static_assert(rp5.max_input_size == 9);
        static_assert(sizeof(keys_input_report<5>) == 9);
        static_assert(rp5.feature_report_count == 0);
        static_assert(rp5.max_feature_size == 0);
        static_assert(rp5.output_report_count == 1);
        static_assert(rp5.max_output_size == 2);
        static_assert(rp5.uses_report_ids());

        // the report structures match the descriptors
        static_assert(hid::matches<keys_input_report<5>>(desc5));
        static_assert(hid::matches<output_report<5>>(desc5));
        static_assert(hid::matches<keys_input_report<0>>(app_report_descriptor<0>()));
        static_assert(hid::matches<output_report<0>>(app_report_descriptor<0>()));
        // wrong report ID, wrong size, wrong report type
        static_assert(not hid::matches<keys_input_report<5>>(app_report_descriptor<0>()));
        static_assert(not hid::matches<keys_input_report<0, 10>>(app_report_descriptor<0>()));
        static_assert(not hid::matches<backlight::presets_report<1, 5>>(desc5));

        constexpr auto table5 = hid::make_report_properties_table<app_report_descriptor<5>()>();
        static_assert(table5.size() == 2);
        static_assert(table5[0].selector == keys_input_report<5>::selector());
        static_assert(table5[0].size == sizeof(keys_input_report<5>));
        static_assert(table5[1].selector == output_report<5>::selector());
        static_assert(table5[1].size == sizeof(output_report<5>));

        // test both compile-time and runtime
        static_assert(hid::rdf::get_application_usage_id(rp5.descriptor) ==
                      hid::page::generic_desktop::KEYBOARD);
        CHECK(hid::rdf::get_application_usage_id(hid::rdf::descriptor_view(desc5)) ==
              hid::page::generic_desktop::KEYBOARD);
    };

    TEST_CASE("report structures")
    {
        static_assert(keys_input_report<0>::type() == hid::report::type::INPUT);
        static_assert(keys_input_report<0>::ID == 0);
        static_assert(keys_input_report<0>::has_id() == false);
        static_assert(keys_input_report<0>::selector() ==
                      hid::report::selector(hid::report::type::INPUT, 0));
        static_assert(hid::report::BootCompatibleData<boot_input_report>);
        static_assert(not hid::report::BootCompatibleData<keys_input_report<5>>);

        keys_input_report<0> report0;
        report0.set_key_state(keyboard_keypad::KEYBOARD_LEFT_CONTROL, true);
        report0.set_key_state(keyboard_keypad::KEYBOARD_RIGHT_GUI, true);
        report0.set_key_state(keyboard_keypad::KEYPAD_HEXADECIMAL, true);
        CHECK(report0.modifiers.test(keyboard_keypad::KEYBOARD_LEFT_CONTROL));
        CHECK(report0.modifiers.test(keyboard_keypad::KEYBOARD_RIGHT_GUI));
        CHECK(report0.scancodes.test(keyboard_keypad::KEYPAD_HEXADECIMAL));

        // report_bitset_range: HID-required behavior on a contiguous usage range
        using modifiers_bitset = hid::report_bitset_range<keyboard_keypad::KEYBOARD_LEFT_CONTROL,
                                                          keyboard_keypad::KEYBOARD_RIGHT_GUI>;
        static_assert(modifiers_bitset::min() == keyboard_keypad::KEYBOARD_LEFT_CONTROL);
        static_assert(modifiers_bitset::max() == keyboard_keypad::KEYBOARD_RIGHT_GUI);
        static_assert(modifiers_bitset::size() == 8);
        static_assert(sizeof(modifiers_bitset) == 1);

        modifiers_bitset modifiers;
        CHECK(modifiers.in_range(keyboard_keypad::KEYBOARD_LEFT_CONTROL));
        CHECK(modifiers.in_range(keyboard_keypad::KEYBOARD_RIGHT_GUI));
        CHECK(not modifiers.in_range(keyboard_keypad::KEYBOARD_A));

        CHECK(not modifiers.test(keyboard_keypad::KEYBOARD_LEFT_SHIFT));
        CHECK(modifiers.set(keyboard_keypad::KEYBOARD_LEFT_SHIFT, true));
        CHECK(modifiers.test(keyboard_keypad::KEYBOARD_LEFT_SHIFT));
        CHECK(not modifiers.set(keyboard_keypad::KEYBOARD_A, true));

        CHECK(modifiers.flip(keyboard_keypad::KEYBOARD_LEFT_SHIFT));
        CHECK(not modifiers.test(keyboard_keypad::KEYBOARD_LEFT_SHIFT));
        CHECK(modifiers.flip(keyboard_keypad::KEYBOARD_LEFT_SHIFT));
        CHECK(modifiers.test(keyboard_keypad::KEYBOARD_LEFT_SHIFT));

        CHECK(modifiers.reset(keyboard_keypad::KEYBOARD_LEFT_SHIFT));
        CHECK(not modifiers.test(keyboard_keypad::KEYBOARD_LEFT_SHIFT));

        modifiers.set(keyboard_keypad::KEYBOARD_LEFT_CONTROL, true);
        modifiers.set(keyboard_keypad::KEYBOARD_RIGHT_GUI, true);
        modifiers_bitset other;
        CHECK(modifiers != other);
        other.set(keyboard_keypad::KEYBOARD_LEFT_CONTROL, true);
        other.set(keyboard_keypad::KEYBOARD_RIGHT_GUI, true);
        CHECK(modifiers == other);
        modifiers.reset();
        CHECK(not modifiers.test(keyboard_keypad::KEYBOARD_LEFT_CONTROL));

        static_assert(output_report<5>::type() == hid::report::type::OUTPUT);
        static_assert(output_report<5>::ID == 5);
        static_assert(output_report<5>::has_id() == true);
        static_assert(output_report<5>::selector() ==
                      hid::report::selector(hid::report::type::OUTPUT, 5));
        static_assert(hid::report::BootCompatibleData<boot_output_report>);
        static_assert(not hid::report::BootCompatibleData<output_report<5>>);
    };

    TEST_CASE("backlight report descriptor")
    {
        constexpr auto desc0 = backlight::report_descriptor<>();
        constexpr auto rp0 = hid::report_protocol::from_descriptor<desc0>();
        static_assert(rp0.input_report_count == 1);
        static_assert(rp0.max_input_size == 1);
        static_assert(sizeof(backlight::input_report<0>) == 1);
        static_assert(rp0.feature_report_count == 0);
        static_assert(rp0.max_feature_size == 0);
        static_assert(rp0.output_report_count == 1);
        static_assert(rp0.max_output_size == 1);
        static_assert(not rp0.uses_report_ids());

        constexpr auto table0 =
            hid::make_report_properties_table<backlight::report_descriptor<0>()>();
        static_assert(table0.size() == 2);
        static_assert(table0[0].selector == backlight::input_report<0>::selector());
        static_assert(table0[0].size == sizeof(backlight::input_report<0>));
        static_assert(table0[1].selector == backlight::output_report<0>::selector());
        static_assert(table0[1].size == sizeof(backlight::output_report<0>));

        static_assert(hid::rdf::get_application_usage_id(rp0.descriptor) ==
                      consumer::KEYBOARD_BACKLIGHT);
        CHECK(
            hid::rdf::get_application_usage_id(
                hid::rdf::descriptor_view::from_descriptor<backlight::report_descriptor<0>()>()) ==
            consumer::KEYBOARD_BACKLIGHT);

        // the nit unit (and the other globals) don't leak into the items that follow:
        // the descriptors end with Pop
        static_assert(backlight::output_report<0>::descriptor().back() == 0xb4);
        static_assert(backlight::presets_report<2, 5>::descriptor().back() == 0xb4);

        // runtime descriptor with feature (presets)
        static constexpr auto desc5 =
            backlight::report_descriptor<5>(backlight::presets_report<2, 5>::descriptor());
        constexpr auto rp5 = hid::report_protocol(desc5);
        static_assert(rp5.input_report_count == 1);
        static_assert(rp5.max_input_size == 2);
        static_assert(sizeof(backlight::input_report<5>) == 2);
        static_assert(rp5.feature_report_count == 1);
        static_assert(rp5.max_feature_size == 3);
        static_assert(rp5.output_report_count == 1);
        static_assert(rp5.max_output_size == 2);
        static_assert(rp5.uses_report_ids());

        constexpr auto table5 = hid::make_report_properties_table<backlight::report_descriptor<5>(
            backlight::presets_report<2, 5>::descriptor())>();
        static_assert(table5.size() == 3);
        static_assert(table5[0].selector == backlight::input_report<5>::selector());
        static_assert(table5[0].size == sizeof(backlight::input_report<5>));
        static_assert(table5[1].selector == backlight::output_report<5>::selector());
        static_assert(table5[1].size == sizeof(backlight::output_report<5>));
        static_assert(table5[2].selector == backlight::presets_report<2, 5>::selector());
        static_assert(table5[2].size == sizeof(backlight::presets_report<2, 5>));

        static_assert(hid::rdf::get_application_usage_id(rp5.descriptor) ==
                      consumer::KEYBOARD_BACKLIGHT);
        CHECK(hid::rdf::get_application_usage_id(hid::rdf::descriptor_view(desc5)) ==
              consumer::KEYBOARD_BACKLIGHT);
    };

    TEST_CASE("key state")
    {
        keys_input_report<0, 2> report;
        CHECK(report.set_key_state(keyboard_keypad::KEYBOARD_A, true));
        // pressing a held key again doesn't store it twice
        CHECK(report.set_key_state(keyboard_keypad::KEYBOARD_A, true));
        CHECK(report.set_key_state(keyboard_keypad::KEYBOARD_B, true));
        CHECK(report.set_key_state(keyboard_keypad::KEYBOARD_B, false));
        CHECK(report.scancodes.test(keyboard_keypad::KEYBOARD_A));

        // releasing a key that isn't held changes nothing
        CHECK(not report.set_key_state(keyboard_keypad::KEYBOARD_C, false));
        CHECK(report.scancodes.test(keyboard_keypad::KEYBOARD_A));

        // the third key triggers the rollover error, a release clears it
        CHECK(report.set_key_state(keyboard_keypad::KEYBOARD_B, true));
        CHECK(not report.set_key_state(keyboard_keypad::KEYBOARD_C, true));
        CHECK(report.in_rollover());
        CHECK(not report.set_key_state(keyboard_keypad::KEYBOARD_C, false));
        CHECK(not report.in_rollover());
    };
};
