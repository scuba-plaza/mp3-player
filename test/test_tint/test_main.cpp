#include <unity.h>

#include <array>
#include <cmath>

#include "core/tint.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Color;
using core::palette::ground;
using core::palette::ink;

void assert_ratio(double expected, double actual)
{
    TEST_ASSERT_EQUAL_INT(std::lround(expected * 10), std::lround(actual * 10));
}

void assert_color(Color expected, Color actual)
{
    TEST_ASSERT_INT_WITHIN(1, expected.r, actual.r);
    TEST_ASSERT_INT_WITHIN(1, expected.g, actual.g);
    TEST_ASSERT_INT_WITHIN(1, expected.b, actual.b);
}

void fixed_colours_have_the_contrast_printed_on_the_board()
{
    assert_ratio(16.0, core::contrast(ink, ground));
    assert_ratio(7.6, core::contrast(core::palette::secondary, ground));
    assert_ratio(3.0, core::contrast(core::palette::inactive, ground));
}

struct TintRow {
    Color tint;
    Color surface;
    Color now_playing;
    double text_on_tint;
    double secondary_on_tinted;
};

void every_tint_on_the_board_mixes_and_passes_as_printed()
{
    const std::array rows{
        TintRow{core::hex(0xF0564D), core::hex(0x3E211F), core::hex(0x311D1B), 5.5, 6.6},
        TintRow{core::hex(0xE8705F), core::hex(0x3D2622), core::hex(0x30211E), 6.2, 6.5},
        TintRow{core::hex(0x9DB4D1), core::hex(0x2E3439), core::hex(0x252A2E), 8.9, 6.0},
        TintRow{core::hex(0xE1BE63), core::hex(0x3B3623), core::hex(0x2F2C1E), 10.5, 5.8},
        TintRow{core::hex(0xE8A0A8), core::hex(0x3D3031), core::hex(0x302828), 9.0, 6.0},
        TintRow{core::hex(0xEBCB92), core::hex(0x3D392C), core::hex(0x302E25), 12.1, 5.6},
        TintRow{core::palette::neutral, core::hex(0x3E403E), core::hex(0x313331), 16.3, 5.2},
    };
    for (const TintRow& row : rows) {
        const core::Tinted tinted = core::tinted(row.tint);
        assert_color(row.surface, tinted.surface);
        assert_color(row.now_playing, tinted.now_playing);
        assert_ratio(row.text_on_tint, core::contrast(core::palette::on_tint, row.tint));
        assert_ratio(row.secondary_on_tinted, core::contrast(tinted.secondary, tinted.surface));
    }
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(fixed_colours_have_the_contrast_printed_on_the_board);
    RUN_TEST(every_tint_on_the_board_mixes_and_passes_as_printed);
    return UNITY_END();
}
