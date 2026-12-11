// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include "hid/rdf/constants.hpp"
#include "hid/rdf/descriptor_view.hpp"
#include "hid/rdf/exception.hpp"
#include "hid/rdf/item.hpp"
#include "hid/rdf/parser.hpp"
#include "hid/report.hpp"

namespace hid
{
struct report_protocol_properties
{
    using descriptor_view_type = rdf::ce_descriptor_view;
    using size_type = std::uint16_t;

    size_type max_input_size{};
    size_type max_output_size{};
    size_type max_feature_size{};
    report::id::type input_report_count{};
    report::id::type output_report_count{};
    report::id::type feature_report_count{};
    bool report_id_present{};

    constexpr bool operator==(const report_protocol_properties& other) const = default;
    constexpr bool operator!=(const report_protocol_properties& other) const = default;

    [[nodiscard]] constexpr size_type max_report_size() const
    {
        return std::max({max_input_size, max_output_size, max_feature_size});
    }
    [[nodiscard]] constexpr size_type max_report_size(report::type type) const
    {
        switch (type)
        {
        case report::type::INPUT:
            return max_input_size;
        case report::type::OUTPUT:
            return max_output_size;
        case report::type::FEATURE:
            return max_feature_size;
        default:
            return 0;
        }
    }

    [[nodiscard]] constexpr size_type report_count() const
    {
        return input_report_count + output_report_count + feature_report_count;
    }
    [[nodiscard]] constexpr report::id::type report_count(report::type type) const
    {
        switch (type)
        {
        case report::type::INPUT:
            return input_report_count;
        case report::type::OUTPUT:
            return output_report_count;
        case report::type::FEATURE:
            return feature_report_count;
        default:
            return 0;
        }
    }

    [[nodiscard]] constexpr bool uses_report_ids() const { return report_id_present; }

    /// @brief Define the report protocol properties, with no report ID use.
    /// @param max_in_size: The size of the longest INPUT report in bytes, including the report
    /// ID (if used)
    /// @param max_out_size: The size of the longest OUTPUT report in bytes, including the report
    /// ID (if used)
    /// @param max_feat_size: The size of the longest FEATURE report in bytes, including the
    /// report ID (if used)
    constexpr explicit report_protocol_properties(size_type max_in_size, size_type max_out_size,
                                                  size_type max_feat_size)
        : max_input_size(max_in_size),
          max_output_size(max_out_size),
          max_feature_size(max_feat_size),
          input_report_count((max_in_size != 0) ? 1 : 0),
          output_report_count((max_out_size != 0) ? 1 : 0),
          feature_report_count((max_feat_size != 0) ? 1 : 0)
    {}

    /// @brief Define the report protocol properties manually.
    /// @param max_in_size: The size of the longest INPUT report in bytes, including the report
    /// ID (if used)
    /// @param max_out_size: The size of the longest OUTPUT report in bytes, including the report
    /// ID (if used)
    /// @param max_feat_size: The size of the longest FEATURE report in bytes, including the
    /// report ID (if used)
    /// @param in_report_count: The number of INPUT reports defined by the protocol
    /// @param out_report_count: The number of OUTPUT reports defined by the protocol
    /// @param feat_report_count: The number of FEATURE reports defined by the protocol
    /// @param report_ids: Whether the protocol uses report IDs at all
    constexpr explicit report_protocol_properties(size_type max_in_size, size_type max_out_size,
                                                  size_type max_feat_size,
                                                  report::id::type in_report_count,
                                                  report::id::type out_report_count,
                                                  report::id::type feat_report_count,
                                                  bool report_ids = true)
        : max_input_size(max_in_size),
          max_output_size(max_out_size),
          max_feature_size(max_feat_size),
          input_report_count(in_report_count),
          output_report_count(out_report_count),
          feature_report_count(feat_report_count),
          report_id_present(report_ids)
    {}

    /// @brief This class parses the HID report descriptor, gathering all report size
    ///        and TLC assignment information, and verifying that the descriptor describes
    ///        a valid HID protocol.
    template <typename TIterator = descriptor_view_type::iterator>
    class parser : public rdf::parser<TIterator>
    {
      public:
        using base = rdf::parser<TIterator>;
        using item_type = base::item_type;
        using items_view_type = base::items_view_type;
        using control = base::control;
        /// @brief Report sizes are accumulated in bits, the byte size must fit in @ref size_type
        using bit_size_type = std::uint32_t;

