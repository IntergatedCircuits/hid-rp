#include <cstdint>
#include <span>
#include <vector>
#include "hid/rdf/descriptor_view.hpp"
#include "hid/report_protocol.hpp"
#include "test_framework.hpp"

namespace
{
using bytes = std::vector<std::uint8_t>;

bytes concat(std::initializer_list<bytes> parts)
{
    bytes result;
    for (const auto& part : parts)
    {
        result.insert(result.end(), part.begin(), part.end());
    }
    return result;
}

/// @brief Runs the report protocol validator on the descriptor at runtime,
///        where the failed checks throw the exception.
void validate(const bytes& desc)
{
    const hid::report_protocol_properties::parser<hid::rdf::reinterpret_iterator> parser(
        hid::rdf::descriptor_view(desc.data(), desc.size()));
}

template <typename TException>
bool rejects(const bytes& desc)
{
    return boost::ut::throws<TException>([&] { validate(desc); });
}

bool accepts(const bytes& desc)
{
    return boost::ut::nothrow([&] { validate(desc); });
}

// Usage Page (Generic Desktop), Usage (Mouse), Collection (Application), Usage (X)
bytes tlc_begin()
{
    return {0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x09, 0x30};
}
// End Collection
bytes tlc_end()
{
    return {0xc0};
}
// Input (Data, Variable, Absolute)
bytes input_variable()
{
    return {0x81, 0x02};
}
// Input (Data, Array, Absolute)
bytes input_array()
{
    return {0x81, 0x00};
}
// Input (Data, Variable, Absolute, Buffered Bytes)
bytes input_buffered()
{
    return {0x82, 0x02, 0x01};
}

/// @brief A single data field in an application collection.
bytes field(const bytes& limits, std::uint8_t size, std::uint8_t count, const bytes& main_item)
{
    return concat({tlc_begin(), limits, {0x75, size, 0x95, count}, main_item, tlc_end()});
}
} // namespace

SUITE(descriptor_validation)
{
    using namespace hid::rdf;

    TEST_CASE("variable field logical limits")
    {
        // 8 bit signed
        CHECK(accepts(field({0x15, 0x80, 0x25, 0x7f}, 8, 1, input_variable())));
        CHECK(rejects<ex_logical_min_oob>(
            field({0x16, 0x7f, 0xff, 0x25, 0x7f}, 8, 1, input_variable())));
        CHECK(rejects<ex_logical_max_oob>(
            field({0x15, 0x80, 0x26, 0x80, 0x00}, 8, 1, input_variable())));
        // a negative minimum makes the field two's complement, 255 doesn't fit
        CHECK(rejects<ex_logical_max_oob>(
            field({0x15, 0xff, 0x26, 0xff, 0x00}, 8, 1, input_variable())));

        // 8 bit unsigned
        CHECK(accepts(field({0x15, 0x00, 0x26, 0xff, 0x00}, 8, 1, input_variable())));
        CHECK(rejects<ex_logical_max_oob>(
            field({0x15, 0x00, 0x26, 0x00, 0x01}, 8, 1, input_variable())));

        // 4 bit fields
        CHECK(accepts(field({0x15, 0x00, 0x25, 0x0f}, 4, 2, input_variable())));
        CHECK(rejects<ex_logical_max_oob>(field({0x15, 0x00, 0x25, 0x10}, 4, 2, input_variable())));
        CHECK(accepts(field({0x15, 0xf8, 0x25, 0x07}, 4, 2, input_variable())));
        CHECK(rejects<ex_logical_max_oob>(field({0x15, 0xf8, 0x25, 0x08}, 4, 2, input_variable())));
        CHECK(rejects<ex_logical_min_oob>(field({0x15, 0xf7, 0x25, 0x07}, 4, 2, input_variable())));

        // 1 bit field
        CHECK(accepts(field({0x15, 0x00, 0x25, 0x01}, 1, 8, input_variable())));
        CHECK(rejects<ex_logical_max_oob>(field({0x15, 0x00, 0x25, 0x02}, 1, 8, input_variable())));

        // 32 bit and larger fields aren't range checked, any 32 bit limit fits
        CHECK(accepts(field({0x17, 0x00, 0x00, 0x00, 0x80, 0x27, 0xff, 0xff, 0xff, 0x7f}, 32, 1,
                            input_variable())));
        CHECK(accepts(field({0x15, 0x00, 0x27, 0xff, 0xff, 0xff, 0x7f}, 40, 1, input_variable())));

        // crossed limits
        CHECK(rejects<ex_logical_limits_crossed>(
            field({0x15, 0x05, 0x25, 0x01}, 8, 1, input_variable())));
        // 0xff is -1 in a 1 byte item
        CHECK(rejects<ex_logical_limits_crossed>(
            field({0x15, 0x00, 0x25, 0xff}, 8, 1, input_variable())));
    };

    TEST_CASE("array and buffered bytes field logical limits")
    {
        // array fields are unsigned, 0xff is 255
        CHECK(accepts(field({0x15, 0x00, 0x25, 0xff}, 8, 1, input_array())));
        CHECK(accepts(field({0x15, 0x01, 0x25, 0xff}, 8, 1, input_array())));
        CHECK(rejects<ex_logical_max_oob>(
            field({0x15, 0x01, 0x26, 0x00, 0x01}, 8, 1, input_array())));
        CHECK(rejects<ex_logical_min_oob>(field({0x15, 0x02, 0x25, 0x10}, 8, 1, input_array())));
        CHECK(accepts(field({0x15, 0x00, 0x25, 0x0f}, 4, 2, input_array())));
        CHECK(rejects<ex_logical_max_oob>(field({0x15, 0x00, 0x25, 0x10}, 4, 2, input_array())));
        CHECK(rejects<ex_logical_limits_crossed>(
            field({0x15, 0x01, 0x25, 0x00}, 8, 1, input_array())));

        CHECK(accepts(field({0x15, 0x00, 0x25, 0xff}, 8, 2, input_buffered())));
        CHECK(rejects<ex_logical_max_oob>(
            field({0x15, 0x00, 0x26, 0x00, 0x01}, 8, 2, input_buffered())));
    };
    TEST_CASE("report ID range")
    {
        const bytes limits{0x15, 0x00, 0x25, 0x01};
        CHECK(accepts(field(concat({{0x85, 0x01}, limits}), 1, 8, input_variable())));
        CHECK(accepts(field(concat({{0x85, 0xff}, limits}), 1, 8, input_variable())));
        CHECK(accepts(field(concat({{0x86, 0xff, 0x00}, limits}), 1, 8, input_variable())));
        CHECK(rejects<ex_report_id_zero>(
            field(concat({{0x85, 0x00}, limits}), 1, 8, input_variable())));
        // 2 byte IDs that would be truncated to a valid or zero ID
        CHECK(rejects<ex_report_id_excess>(
            field(concat({{0x86, 0x01, 0x01}, limits}), 1, 8, input_variable())));
        CHECK(rejects<ex_report_id_excess>(
            field(concat({{0x86, 0x00, 0x01}, limits}), 1, 8, input_variable())));
        CHECK(rejects<ex_report_id_excess>(
            field(concat({{0x87, 0x01, 0x00, 0x00, 0x01}, limits}), 1, 8, input_variable())));
    };
};
