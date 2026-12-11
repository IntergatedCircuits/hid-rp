// Runtime parsing of invalid descriptors, built without exceptions and with NDEBUG
// (see CMakeLists.txt), where a failed check doesn't stop the execution. The parser must
// stop on its own instead of accessing memory out of bounds (built with AddressSanitizer
// where available).
#include <array>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>
#include <source_location>
#include <string_view>

namespace
{
const char* last_failure = nullptr;
std::source_location last_location{};
unsigned failure_count = 0;
} // namespace

// record the failed checks instead of throwing or asserting
#define HID_RP_RUNTIME_FAILURE(EXCEPTION, LOCATION)                                                \
    static_cast<void>((last_failure = (EXCEPTION).what()), (last_location = (LOCATION)),           \
                      ++failure_count)

#include "hid/rdf/descriptor_view.hpp"
#include "hid/rdf/parser.hpp"
#include "hid/report_protocol.hpp"

namespace
{
using bytes = std::vector<std::uint8_t>;
using namespace hid::rdf;

unsigned test_errors = 0;

void check(bool condition, const char* what, int line)
{
    if (!condition)
    {
        std::printf("line %d: check failed: %s\n", line, what);
        ++test_errors;
    }
}
#define CHECK(...) check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

/// @brief A parser that only does the generic item parsing.
struct items_parser : public parser<reinterpret_iterator>
{
    items_parser() = default;
};

/// @brief Copies the bytes to an exactly sized heap buffer, so out of bounds reads are detected.
struct exact_buffer
{
    explicit exact_buffer(const bytes& data)
        : storage(data)
    {
        storage.shrink_to_fit();
    }
    [[nodiscard]] descriptor_view view() const { return {storage.data(), storage.size()}; }

    bytes storage;
};

/// @brief Returns the offset of the iterator in the view.
std::size_t offset(const descriptor_view& view, reinterpret_iterator it)
{
    return items_view_base<reinterpret_iterator>(view.begin(), it).size();
}

void reset_failures()
{
    last_failure = nullptr;
    failure_count = 0;
}

bool failed_with(const char* name)
{
    return (failure_count > 0) and (std::strcmp(last_failure, name) == 0);
}

template <typename TException>
const char* name_of()
{
    return TException().what();
}

void test_bounds()
{
    // a long item prefix at the end, the size byte is outside of the range
    {
        exact_buffer buf({0x05, 0x01, 0xfe});
        CHECK(!buf.view().has_valid_bounds());
    }
    // long item with incomplete header
    {
        exact_buffer buf({0xfe, 0x00});
        CHECK(!buf.view().has_valid_bounds());
    }
    // long item with incomplete data
    {
        exact_buffer buf({0xfe, 0x02, 0x10, 0x00});
        CHECK(!buf.view().has_valid_bounds());
    }
    // short item with incomplete data
    {
        exact_buffer buf({0x05, 0x01, 0x27, 0x00, 0x00, 0x01});
        CHECK(!buf.view().has_valid_bounds());
    }
    {
        exact_buffer buf({0x05, 0x01, 0xfe, 0x02, 0x10, 0x00, 0x01, 0x27, 0x00, 0x00, 0x01, 0x00});
        CHECK(buf.view().has_valid_bounds());
    }

    // the parsing doesn't start on invalid bounds
    {
        exact_buffer buf({0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0xc0, 0x27, 0x00});
        reset_failures();
        items_parser parser;
        auto it = parser.parse_items(buf.view());
        CHECK(failed_with(name_of<ex_invalid_bounds>()));
        CHECK(it == buf.view().begin());
    }
}

void test_global_stack()
{
    // too many Push items for the parse_items() stack
    {
        exact_buffer buf({0xa4, 0xa4, 0xa4, 0xa4, 0xa4, 0xb4, 0xb4, 0xb4, 0xb4, 0xb4});
        reset_failures();
        items_parser parser;
        auto it = parser.parse_items(buf.view());
        CHECK(failed_with(name_of<ex_global_stack_overflow>()));
        CHECK(it != buf.view().end());
    }
    // a Pop without Push
    {
        exact_buffer buf({0x05, 0x01, 0xb4, 0x05, 0x01});
        reset_failures();
        items_parser parser;
        auto it = parser.parse_items(buf.view());
        CHECK(failed_with(name_of<ex_pop_unmatched>()));
        CHECK(it != buf.view().end());
    }

    // fixed_stack_parse() with a too small stack stops at the overflowing Push
    {
        exact_buffer buf({0x05, 0x01, 0xa4, 0x05, 0x02, 0xa4, 0x05, 0x03, 0xb4, 0xb4});
        reset_failures();
        items_parser parser;
        std::array<global_item_store, 2> stack{};
        auto it = parser.fixed_stack_parse(buf.view(), stack);
        CHECK(failed_with(name_of<ex_global_stack_overflow>()));
        CHECK(offset(buf.view(), it) == 5);
    }
    // ... or at the unmatched Pop
    {
        exact_buffer buf({0x05, 0x01, 0xa4, 0xb4, 0xb4, 0x05, 0x01});
        reset_failures();
        items_parser parser;
        std::array<global_item_store, 2> stack{};
        auto it = parser.fixed_stack_parse(buf.view(), stack);
        CHECK(failed_with(name_of<ex_pop_unmatched>()));
        CHECK(offset(buf.view(), it) == 4);
    }
    // ... or immediately when there is no stack
    {
        exact_buffer buf({0x05, 0x01});
        reset_failures();
        items_parser parser;
        auto it = parser.fixed_stack_parse(buf.view(), std::span<global_item_store>());
        CHECK(failed_with(name_of<ex_global_stack_overflow>()));
        CHECK(it == buf.view().begin());
    }
}

void test_unknown_global_item()
{
    // reserved global tags (12..15) can't be stored
    for (std::uint8_t prefix : {0xc4, 0xd4, 0xe4, 0xf4})
    {
        exact_buffer buf({0x05, 0x01, prefix, 0x05, 0x01});
        reset_failures();
        items_parser parser;
        auto it = parser.parse_items(buf.view());
        CHECK(failed_with(name_of<ex_item_unknown>()));
        CHECK(offset(buf.view(), it) == 2);
    }
}

void test_missing_globals()
{
    // a data field without any global items
    exact_buffer buf({0x09, 0x02, 0xa1, 0x01, 0x09, 0x30, 0x81, 0x02, 0xc0});
    reset_failures();
    const hid::report_protocol_properties::parser<reinterpret_iterator> parser(buf.view());
    CHECK(failure_count > 0);

    // the failure carries the location of the failed check: the missing report size is
    // detected by the parser
    CHECK(failed_with(name_of<ex_report_size_missing>()) or
          failed_with(name_of<ex_report_count_missing>()) or
          failed_with(name_of<ex_logical_min_missing>()) or
          failed_with(name_of<ex_logical_max_missing>()));
    CHECK(std::string_view(last_location.file_name()).ends_with("parser.hpp"));
    CHECK(last_location.line() > 0);
}
} // namespace

int main()
{
    test_bounds();
    test_global_stack();
    test_unknown_global_item();
    test_missing_globals();
    if (test_errors > 0)
    {
        std::printf("%u checks failed\n", test_errors);
        return 1;
    }
    return 0;
}