        constexpr parser(const rdf::descriptor_view_base<TIterator>& desc_view)
            : base()
        {
            base::parse_items(desc_view);

            // when finished, run a final check that each report has byte size
            for (const auto& sizes : report_bit_sizes_)
            {
                for (const auto& size : sizes)
                {
                    rdf::check<rdf::ex_report_total_size_invalid>(size % 8 == 0);
                }
            }
        }

        // https://stackoverflow.com/questions/72835571/constexpr-c-error-destructor-used-before-its-definition
        constexpr ~parser() override = default;

        parser(const parser&) = delete;
        parser& operator=(const parser&) = delete;
        parser(parser&&) = delete;
        parser& operator=(parser&&) = delete;

        /// @brief  Returns the size of a report defined by the descriptor.
        /// @param  sel: the report's type and ID
        /// @return the report's size in bytes, including the report ID, or 0 if the descriptor
        ///         doesn't define such a report
        [[nodiscard]] constexpr size_type report_size(report::selector sel) const
        {
            if (not sel.valid())
            {
                return 0;
            }
            const auto bits = bit_size(sel.type(), sel.id());
            if (bits == 0)
            {
                return 0;
            }
            return static_cast<size_type>(((sel.id() != 0) ? sizeof(report::id) : 0U) + (bits / 8));
        }

        [[nodiscard]] constexpr size_type max_report_size(report::type type) const
        {
            if (!uses_report_ids())
            {
                return static_cast<size_type>(bit_size(type, 0) / 8);
            }
            // index 0 is for the fields without report ID
            auto max_size = static_cast<size_type>(
                std::ranges::max(bit_sizes_by_type(type) | std::views::drop(1)) / 8);
            return (max_size > 0) ? sizeof(report::id) + max_size : 0;
        }

        [[nodiscard]] constexpr bool uses_report_ids() const { return max_report_id() > 0; }

        [[nodiscard]] constexpr report::id::type max_report_id() const
        {
            return std::max(
                std::max(max_report_id(report::type::INPUT), max_report_id(report::type::OUTPUT)),
                max_report_id(report::type::FEATURE));
        }

        [[nodiscard]] constexpr report::id::type max_report_id(report::type type) const
        {
            const auto& sizes = report_bit_sizes_[static_cast<std::size_t>(type) - 1];
            auto rit = std::ranges::find_if(std::views::reverse(sizes),
                                            [](bit_size_type x) { return x != 0; });
            return rit == sizes.rend() ? 0 : std::distance(rit, sizes.rend()) - 1;
        }

        [[nodiscard]] constexpr size_type report_count() const
        {
            return static_cast<size_type>(std::ranges::count_if(std::views::join(report_bit_sizes_),
                                                                [](auto v) { return v > 0; }));
        }
        [[nodiscard]] constexpr report::id::type report_count(report::type type) const
        {
            const auto& sizes = report_bit_sizes_[static_cast<std::size_t>(type) - 1];
            return static_cast<report::id::type>(
                std::ranges::count_if(sizes, [](auto size) { return size > 0; }));
        }

        template <std::size_t N>
        constexpr void fill_report_properties_table(std::array<report::properties, N>& table) const
        {
            rdf::check<rdf::ex_report_table_invalid_size>(table.size() == report_count());
            auto table_it = table.begin();
            for (std::size_t type = 0; type < report_bit_sizes_.size(); ++type)
            {
                for (std::size_t id = 0; id < report_bit_sizes_.front().size(); ++id)
                {
                    if (report_bit_sizes_[type][id] > 0)
                    {
                        std::size_t byte_size =
                            ((id != 0) * sizeof(report::id)) + (report_bit_sizes_[type][id] / 8);
                        rdf::check<rdf::ex_report_invalid_size>(
                            byte_size <= std::numeric_limits<std::uint16_t>::max());
                        *table_it = report::properties{
                            .selector = report::selector(static_cast<report::type>(type + 1), id),
                            .size = static_cast<std::uint16_t>(byte_size),
                        };
                        ++table_it;
                    }
                }
            }
        }

