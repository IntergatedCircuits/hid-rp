// Must fail to compile: the descriptor validation has to stay active at compile time
// when exceptions are disabled and NDEBUG is defined (see CMakeLists.txt).
#include "hid/page/generic_desktop.hpp"
#include "hid/rdf/descriptor.hpp"
#include "hid/report_protocol.hpp"

using namespace hid::rdf;
using namespace hid::page;

// logical minimum is greater than the logical maximum
constexpr auto desc = descriptor(
    usage_page<generic_desktop>(), usage(generic_desktop::MOUSE),
    collection::application(usage(generic_desktop::X), logical_limits<1, 1>(5, 1), report_size(8),
                            report_count(1), input::absolute_variable()));
constexpr auto rp = hid::report_protocol::from_descriptor<desc>();

int main()
{
    return rp.max_input_size;
}
