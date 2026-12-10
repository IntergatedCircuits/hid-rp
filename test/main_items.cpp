#include "hid/rdf/descriptor.hpp"
#include "test_framework.hpp"

using namespace hid::rdf;

SUITE(main_items_)
{
    TEST_CASE("data field flags")
    {
        // Input (Data,Var,Abs,Wrap,Null State)
        constexpr auto item =
            input::absolute_variable(input::flags::WRAP | input::flags::NULL_STATE);
        static_assert(item.size() == 2);
        static_assert(item[0] == 0x81);
        static_assert(item[1] == 0x4a);
        CHECK(item[1] == 0x4a);

        constexpr auto flags =
            feature::flags::NONLINEAR | feature::flags::NO_PREFERRED | feature::flags::VOLATILE;
        static_assert(feature::relative_variable(flags)[1] == 0xb6);
    };
};
