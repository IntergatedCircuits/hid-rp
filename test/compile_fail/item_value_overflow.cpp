// Must fail to compile: the value doesn't fit in the item's 1 byte data size.
#include "hid/rdf/descriptor.hpp"

constexpr auto item = hid::rdf::report_count(300);

int main()
{
    return item[1];
}
