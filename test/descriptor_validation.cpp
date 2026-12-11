#include <array>
#include <cstdint>
#include <span>
#include <tuple>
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

/// @brief A parser that only does the generic item parsing.
struct items_parser : public hid::rdf::parser<hid::rdf::reinterpret_iterator>
{
    items_parser() = default;
};

/// @brief Returns the offset of the first item that wasn't processed by parse_items().
std::size_t parse_items_end(const bytes& desc)
{
    const hid::rdf::descriptor_view view(desc.data(), desc.size());
    items_parser parser;
    auto it = parser.parse_items(view);
    return hid::rdf::items_view_base<hid::rdf::reinterpret_iterator>(view.begin(), it).size();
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
    TEST_CASE("report size limit")
    {
        // Report Size (8), Report Count (n), Input
        const auto bytes_field = [](std::uint8_t count_lo, std::uint8_t count_hi)
        {
            return concat({{0x75, 0x08, 0x96, count_lo, count_hi}, input_variable()});
        };
        const auto report = [](const bytes& fields)
        {
            return concat({tlc_begin(), {0x15, 0x00, 0x26, 0xff, 0x00}, fields, tlc_end()});
        };

        // over 8191 bytes, the bit size doesn't fit in 16 bits
        {
            const auto desc = report(bytes_field(0x00, 0x20));
            const hid::report_protocol_properties::parser<reinterpret_iterator> parser(
                descriptor_view(desc.data(), desc.size()));
            CHECK(parser.max_report_size(hid::report::type::INPUT) == 0x2000);
        }
        {
            const auto desc = report(bytes_field(0xff, 0xff));
            const hid::report_protocol_properties::parser<reinterpret_iterator> parser(
                descriptor_view(desc.data(), desc.size()));
            CHECK(parser.max_report_size(hid::report::type::INPUT) == 0xffff);
        }
        CHECK(rejects<ex_report_invalid_size>(
            report(concat({bytes_field(0xff, 0xff), bytes_field(0x01, 0x00)}))));
        CHECK(rejects<ex_report_invalid_size>(
            report(concat({bytes_field(0x00, 0x80), bytes_field(0x00, 0x80)}))));
        // the report ID byte counts too
        {
            const auto desc = report(concat({{0x85, 0x01}, bytes_field(0xfe, 0xff)}));
            const hid::report_protocol_properties::parser<reinterpret_iterator> parser(
                descriptor_view(desc.data(), desc.size()));
            CHECK(parser.max_report_size(hid::report::type::INPUT) == 0xffff);
        }
        CHECK(rejects<ex_report_invalid_size>(
            report(concat({{0x85, 0x01}, bytes_field(0xff, 0xff)}))));
        // a huge field doesn't wrap around
        CHECK(rejects<ex_report_invalid_size>(report(concat(
            {{0x77, 0x00, 0x00, 0x00, 0x80, 0x97, 0x00, 0x00, 0x00, 0x80}, input_variable()}))));
        // other reports have their own size
        CHECK(accepts(report(concat(
            {{0x85, 0x01}, bytes_field(0xfe, 0xff), {0x85, 0x02}, bytes_field(0xfe, 0xff)}))));
    };

    TEST_CASE("report ID missing")
    {
        const bytes limits{0x15, 0x00, 0x25, 0x01};
        // Report Size (1), Report Count (8), Input
        const bytes byte_field = concat({{0x75, 0x01, 0x95, 0x08}, input_variable()});
        const auto report = [&](const bytes& fields)
        {
            return concat({tlc_begin(), limits, fields, tlc_end()});
        };

        CHECK(accepts(report(concat({{0x85, 0x01}, byte_field, {0x85, 0x02}, byte_field}))));
        // field without ID first
        CHECK(
            rejects<ex_report_id_missing>(report(concat({byte_field, {0x85, 0x01}, byte_field}))));
        // field without ID after one with ID, the ID is removed by Pop
        CHECK(rejects<ex_report_id_missing>(
            report(concat({{0xa4, 0x85, 0x01}, byte_field, {0xb4}, byte_field}))));
        // the same in another report type: Output
        CHECK(rejects<ex_report_id_missing>(report(
            concat({{0xa4, 0x85, 0x01}, byte_field, {0xb4, 0x75, 0x01, 0x95, 0x08, 0x91, 0x02}}))));
        // Push and Pop keeping the ID
        CHECK(accepts(report(concat({{0x85, 0x01, 0xa4}, byte_field, {0xb4}, byte_field}))));
    };

    TEST_CASE("top level collection type")
    {
        const bytes body{0x09, 0x30, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02};
        // Application with a nested Physical collection
        CHECK(accepts(concat(
            {{0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x09, 0x01, 0xa1, 0x00}, body, {0xc0, 0xc0}})));
        // Physical
        CHECK(rejects<ex_collection_top_level_not_application>(
            concat({{0x05, 0x01, 0x09, 0x02, 0xa1, 0x00}, body, {0xc0}})));
        // Logical
        CHECK(rejects<ex_collection_top_level_not_application>(
            concat({{0x05, 0x01, 0x09, 0x02, 0xa1, 0x02}, body, {0xc0}})));
        // second TLC
        CHECK(rejects<ex_collection_top_level_not_application>(
            concat({{0x05, 0x01, 0x09, 0x02, 0xa1, 0x01},
                    body,
                    {0xc0, 0x09, 0x02, 0xa1, 0x00},
                    body,
                    {0xc0}})));
        // nested Application
        CHECK(rejects<ex_collection_nested_application>(concat(
            {{0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x09, 0x01, 0xa1, 0x01}, body, {0xc0, 0xc0}})));
    };
    TEST_CASE("parse_items end iterator")
    {
        CHECK(parse_items_end({}) == 0U);
        // no main items, nothing processed until the end
        CHECK(parse_items_end({0x05, 0x01, 0x15, 0x00}) == 4U);
        // the items after the last main item
        CHECK(parse_items_end({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0, 0x05, 0x01}) == 7U);
        CHECK(parse_items_end({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0}) == 7U);
    };
    TEST_CASE("application usage")
    {
        const auto usage_id = [](const bytes& desc)
        {
            return get_application_usage_id(descriptor_view(desc.data(), desc.size()));
        };
        const auto mouse = hid::usage_t(0x00010002);

        CHECK(usage_id({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0}) == mouse);
        CHECK(usage_id({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0, 0x09, 0x06, 0xa1, 0x01, 0xc0}) ==
              mouse);
        // the parsing stops at the first top-level collection,
        // what follows it isn't verified here
        CHECK(usage_id({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01}) == mouse);
        CHECK(usage_id({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0, 0xc0}) == mouse);

        CHECK(
            boost::ut::throws<ex_usage_missing>([&] { usage_id({0x05, 0x01, 0xa1, 0x01, 0xc0}); }));
        CHECK(boost::ut::throws<ex_collection_top_level_not_application>(
            [&] { usage_id({0x05, 0x01, 0x09, 0x02, 0xa1, 0x00, 0xc0}); }));
        CHECK(
            boost::ut::throws<ex_collection_missing>([&] { usage_id({0x05, 0x01, 0x09, 0x02}); }));
    };
    TEST_CASE("bounds and global stack depth")
    {
        using items_parser_base = parser<reinterpret_iterator>;
        const auto depth = [](const bytes& desc)
        {
            return items_parser_base::check_bounds_and_global_stack_depth(
                descriptor_view(desc.data(), desc.size()));
        };
        CHECK(depth({}).value() == 0U);
        CHECK(depth({0x05, 0x01, 0xa4, 0xa4, 0xb4, 0xa4, 0xb4, 0xb4}).value() == 2U);
        CHECK(depth({0xa4, 0xb4, 0xa4, 0xb4, 0xa4}).value() == 1U);
        CHECK(depth({0xa4, 0xa4, 0xa4, 0xa4, 0xa4, 0xa4}).value() == 6U);
        CHECK(boost::ut::throws<ex_invalid_bounds>(
            [&] { std::ignore = depth({0x05, 0x01, 0xa4, 0x06, 0x00}); }));
        CHECK(boost::ut::throws<ex_invalid_bounds>([&] { std::ignore = depth({0xa4, 0xfe}); }));
        CHECK(boost::ut::throws<ex_pop_unmatched>(
            [&] { std::ignore = depth({0xa4, 0xb4, 0xb4, 0xa4}); }));

        // compile-time use
        constexpr auto desc = std::to_array<std::uint8_t>({0xa4, 0x05, 0x01, 0xa4, 0xb4, 0xb4});
        static_assert(parser<copy_iterator>::check_bounds_and_global_stack_depth(
                          ce_descriptor_view(desc)) == 2U);

        // the per item bounds check
        const bytes items{0x05, 0x01, 0x06, 0x00};
        const descriptor_view view(items.data(), items.size());
        auto it = view.begin();
        CHECK(view.has_valid_bounds(it));
        ++it;
        CHECK(!view.has_valid_bounds(it));
        CHECK(!view.has_valid_bounds(view.end()));

        // parse_items() supports a stack depth of 4
        const bytes body{0x09, 0x30, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02};
        const auto nested = [&](unsigned pushes)
        {
            bytes result = concat({{0x05, 0x01, 0x09, 0x02, 0xa1, 0x01}, body});
            result.insert(result.end(), pushes, 0xa4);
            result.insert(result.end(), pushes, 0xb4);
            result.push_back(0xc0);
            return result;
        };
        CHECK(accepts(nested(4)));
        CHECK(rejects<ex_global_stack_overflow>(nested(5)));
        CHECK(rejects<ex_invalid_bounds>(concat({nested(1), {0x26, 0x00}})));
        CHECK(rejects<ex_pop_unmatched>(concat({nested(1), {0xb4}})));
    };
};
