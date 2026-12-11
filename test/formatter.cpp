#include "hid/rdf/formatter.hpp"
#include <string>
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

        // the name isn't a format string, its braces are printed as they are
        out = std::format("{}", keyboard_keypad::KEYBOARD_LEFT_BRACE);
        CHECK(out == "Keyboard [ { (Left Brace)"sv);

        // a placeholder in a generic usage name is substituted with the usage ID
        out = std::format("{}", unicode(0x3a));
        CHECK(out == "Unicode 58"sv);

        // no inline usage switch on the page, nothing is appended
        out = std::format("{}", sensor::ELECTRICAL_CURRENT);
        CHECK(out == "Electrical: Current"sv);
    };

    TEST_CASE("formatter - usage empty format spec")
    {
        // the parse context may be empty, without a closing brace
        static_assert(
            []
            {
                std::format_parse_context ctx{std::string_view{}};
                std::formatter<hid::usage_t> fmt;
                return fmt.parse(ctx) == ctx.end();
            }());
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

    TEST_CASE("formatter - descriptor indentation width")
    {
        // clang-format off
        static constexpr auto desc = descriptor(
            usage_page<generic_desktop>(),
            usage(generic_desktop::MOUSE),
            collection::application(
                usage(generic_desktop::POINTER),
                collection::physical(
                    usage(generic_desktop::X),
                    logical_limits<1, 1>(-127, 127),
                    report_count(1),
                    report_size(8),
                    input::relative_variable()
                )
            )
        );
        // clang-format on
        constexpr auto format_lines = [](std::string_view indent)
        {
            const std::string i1(indent);
            const std::string i2 = i1 + i1;
            return "Usage Page(Generic Desktop)\n"
                   "Usage(Mouse)\n"
                   "Collection(Application)\n" +
                   i1 + "Usage(Pointer)\n" + i1 + "Collection(Physical)\n" + i2 + "Usage(X)\n" +
                   i2 + "Logical Minimum(-127)\n" + i2 + "Logical Maximum(127)\n" + i2 +
                   "Report Count(1)\n" + i2 + "Report Size(8)\n" + i2 +
                   "Input(Data,Variable,Relative)\n" + i1 +
                   "End Collection()\n"
                   "End Collection()\n";
        };
        auto view = descriptor_view(desc);

        // the default is 4 spaces
        CHECK(std::format("{}", view) == format_lines("    "));
        CHECK(std::format("{:4}", view) == format_lines("    "));
        CHECK(std::format("{:2}", view) == format_lines("  "));
        CHECK(std::format("{:0}", view) == format_lines(""));
        CHECK(std::format("{:12}", view) == format_lines("            "));

        // anything but a width is rejected
        const auto rejects = [&view](std::string_view fmt)
        {
            try
            {
                static_cast<void>(std::vformat(fmt, std::make_format_args(view)));
            }
            catch (const std::format_error&)
            {
                return true;
            }
            return false;
        };
        CHECK(rejects("{:x}"));
        CHECK(rejects("{:2x}"));
        CHECK(rejects("{:-2}"));
        CHECK(rejects("{:256}"));
        CHECK(rejects("{:99999999999}"));
        CHECK(!rejects("{:255}"));
    };
};
