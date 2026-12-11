#include "hid/app/mouse.hpp"
#include "hid/rdf/formatter.hpp"
#include "hid/report_protocol.hpp"
#include "test_framework.hpp"

using namespace hid::app::mouse;

template <uint8_t MOUSE_REPORT_ID = 0, hid::page::button LAST_BUTTON = hid::page::button(3),
          int16_t AXIS_LIMIT = 127, int16_t WHEEL_LIMIT = 32767,
          int16_t MAX_SCROLL_RESOLUTION = 120>
constexpr auto high_res_mouse_desc()
{
    using namespace hid::page;
    using namespace hid::rdf;

    // clang-format off
    return descriptor(
        usage_page<generic_desktop>(),
        usage(generic_desktop::MOUSE),
        collection::application(
            conditional_report_id<MOUSE_REPORT_ID>(),
            usage(generic_desktop::POINTER),
            collection::physical(
                // buttons
                usage_extended_limits(button(1), LAST_BUTTON),
                logical_limits<1, 1>(0, 1),
                report_count(static_cast<uint8_t>(LAST_BUTTON)),
                report_size(1),
                input::absolute_variable(),
                input::byte_padding<static_cast<uint8_t>(LAST_BUTTON)>(),

                // relative X,Y directions
                usage(generic_desktop::X),
                usage(generic_desktop::Y),
                logical_limits<byte_width(AXIS_LIMIT)>(-AXIS_LIMIT, AXIS_LIMIT),
                report_count(2),
                report_size(byte_width(AXIS_LIMIT) * 8),
                input::relative_variable(),

                hid::app::mouse::high_resolution_scrolling<WHEEL_LIMIT, MAX_SCROLL_RESOLUTION>()
            )
        )
    );
    // clang-format on
};