      private:
        using base::check_delimiters;
        using base::get_logical_limits_signed;
        using base::get_logical_limits_unsigned;
        using base::get_physical_limits;
        using base::get_report_data_field_params;
        using base::parse_items;

        constexpr control
        parse_collection_begin([[maybe_unused]] rdf::main::collection_type collection,
                               [[maybe_unused]] const rdf::global_item_store& global_state,
                               const items_view_type& main_section,
                               [[maybe_unused]] unsigned tlc_number) override
        {
            // only for descriptor verification purpose
            rdf::check<rdf::ex_delimiter_invalid_location>(
                !check_delimiters(main_section) or
                (collection != rdf::main::collection_type::APPLICATION));
            return control::CONTINUE;
        }

        constexpr control
        parse_collection_end([[maybe_unused]] const rdf::global_item_store& global_state,
                             const items_view_type& main_section,
                             [[maybe_unused]] unsigned tlc_number) override
        {
            // only for descriptor verification purpose
            rdf::check<rdf::ex_delimiter_invalid_location>(!check_delimiters(main_section));
            return control::CONTINUE;
        }

        // NOLINTNEXTLINE(readability-function-cognitive-complexity)
        constexpr control parse_report_data_field(
            const item_type& main_item, const rdf::global_item_store& global_state,
            [[maybe_unused]] const items_view_type& main_section, unsigned tlc_count) override
        {
            using namespace hid::rdf;
            report::type rtype = main::tag_to_report_type(main_item.main_tag());

            auto report_params = get_report_data_field_params(global_state);
            // either all report fields have an ID, or none of them
            if (report_params.id)
            {
                // check that there is no report field with missing ID
                rdf::check<rdf::ex_report_id_missing>(std::ranges::none_of(
                    report_bit_sizes_, [](const auto& sizes) { return sizes[0] > 0; }));
            }
            else
            {
                // check that there is no report field with ID (possible with Push and Pop)
                rdf::check<rdf::ex_report_id_missing>(!uses_report_ids());
            }

            if (main_item.value_unsigned() & main::data_field_flag::BUFFERED_BYTES)
            {
                rdf::check((report_params.size % 8 == 0) and
                               (bit_size(rtype, report_params.id) % 8 == 0),
                           rdf::ex_buffered_bytes_misaligned(main_item.main_tag()));
            }

            // increase size of this report, its byte size (with the report ID) must fit in
            // size_type
            auto& report_bit_size = bit_size(rtype, report_params.id);
            const std::uint64_t max_bit_size =
                (std::uint64_t{std::numeric_limits<size_type>::max()} -
                 ((report_params.id != 0) ? sizeof(report::id) : 0U)) *
                8U;
            const std::uint64_t field_bit_size =
                std::uint64_t{report_params.size} * report_params.count;
            rdf::check<rdf::ex_report_invalid_size>(field_bit_size <=
                                                    (max_bit_size - report_bit_size));
            report_bit_size += static_cast<bit_size_type>(field_bit_size);

            // the following are only compile-time checks:
            // verify that the report doesn't cross TLC boundary
            auto& report_tlc_index = tlc_index(rtype, report_params.id);
            if (report_tlc_index == 0)
            {
                // first piece of the report, assign to TLC now
                report_tlc_index = tlc_count;
            }
            else
            {
                rdf::check<rdf::ex_report_crossing_tlc_bounds>(report_tlc_index == tlc_count);
            }

            rdf::check<rdf::ex_delimiter_invalid_main_item>(
                !check_delimiters(main_section) or
                (main_item.value_unsigned() & main::data_field_flag::VARIABLE));

            // usage limits verification
            short_item_buffer usage_min_item{};
            short_item_buffer usage_max_item{};
            bool usage_present = false;
            for (const item_type& item : main_section)
            {
                switch (item.unified_tag())
                {
                case tag::USAGE_MINIMUM:
                    rdf::check<rdf::ex_usage_min_duplicate>(!usage_min_item);
                    usage_min_item = item;
                    break;
                case tag::USAGE_MAXIMUM:
                    rdf::check<rdf::ex_usage_max_duplicate>(!usage_max_item);
                    usage_max_item = item;
                    break;
                case tag::USAGE:
                    usage_present = true;
                    break;
                default:
                    break;
                }
            }
            if (usage_min_item and usage_max_item)
            {
                if ((usage_min_item.data_size() == 4) or (usage_max_item.data_size() == 4))
                {
                    rdf::check<rdf::ex_usage_limits_size_mismatch>(usage_min_item.data_size() ==
                                                                   usage_max_item.data_size());
                }
                auto usage_min = usage_min_item.value_unsigned();
                auto usage_max = usage_max_item.value_unsigned();
                rdf::check<rdf::ex_usage_limits_page_mismatch>((usage_min >> 16) ==
                                                               (usage_max >> 16));
                rdf::check<rdf::ex_usage_limits_crossed>(usage_min <= usage_max);
                usage_present = true;
            }
            else
            {
                rdf::check<rdf::ex_usage_limit_missing>(usage_min_item == usage_max_item);
            }

            if (!usage_present)
            {
                // skip limits verification on padding bits
            }
            else if ((main_item.value_unsigned() &
                      (main::data_field_flag::VARIABLE | main::data_field_flag::BUFFERED_BYTES)) ==
                     main::data_field_flag::VARIABLE)
            {
                // variable fields are two's complement when the minimum is negative,
                // otherwise they are unsigned
                auto logical_limits = get_logical_limits_signed(global_state);
                // 32 bit or larger fields can hold any 32 bit item value
                if ((report_params.size > 0) and (report_params.size < 32))
                {
                    if (logical_limits.min < 0)
                    {
                        const auto half_range =
                            static_cast<std::int64_t>(std::uint64_t{1} << (report_params.size - 1));
                        rdf::check<rdf::ex_logical_min_oob>(logical_limits.min >= -half_range);
                        rdf::check<rdf::ex_logical_max_oob>(logical_limits.max <= (half_range - 1));
                    }
                    else
                    {
                        const auto range =
                            static_cast<std::int64_t>(std::uint64_t{1} << report_params.size);
                        rdf::check<rdf::ex_logical_max_oob>(logical_limits.max <= (range - 1));
                    }
                }

                get_physical_limits(global_state);
            }
            else
            {
                // array and buffered bytes fields are unsigned
                auto logical_limits = get_logical_limits_unsigned(global_state);
                rdf::check<rdf::ex_logical_min_oob>(logical_limits.min <= 1);
                if (report_params.size < 32)
                {
                    const std::uint64_t range = std::uint64_t{1} << report_params.size;
                    rdf::check<rdf::ex_logical_max_oob>(logical_limits.max <= (range - 1));
                }

                get_physical_limits(global_state);
            }

            return control::CONTINUE;
        }

        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index)
        [[nodiscard]] constexpr bit_size_type& bit_size(report::type rt, report::id::type id)
        {
            return bit_sizes_by_type(rt)[id];
        }
        [[nodiscard]] constexpr const bit_size_type& bit_size(report::type rt,
                                                              report::id::type id) const
        {
            return bit_sizes_by_type(rt)[id];
        }
        [[nodiscard]] constexpr std::array<bit_size_type, report::id::max() + 1>&
        bit_sizes_by_type(report::type rt)
        {
            return report_bit_sizes_[static_cast<report::id::type>(rt) - 1];
        }
        [[nodiscard]] constexpr const std::array<bit_size_type, report::id::max() + 1>&
        bit_sizes_by_type(report::type rt) const
        {
            return report_bit_sizes_[static_cast<report::id::type>(rt) - 1];
        }

