#include <algorithm>
#include "hid/app/gamepad.hpp"
#include "hid/report_protocol.hpp"
#include "test_framework.hpp"

using namespace hid::app::gamepad;

SUITE(gamepad_)
{
    TEST_CASE("gamepad report descriptor")
    {
        using namespace hid::rdf;
        using namespace hid::page;
        // clang-format off
        static constexpr auto desc = descriptor(
            usage_page<generic_desktop>(),
            usage(generic_desktop::GAMEPAD),
            collection::application(
                left_joystick_descriptor<-127, 127>(),
                right_joystick_descriptor<-127, 127>(),
                triggers_descriptor<0, 255>(),
                dpad_descriptor()
            )
        );
        // clang-format on
        constexpr auto rp = hid::report_protocol(desc);
        // 2 + 2 joystick bytes, 2 * 16 bit triggers, 4 bit hat switch + 4 bit padding
        static_assert(rp.max_input_size == 9);
        static_assert(rp.input_report_count == 1);
        static_assert(not rp.uses_report_ids());

        // the hat switch's unit is degrees with exponent 0, and its globals are restored by Pop
        constexpr auto dpad = dpad_descriptor();
        constexpr std::array<byte_type, 4> degree_unit{0x65, 0x14, 0x55, 0x00};
        static_assert(std::ranges::search(dpad, degree_unit).size() == degree_unit.size());
        constexpr std::array<byte_type, 1> pop{0xb4};
        static_assert(std::ranges::search(dpad, pop).size() == pop.size());
        CHECK(rp.max_input_size == 9);
    };
};
