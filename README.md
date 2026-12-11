# hid-rp: HID report protocol library

![Build and test](https://github.com/IntergatedCircuits/hid-rp/actions/workflows/cmake-multi-platform.yml/badge.svg)

hid-rp is a header-only C++20 library for the HID report protocol. With it you can:

* **write HID report descriptors as readable C++**, instead of hand-encoded bytes,
* **have the compiler check them**: invalid descriptors, and report structures that don't match their
  descriptor, are compile errors,
* **reuse ready-made applications** (keyboard, mouse, LampArray, ...) or build your own from parts,
* **parse and print descriptors** on the host side, at compile time or at runtime.

```C++
constexpr auto mouse_descriptor = descriptor(
    usage_page<generic_desktop>(),
    usage(generic_desktop::MOUSE),
    collection::application(
        usage(generic_desktop::POINTER),
        collection::physical(
            usage_page<button>(),
            usage_limits<1, 1>(button(1), button(3)),
            logical_limits<1, 1>(0, 1),
            report_count(3),
            report_size(1),
            input::absolute_variable(),
            input::padding(5),
            usage_page<generic_desktop>(),
            usage(generic_desktop::X),
            usage(generic_desktop::Y),
            logical_limits<1, 1>(-127, 127),
            report_count(2),
            report_size(8),
            input::relative_variable()
        )
    )
);
```

`mouse_descriptor` is a `constexpr` byte array computed by the compiler. It's the descriptor you'd
otherwise write by hand, byte by byte (see [Background](#background)); the only difference is that
`input::padding()` encodes the padding as Constant,Array.

## Contents

* [Requirements](#requirements)
* [Adding hid-rp to your project](#adding-hid-rp-to-your-project)
* [Quick start: your first report](#quick-start-your-first-report)
* [Ready-made applications](#ready-made-applications)
* [Library overview](#library-overview)
* [Descriptor validation and error handling](#descriptor-validation-and-error-handling)
* [Host side: parsing and printing descriptors](#host-side-parsing-and-printing-descriptors)
* [Custom usage pages](#custom-usage-pages)
* [Projects using hid-rp](#projects-using-hid-rp)
* [Background](#background)
* [Development](#development)

## Requirements

* A C++20 compiler. GCC and Clang are tested in CI. Printing descriptors (`hid/rdf/formatter.hpp`)
  also needs `std::format`.
* Exceptions are optional: descriptor validation works without them (see
  [error handling](#descriptor-validation-and-error-handling)).
* For building: CMake 3.21+, Python 3 and git. The HID usage tables (`hid/page/*.hpp`) are generated
  at build time from the [hid-usage-tables][hid-usage-tables] project, and the
  [bitfilled][bitfilled] dependency is fetched automatically.

## Adding hid-rp to your project

### CMake

```cmake
include(FetchContent)
FetchContent_Declare(hid-rp
    GIT_REPOSITORY https://github.com/IntergatedCircuits/hid-rp.git
    GIT_TAG        <commit>
)
FetchContent_MakeAvailable(hid-rp)

target_link_libraries(my_app PRIVATE hid-rp)
```

Linking the `hid-rp` target adds the include path and the C++20 requirement. Tests aren't built when
hid-rp isn't the top-level project.

### Zephyr

hid-rp is a Zephyr module. Add it to your `west.yml` (`import` also brings its bitfilled dependency):

```yaml
    - name: hid-rp
      url: https://github.com/IntergatedCircuits/hid-rp
      revision: <commit>
      import: true
```

Enable it in `prj.conf`:

```Kconfig
CONFIG_HID_RP=y
CONFIG_STD_CPP20=y # or higher
```

### MCUXpresso SDK

hid-rp is also an MCUXpresso SDK (west based) module. Enabling `CONFIG_HID_RP` links it to the
application, the same way as for Zephyr.

## Quick start: your first report

A HID device sends and receives *reports*. Each report is described to the host by the *report
descriptor*. With hid-rp you define both side by side: the report as a plain structure, and the
descriptor from typed items. The compiler then checks that they agree.

```C++
#include "hid/page/button.hpp"
#include "hid/page/generic_desktop.hpp"
#include "hid/rdf/descriptor.hpp"
#include "hid/report.hpp"
#include "hid/report_bitset.hpp"
#include "hid/report_protocol.hpp"

using namespace hid::page;
using namespace hid::rdf;

// the data structure of the report: an INPUT report with report ID 1
struct joystick_report : hid::report::base<hid::report::type::INPUT, 1>
{
    hid::report_bitset_range<button(1), button(8)> buttons;
    std::int8_t x{};
    std::int8_t y{};
};

// the report descriptor that describes it to the host
constexpr auto joystick_descriptor = descriptor(
    usage_page<generic_desktop>(),
    usage(generic_desktop::JOYSTICK),
    collection::application(
        report_id(joystick_report::ID),
        usage_page<button>(),
        decltype(joystick_report::buttons)::descriptor<hid::report::type::INPUT>(),
        usage_page<generic_desktop>(),
        usage(generic_desktop::X),
        usage(generic_desktop::Y),
        logical_limits<1, 1>(-127, 127),
        report_size(8),
        report_count(2),
        input::absolute_variable()
    )
);

// checked at compile time: the descriptor is valid, and the structure matches it
constexpr auto joystick_protocol = hid::report_protocol::from_descriptor<joystick_descriptor>();
static_assert(hid::matches<joystick_report>(joystick_descriptor));
```

Using the report at runtime:

```C++
joystick_report report;              // the report ID is already set
report.buttons.set(button(1));
report.x = -10;
my_transport_send(report.data(), sizeof(report));   // 4 bytes: ID, buttons, x, y
```

`joystick_protocol` holds what the transport layer needs: the maximum size of each report type, the
number of reports, and whether report IDs are used (`max_input_size`, `uses_report_ids()`, ...).
For BLE HID over GATT, `hid::make_report_properties_table<joystick_descriptor>()` lists every report's
type, ID and size.

## Ready-made applications

The [hid-rp/hid/app](hid-rp/hid/app) folder has complete definitions (descriptor and report structures)
for common devices:

| Header | Namespace | Contents |
|---|---|---|
| [keyboard.hpp](hid-rp/hid/app/keyboard.hpp) | `hid::app::keyboard` | keys input report (boot protocol compatible), LED output report, keyboard backlight |
| [mouse.hpp](hid-rp/hid/app/mouse.hpp) | `hid::app::mouse` | pointer report (boot protocol compatible), high-resolution scrolling |
| [gamepad.hpp](hid-rp/hid/app/gamepad.hpp) | `hid::app::gamepad` | descriptor parts: joysticks, triggers, D-pad |
| [lamparray.hpp](hid-rp/hid/app/lamparray.hpp) | `hid::app::lamparray` | LampArray reports (e.g. Windows Dynamic Lighting) |
| [call_state_control.hpp](hid-rp/hid/app/call_state_control.hpp) | `hid::app::call_state_control` | call mute button and indicators |
| [opaque.hpp](hid-rp/hid/app/opaque.hpp) | `hid::app::opaque` | raw byte reports, e.g. for vendor-defined protocols |

They take an optional report ID template parameter, so they can be used alone or combined into one
descriptor with multiple top-level collections:

```C++
#include "hid/app/keyboard.hpp"
#include "hid/app/mouse.hpp"

constexpr auto composite_descriptor = hid::rdf::descriptor(
    hid::app::keyboard::app_report_descriptor<1>(),
    hid::app::mouse::app_report_descriptor<2>()
);
static_assert(hid::matches<hid::app::keyboard::keys_input_report<1>>(composite_descriptor));
static_assert(hid::matches<hid::app::mouse::pointer_report<2>>(composite_descriptor));

hid::app::keyboard::keys_input_report<1> keys;
keys.set_key_state(hid::page::keyboard_keypad::KEYBOARD_A, true);
```

## Library overview

| Namespace / header | Purpose |
|---|---|
| `hid::rdf`, [hid/rdf/descriptor.hpp](hid-rp/hid/rdf/descriptor.hpp) | Descriptor items: global items (`usage_page`, `logical_limits`, `report_size`, `report_id`, units, ...), local items (`usage`, `usage_limits`, `delimited`, ...), main items (`collection::*`, `input::*`, `output::*`, `feature::*`) |
| `hid::page`, [hid/page/](hid-rp/hid/page) | Usage tables: one header per usage page, generated from the HID Usage Tables specification |
| `hid::report`, [hid/report.hpp](hid-rp/hid/report.hpp) | Report types, IDs, selectors, and `report::base` for report structures |
| [hid/report_bitset.hpp](hid-rp/hid/report_bitset.hpp), [hid/report_array.hpp](hid-rp/hid/report_array.hpp), [hid/counted_buffer.hpp](hid-rp/hid/counted_buffer.hpp) | Report fields that also generate their own descriptor part: bit fields of usages, usage arrays, variable length data |
| [hid/report_protocol.hpp](hid-rp/hid/report_protocol.hpp) | Descriptor validation, report sizes and counts, `matches`, `make_report_properties_table` |
| [hid/rdf/parser.hpp](hid-rp/hid/rdf/parser.hpp), [hid/rdf/descriptor_view.hpp](hid-rp/hid/rdf/descriptor_view.hpp) | Iterating and parsing descriptors, base class for custom parsers |
| [hid/rdf/formatter.hpp](hid-rp/hid/rdf/formatter.hpp) | Printing descriptors and usages with `std::format` |

Some descriptor building tips:

* Items that take a value have an optional data size template parameter, e.g. `logical_limits<1, 2>(0, 255)`.
  A value that doesn't fit is a compile error.
* `input::padding(bits)` and `input::byte_padding<bits_so_far>()` add constant padding fields.
* `push_globals()` and `pop_globals()` scope global items (e.g. a unit) to a part of the descriptor.
* Descriptor parts are just `constexpr` functions returning byte arrays, so you can parameterize and
  combine them freely.

## Descriptor validation and error handling

`hid::report_protocol` (and `hid::matches`) parse the descriptor at compile time, and reject common
errors: missing or invalid global items, logical limits that don't fit the report size, unbalanced
collections, inconsistent report ID use, reports crossing top-level collections, and more.
An error stops the compilation, and the diagnostic names the problem:

```
note: non-constexpr function 'constant_evaluation_failed<hid::rdf::ex_logical_min_oob>' cannot be used in a constant expression
```

(here: a 4-bit report size for logical limits -127..127). The exception types are listed in
[hid/rdf/exception.hpp](hid-rp/hid/rdf/exception.hpp).

To check an existing descriptor, paste its bytes into
[test/imported_descriptor.cpp](test/imported_descriptor.cpp) and build the tests.

At runtime (e.g. parsing a descriptor received from a device), a failed check throws the exception when
exceptions are enabled. Without exceptions it uses `assert()`. To handle failures differently, define
`HID_RP_RUNTIME_FAILURE(exception, location)` before including any hid-rp header; it receives the
exception object and the `std::source_location` of the failed check.

## Host side: parsing and printing descriptors

```C++
#include "hid/rdf/formatter.hpp"

void print_descriptor(std::span<const std::uint8_t> raw)
{
    const hid::rdf::descriptor_view view(raw.data(), raw.size());
    std::cout << std::format("{}", view);
    std::cout << std::format("application: {:p}\n", hid::rdf::get_application_usage_id(view));
}
```

prints the descriptor with all usage names resolved:

```
Usage Page(Generic Desktop)
Usage(Joystick)
Collection(Application)
    Report ID(1)
    Usage Page(Button)
    Report Size(1)
    Report Count(8)
    Logical Minimum(0)
    Logical Maximum(1)
    Usage Minimum(Button 1)
    Usage Maximum(Button 8)
    Input(Data,Variable,Absolute)
    ...
End Collection()
application: Generic Desktop / Joystick
```

The format spec sets the indentation width, e.g. `"{:2}"`.

The [hid-rd-reader](hid-rd-reader) tool does the same from the command line, e.g. on Linux:

```sh
hid-rd-reader /sys/class/hidraw/hidraw0/device/report_descriptor
```

For custom parsing logic, derive from `hid::rdf::parser` and override its `parse_collection_begin()`,
`parse_collection_end()` and `parse_report_data_field()` hooks.

## Custom usage pages

Vendor-defined (or not yet generated) usage pages are defined as an enum, and a `get_info()`
specialization that gives the page ID:

```C++
namespace hid::page
{
enum class my_vendor_page : std::uint8_t;
template <>
constexpr inline auto get_info<my_vendor_page>()
{
    return info(0xff01, 0x0003, "My vendor page");
}
enum class my_vendor_page : std::uint8_t
{
    MY_APPLICATION = 0x01,
    IN_DATA = 0x02,
    OUT_DATA = 0x03,
};
} // namespace hid::page
```

Its usages then work like any other, e.g. with `hid::app::opaque`:

```C++
using in_data_report = hid::app::opaque::report<32, hid::report::type::INPUT>;
constexpr auto vendor_descriptor = hid::rdf::descriptor(
    hid::rdf::usage_extended(hid::page::my_vendor_page::MY_APPLICATION),
    hid::rdf::collection::application(
        hid::app::opaque::report_descriptor<in_data_report>(hid::page::my_vendor_page::IN_DATA)
    )
);
```

## Projects using hid-rp

* [c2usb][c2usb]: USB and BLE HID device stack, with example applications on Zephyr RTOS and other platforms.
* [stm32-i2c-hid][stm32-i2c-hid]: HID over I2C device demonstration on a generic STM32 devkit, tested with
  a Raspberry Pi as host.

## Background

A HID device explains the layout of its reports to the host with the report descriptor, a compact
binary format defined in the [USB HID class specification][USB-HID] (a more practical introduction:
[understanding HID report descriptors][understanding-hid-rdf]). Its items are 1 to 5 bytes long,
depending on their value, so descriptors are traditionally written as raw bytes with comments:

```C++
const unsigned char mouse_report_desc[] = {
    0x05, 0x01,    // USAGE_PAGE (Generic Desktop)
    0x09, 0x02,    // USAGE (Mouse)
    0xa1, 0x01,    // COLLECTION (Application)
    0x09, 0x01,    //   USAGE (Pointer)
    0xa1, 0x00,    //   COLLECTION (Physical)
    0x05, 0x09,    //     USAGE_PAGE (Buttons)
    0x19, 0x01,    //     USAGE_MINIMUM (Button 1)
    0x29, 0x03,    //     USAGE_MAXIMUM (Button 3)
    ...
    0xc0,          //   END_COLLECTION
    0xc0           // END_COLLECTION
};
```

This is error-prone: item sizes, collection nesting and report sizes are all maintained by hand, and
nothing checks that the descriptor matches the code that fills the reports. hid-rp uses C++ `constexpr`
evaluation to compute the bytes, keep collections balanced, validate the descriptor and check it
against the report structures, all at compile time, at no runtime cost.

## Development

Building and running the tests:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

Clang builds also run clang-tidy when it's installed (`-DHID_RP_REQUIRE_CLANG_TIDY=ON` makes it
mandatory, as in CI), including a `misc-include-cleaner` check of each header.

## License

[Mozilla Public License 2.0](LICENSE)

[USB-HID]: https://www.usb.org/sites/default/files/hid1_11.pdf
[understanding-hid-rdf]: https://who-t.blogspot.com/2018/12/understanding-hid-report-descriptors.html
[hid-usage-tables]: https://github.com/IntergatedCircuits/hid-usage-tables
[bitfilled]: https://github.com/IntergatedCircuits/bitfilled
[stm32-i2c-hid]: https://github.com/benedekkupper/stm32-i2c-hid
[c2usb]: https://github.com/IntergatedCircuits/c2usb