        [[nodiscard]] constexpr unsigned& tlc_index(report::type rt, report::id::type id)
        {
            return tlc_indexes_by_type(rt)[id];
        }
        [[nodiscard]] constexpr const unsigned& tlc_index(report::type rt,
                                                          report::id::type id) const
        {
            return tlc_indexes_by_type(rt)[id];
        }
        [[nodiscard]] constexpr std::array<unsigned, report::id::max() + 1>&
        tlc_indexes_by_type(report::type rt)
        {
            return report_tlc_indexes_[static_cast<report::id::type>(rt) - 1];
        }
        [[nodiscard]] constexpr const std::array<unsigned, report::id::max() + 1>&
        tlc_indexes_by_type(report::type rt) const
        {
            return report_tlc_indexes_[static_cast<report::id::type>(rt) - 1];
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index)

        std::array<std::array<bit_size_type, report::id::max() + 1>, 3> report_bit_sizes_{};
        std::array<std::array<unsigned, report::id::max() + 1>, 3> report_tlc_indexes_{};
    };

    consteval explicit report_protocol_properties(const parser<>& parsed)
        : report_protocol_properties(
              parsed.max_report_size(report::type::INPUT),
              parsed.max_report_size(report::type::OUTPUT),
              parsed.max_report_size(report::type::FEATURE),
              parsed.report_count(report::type::INPUT), parsed.report_count(report::type::OUTPUT),
              parsed.report_count(report::type::FEATURE), parsed.uses_report_ids())
    {}