SUITE(mouse_)
{
    TEST_CASE("mouse report descriptor")
    {
        static constexpr auto desc0 = app_report_descriptor<0>();
        constexpr auto rp0 = hid::report_protocol(desc0);
        static_assert(rp0.input_report_count == 1);
        static_assert(rp0.max_input_size == 3);
        static_assert(sizeof(hid::app::mouse::pointer_report<0>) == 3);
        static_assert(rp0.feature_report_count == 0);
        static_assert(rp0.max_feature_size == 0);
        static_assert(rp0.output_report_count == 0);
        static_assert(rp0.max_output_size == 0);
        static_assert(not rp0.uses_report_ids());

        constexpr auto table0 = hid::make_report_properties_table<app_report_descriptor<0>()>();
        static_assert(table0.size() == 1);
        static_assert(table0[0].selector == pointer_report<0>::selector());
        static_assert(table0[0].size == sizeof(pointer_report<0>));

        // test both compile-time and runtime
        static_assert(hid::rdf::get_application_usage_id(rp0.descriptor) ==
                      hid::page::generic_desktop::MOUSE);
        CHECK(hid::rdf::get_application_usage_id(hid::rdf::descriptor_view(desc0)) ==
              hid::page::generic_desktop::MOUSE);

        static constexpr auto desc5 = app_report_descriptor<5>();
        constexpr auto rp5 = hid::report_protocol(desc5);
        static_assert(rp5.input_report_count == 1);
        static_assert(rp5.max_input_size == 4);
        static_assert(sizeof(hid::app::mouse::pointer_report<5>) == 4);
        static_assert(rp5.feature_report_count == 0);
        static_assert(rp5.max_feature_size == 0);
        static_assert(rp5.output_report_count == 0);
        static_assert(rp5.max_output_size == 0);
        static_assert(rp5.uses_report_ids());

        constexpr auto table5 = hid::make_report_properties_table<app_report_descriptor<5>()>();
        static_assert(table5.size() == 1);
        static_assert(table5[0].selector == pointer_report<5>::selector());
        static_assert(table5[0].size == sizeof(pointer_report<5>));

        // test both compile-time and runtime
        static_assert(hid::rdf::get_application_usage_id(rp5.descriptor) ==
                      hid::page::generic_desktop::MOUSE);
        CHECK(hid::rdf::get_application_usage_id(hid::rdf::descriptor_view(desc5)) ==
              hid::page::generic_desktop::MOUSE);
    };

    TEST_CASE("high-resolution mouse report descriptor")
    {
        static constexpr auto desc0 = high_res_mouse_desc<0>();
        constexpr auto rp0 = hid::report_protocol(desc0);
        static_assert(rp0.input_report_count == 1);
        static_assert(rp0.max_input_size == 7);
        static_assert(sizeof(hid::app::mouse::pointer_report<0>) == 3);
        static_assert(rp0.feature_report_count == 1);
        static_assert(rp0.max_feature_size == 1);
        static_assert(rp0.output_report_count == 0);
        static_assert(rp0.max_output_size == 0);
        static_assert(not rp0.uses_report_ids());

        constexpr auto table0 = hid::make_report_properties_table<high_res_mouse_desc<0>()>();
        static_assert(table0.size() == 2);
        static_assert(table0[0].selector == pointer_report<0>::selector());
        static_assert(table0[0].size == rp0.max_input_size);
        static_assert(table0[1].selector == resolution_multiplier_report<120, 0>::selector());
        static_assert(table0[1].size == sizeof(resolution_multiplier_report<120, 0>));

        // test both compile-time and runtime
        static_assert(hid::rdf::get_application_usage_id(rp0.descriptor) ==
                      hid::page::generic_desktop::MOUSE);
        CHECK(hid::rdf::get_application_usage_id(hid::rdf::descriptor_view(desc0)) ==
              hid::page::generic_desktop::MOUSE);

        static constexpr auto desc5 = high_res_mouse_desc<5>();
        constexpr auto rp5 = hid::report_protocol(desc5);
        static_assert(rp5.input_report_count == 1);
        static_assert(rp5.max_input_size == 8);
        static_assert(sizeof(hid::app::mouse::pointer_report<5>) == 4);
        static_assert(rp5.feature_report_count == 1);
        static_assert(rp5.max_feature_size == 2);
        static_assert(rp5.output_report_count == 0);
        static_assert(rp5.max_output_size == 0);
        static_assert(rp5.uses_report_ids());

        constexpr auto table5 = hid::make_report_properties_table<high_res_mouse_desc<5>()>();
        static_assert(table5.size() == 2);
        static_assert(table5[0].selector == pointer_report<5>::selector());
        static_assert(table5[0].size == rp5.max_input_size);
        static_assert(table5[1].selector == resolution_multiplier_report<120, 5>::selector());
        static_assert(table5[1].size == sizeof(resolution_multiplier_report<120, 5>));

        // test both compile-time and runtime
        static_assert(hid::rdf::get_application_usage_id(rp5.descriptor) ==
                      hid::page::generic_desktop::MOUSE);
        CHECK(hid::rdf::get_application_usage_id(hid::rdf::descriptor_view(desc5)) ==
              hid::page::generic_desktop::MOUSE);
    };

    TEST_CASE("report structures")
    {
        using namespace hid::page;

        // report_bitset_range: HID-required behavior on a contiguous usage range
        using buttons_bitset = decltype(hid::app::mouse::pointer_report<0>::buttons);
        static_assert(buttons_bitset::min() == button(1));
        static_assert(buttons_bitset::max() == button(3));
        static_assert(buttons_bitset::size() == 3);
        static_assert(sizeof(hid::app::mouse::pointer_report<0>) == 3);

        hid::app::mouse::pointer_report<0> report0;
        CHECK(not report0.buttons.test(button(1)));
        CHECK(report0.buttons.set(button(1), true));
        CHECK(report0.buttons.set(button(3), true));
        CHECK(report0.buttons.in_range(button(1)));
        CHECK(report0.buttons.in_range(button(3)));
        CHECK(not report0.buttons.in_range(button(4)));
        CHECK(not report0.buttons.set(button(4), true));
        CHECK(report0.buttons.test(button(1)));
        CHECK(not report0.buttons.test(button(2)));
        CHECK(report0.buttons.test(button(3)));

        CHECK(report0.buttons.flip(button(2)));
        CHECK(report0.buttons.test(button(2)));
        CHECK(report0.buttons.reset(button(2)));
        CHECK(not report0.buttons.test(button(2)));

        hid::app::mouse::pointer_report<0> report1;
        report1.buttons.set(button(1), true);
        report1.buttons.set(button(3), true);
        CHECK(report0.buttons == report1.buttons);
        report0.buttons.reset();
        CHECK(report0.buttons != report1.buttons);
    };

    TEST_CASE("resolution multiplier report")
    {
        constexpr auto make = [](std::uint8_t bits)
        {
            hid::app::mouse::resolution_multiplier_report<120, 5> report;
            report.resolutions = bits;
            return report;
        };
        static_assert(not make(0).high_resolution());
        static_assert(make(0x01).high_resolution());
        static_assert(make(0x01).vertical_scroll_multiplier() == 120);
        static_assert(make(0x01).horizontal_scroll_multiplier() == 1);
        static_assert(make(0x04).horizontal_scroll_multiplier() == 120);
        CHECK(make(0x05).high_resolution());
    };
};
