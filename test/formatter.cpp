#include "hid/rdf/formatter.hpp"
#include "hid/rdf/descriptor.hpp"
#include "test_framework.hpp"
#include <string_view>
using namespace std::literals::string_view_literals;

using namespace hid::page;
using namespace hid::rdf;

SUITE(formatter)
{
    TEST_CASE("formatter - usage concept type")
    {
        auto out = std::format("{:p}", consumer::HELP);
        CHECK(out == "Consumer / Help"sv);

        out = std::format("{}", consumer::HELP);
        CHECK(out == "Help"sv);

        out = std::format("{:p#06x}", (consumer)0xfffe);
        CHECK(out == "Consumer / 0xfffe"sv);

        out = std::format("{:#06x}", (consumer)0xfffe);
        CHECK(out == "0xfffe"sv);

        out = std::format("{}", button(4));
        CHECK(out == "Button 4"sv);

        out = std::format("{:p}", button(4));
        CHECK(out == "Button / Button 4"sv);

        out = std::format("{:p#06x}", ordinal(16));
        CHECK(out == "Ordinal / Instance 16"sv);

        out = std::format("{}", sensor::ELECTRICAL_CURRENT | sensor::MAXIMUM);
        CHECK(out == "Electrical: Current Maximum"sv);
    };

    TEST_CASE("formatter - usage value")
    {
        auto out = std::format("{:p}", hid::usage_t(consumer::HELP));
        CHECK(out == "Consumer / Help"sv);

        out = std::format("{}", hid::usage_t(consumer::HELP));
        CHECK(out == "Help"sv);

        out = std::format("{:p#06x}", hid::usage_t((consumer)0xfffe));
        CHECK(out == "Consumer / 0xfffe"sv);

        out = std::format("{:#06x}", hid::usage_t((consumer)0xfffe));
        CHECK(out == "0xfffe"sv);

        out = std::format("{}", hid::usage_t(button(4)));
        CHECK(out == "Button 4"sv);

        out = std::format("{:p}", hid::usage_t(button(4)));
        CHECK(out == "Button / Button 4"sv);

        out = std::format("{:p#06x}", hid::usage_t(ordinal(16)));
        CHECK(out == "Ordinal / Instance 16"sv);

        out = std::format("{:p#06x}", hid::usage_t(0xfedc, 0x1234));
        CHECK(out == "unknown(0xfedc) / 0x1234"sv);

        out = std::format("{}", hid::usage_t(sensor::ELECTRICAL_CURRENT | sensor::MAXIMUM));
        CHECK(out == "Electrical: Current Maximum"sv);
    };

    TEST_CASE("formatter - delimiter")
    {
        // clang-format off
        static constexpr auto desc = descriptor(
            usage_page<generic_desktop>(),
            usage(generic_desktop::MOUSE),
            collection::application(
                usage(generic_desktop::POINTER),
                collection::physical(
                    delimited(
                        usage(generic_desktop::X),
                        usage(generic_desktop::Y)
                    ),
                    logical_limits<1, 1>(-127, 127),
                    report_count(1),
                    report_size(8),
                    input::relative_variable()
                )
            )
        );
        // clang-format on
        auto out = std::format("{}", descriptor_view(desc));
        // HID 1.11 6.2.2.8: Delimiter(1) opens the set, Delimiter(0) closes it
        CHECK(out == "Usage Page(Generic Desktop)\n"
                     "Usage(Mouse)\n"
                     "Collection(Application)\n"
                     "    Usage(Pointer)\n"
                     "    Collection(Physical)\n"
                     "        Delimiter(Open)\n"
                     "        Usage(X)\n"
                     "        Usage(Y)\n"
                     "        Delimiter(Close)\n"
                     "        Logical Minimum(-127)\n"
                     "        Logical Maximum(127)\n"
                     "        Report Count(1)\n"
                     "        Report Size(8)\n"
                     "        Input(Data,Variable,Relative)\n"
                     "    End Collection()\n"
                     "End Collection()\n"sv);
    };
};