    /// @brief Define the report protocol properties by parsing the descriptor in compile-time.
    /// @param desc_view: View of the HID report descriptor
    consteval explicit report_protocol_properties(const descriptor_view_type& desc_view)
        : report_protocol_properties(parser<>(desc_view))
    {}
};

/// @brief This class holds the necessary information about the specific HID report protocol
///        that the device implements. This information is used by the transport layer
///        to establish a proper size data channel between the host and the device.
///        This class can gather all parameters from the HID report descriptor at compile-time,
///        and also performs verification of the descriptor (compiler error when the descriptor is
///        faulty).
struct report_protocol : public report_protocol_properties
{
    descriptor_view_type descriptor;

    /// @brief Define the report protocol manually.
    /// @param desc_view: View of the HID report descriptor
    /// @param args: Arguments for report_protocol_properties constructor
    template <typename... TArgs>
    constexpr explicit report_protocol(const descriptor_view_type& desc_view, TArgs&&... args)
        : report_protocol_properties(std::forward<TArgs>(args)...), descriptor(desc_view)
    {}

    /// @brief Define the report protocol by parsing the descriptor in compile-time.
    /// @param desc_view: View of the HID report descriptor
    consteval explicit report_protocol(const descriptor_view_type& desc_view)
        : report_protocol_properties(desc_view), descriptor(desc_view)
    {}

    /// @brief  This method constructs a @ref hid::report_protocol object from a rvalue
    ///         descriptor, producing a static lvalue of it in the process.
    /// @tparam Data: the descriptor array, acquired e.g. from a @ref hid::rdf::descriptor call
    template <auto Data>
    static consteval auto from_descriptor()
    {
        return report_protocol(descriptor_view_type::from_descriptor<Data>());
    }
};

/// @brief  Create a table that contains all report properties defined by the report descriptor,
///         for correctly sizing and filling GATT HID attributes.
/// @tparam Data: the descriptor array, acquired e.g. from a @ref hid::rdf::descriptor call
/// @return a std::array<hid::report::properties, N> table listing the report properties used by the
///         report descriptor
/// @brief  Checks that a report structure matches its definition in the report descriptor:
///         the descriptor defines a report with the structure's type and ID, and the report's size
///         (including the report ID) equals the structure's size. Use it to keep report structures
///         and report descriptors in sync, e.g.
///         `static_assert(hid::matches<my_input_report>(my_report_descriptor));`
/// @tparam TReport: the report structure, a subclass of @ref hid::report::base
/// @param  desc: the report descriptor, e.g. the result of a @ref hid::rdf::descriptor call
/// @return true if the report structure matches the descriptor
template <report::Data TReport, typename TDescriptor>
consteval bool matches(const TDescriptor& desc)
{
    const report_protocol::parser<> parser{rdf::ce_descriptor_view(desc)};
    return parser.report_size(TReport::selector()) == sizeof(TReport);
}

template <auto Data>
consteval auto make_report_properties_table()
{
    constexpr report_protocol::parser<> parser{rdf::ce_descriptor_view::from_descriptor<Data>()};
    std::array<report::properties, parser.report_count()> table;
    parser.fill_report_properties_table(table);
    return table;
}

} // namespace hid
