#include "hid/report_bitset.hpp"
#include "hid/page/consumer.hpp"
#include "hid/page/leds.hpp"
#include "test_framework.hpp"

using namespace hid::page;

SUITE(report_bitset)
{
    using volume_bitset =
        hid::report_bitset<consumer::VOLUME_INCREMENT, consumer::VOLUME_DECREMENT, consumer::MUTE>;

    TEST_CASE("size and membership")
    {
        static_assert(volume_bitset::size() == 3);
        static_assert(volume_bitset::is_same_usage_page());
        static_assert(sizeof(volume_bitset) == 1);

        volume_bitset volume;
        CHECK(volume.contains(consumer::VOLUME_INCREMENT));
        CHECK(volume.contains(consumer::VOLUME_DECREMENT));
        CHECK(volume.contains(consumer::MUTE));
        CHECK(not volume.contains(consumer::VOLUME));
    };

    TEST_CASE("runtime set/test/reset/flip")
    {
        volume_bitset volume;
        CHECK(not volume.test(consumer::MUTE));
        CHECK(volume.set(consumer::MUTE, true));
        CHECK(volume.test(consumer::MUTE));
        CHECK(not volume.test(consumer::VOLUME_INCREMENT));
        CHECK(not volume.set(consumer::VOLUME, true));

        CHECK(volume.flip(consumer::VOLUME_INCREMENT));
        CHECK(volume.test(consumer::VOLUME_INCREMENT));
        CHECK(volume.flip(consumer::VOLUME_INCREMENT));
        CHECK(not volume.test(consumer::VOLUME_INCREMENT));

        CHECK(volume.reset(consumer::MUTE));
        CHECK(not volume.test(consumer::MUTE));

        volume.set(consumer::VOLUME_DECREMENT, true);
        CHECK(volume.test(consumer::VOLUME_DECREMENT));
        volume.reset();
        CHECK(not volume.test(consumer::VOLUME_DECREMENT));
    };

    TEST_CASE("testing usages outside the set")
    {
        // a multiple of 8 bits, so an out of range index would read past the storage
        using leds8 =
            hid::report_bitset<leds::NUM_LOCK, leds::CAPS_LOCK, leds::SCROLL_LOCK, leds::COMPOSE,
                               leds::KANA, leds::POWER, leds::SHIFT, leds::DO_NOT_DISTURB>;
        static_assert(sizeof(leds8) == 1);
        static_assert(not leds8().test(leds::MUTE));
        leds8 all;
        all.set<leds::NUM_LOCK>();
        CHECK(not all.test(leds::MUTE));
        CHECK(not volume_bitset().test(consumer::VOLUME));

        using leds_range = hid::report_bitset_range<leds::NUM_LOCK, leds::KANA>;
        static_assert(not leds_range().test(leds::MUTE));
        CHECK(not leds_range().test(leds::MUTE));
    };

    TEST_CASE("compile-time usage API")
    {
        volume_bitset volume;
        CHECK(not volume.test<consumer::VOLUME_INCREMENT>());
        volume.set<consumer::VOLUME_INCREMENT>();
        CHECK(volume.test<consumer::VOLUME_INCREMENT>());
        volume.flip<consumer::MUTE>();
        CHECK(volume.test<consumer::MUTE>());
        volume.reset<consumer::VOLUME_INCREMENT>();
        CHECK(not volume.test<consumer::VOLUME_INCREMENT>());
    };

    TEST_CASE("equality")
    {
        volume_bitset a;
        volume_bitset b;
        CHECK(a == b);
        a.set(consumer::MUTE, true);
        CHECK(a != b);
        b.set(consumer::MUTE, true);
        CHECK(a == b);
    };

    TEST_CASE("mixed usage pages")
    {
        // keys don't need to share a usage page or enumeration type
        using mixed_bitset = hid::report_bitset<consumer::MUTE, leds::NUM_LOCK, leds::CAPS_LOCK>;
        static_assert(mixed_bitset::size() == 3);
        static_assert(not mixed_bitset::is_same_usage_page());

        [[maybe_unused]] constexpr auto same_usage_descriptor =
            volume_bitset::descriptor<hid::report::type::INPUT>();
        [[maybe_unused]] constexpr auto mixed_usage_descriptor =
            mixed_bitset::descriptor<hid::report::type::INPUT>();

        mixed_bitset mixed;
        CHECK(mixed.contains(consumer::MUTE));
        CHECK(mixed.contains(leds::NUM_LOCK));
        CHECK(not mixed.contains(leds::SCROLL_LOCK));

        CHECK(mixed.set(consumer::MUTE, true));
        CHECK(mixed.set(leds::CAPS_LOCK, true));
        CHECK(mixed.test(consumer::MUTE));
        CHECK(not mixed.test(leds::NUM_LOCK));
        CHECK(mixed.test(leds::CAPS_LOCK));
    };
};
