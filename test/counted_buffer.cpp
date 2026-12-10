#include "hid/counted_buffer.hpp"
#include "hid/page/generic_desktop.hpp"
#include "hid/rdf/descriptor.hpp"
#include "hid/report_protocol.hpp"
#include "test_framework.hpp"

template <std::size_t MAX_SIZE>
struct buffer_report : hid::report::base<hid::report::type::INPUT, 0>
{
    hid::counted_buffer<MAX_SIZE> data;
};

template <std::size_t MAX_SIZE>
constexpr auto buffer_descriptor()
{
    using namespace hid::rdf;
    using namespace hid::page;
    // clang-format off
    return descriptor(
        usage_page<generic_desktop>(),
        usage(generic_desktop::SYSTEM_CONTROL),
        collection::application(
            hid::counted_buffer<MAX_SIZE>::template descriptor<hid::report::type::INPUT>(
                generic_desktop::X)
        )
    );
    // clang-format on
}

SUITE(counted_buffer_)
{
    TEST_CASE("counted buffer report descriptor")
    {
        static constexpr auto desc16 = buffer_descriptor<16>();
        constexpr auto rp16 = hid::report_protocol(desc16);
        static_assert(rp16.input_report_count == 1);
        static_assert(rp16.max_input_size == sizeof(buffer_report<16>));

        // the byte count and the report count need 2 byte wide items
        static constexpr auto desc300 = buffer_descriptor<300>();
        constexpr auto rp300 = hid::report_protocol(desc300);
        static_assert(rp300.max_input_size == sizeof(buffer_report<300>));

        buffer_report<16> report{};
        report.data.set_size(20);
        CHECK(report.data.size() == 16U);
    };
};
