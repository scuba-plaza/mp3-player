#include <unity.h>

#include <lvgl.h>
#include <src/misc/lv_text_ap.h>

#include <array>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "ui/text_font.hpp"
#include "ui/theme.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

struct Range {
    char32_t first;
    char32_t last;
};

constexpr std::array<Range, 9> card_text{{
    {0x20, 0x7E},
    {0xA1, 0xAC},
    {0xAE, 0x17F},
    {0x60C, 0x60C},
    {0x61B, 0x61B},
    {0x61F, 0x61F},
    {0x621, 0x63A},
    {0x640, 0x64A},
    {0x660, 0x669},
}};

constexpr std::array<char32_t, 2> interface_text{U'\u2026', U'\u2212'};

struct Font {
    const char* name;
    const lv_font_t* font;
};

const std::array<Font, 12> fonts{{
    {"plex_12", &plex_12},
    {"plex_13", &plex_13},
    {"plex_14", &plex_14},
    {"plex_16_medium", &plex_16_medium},
    {"plex_17_medium", &plex_17_medium},
    {"plex_18_semibold", &plex_18_semibold},
    {"plex_18_bold", &plex_18_bold},
    {"plex_20_medium", &plex_20_medium},
    {"plex_20_bold", &plex_20_bold},
    {"plex_22_bold", &plex_22_bold},
    {"plex_28_bold", &plex_28_bold},
    {"plex_32_bold", &plex_32_bold},
}};

bool in_card_text(char32_t c)
{
    for (const Range& range : card_text) {
        if (c >= range.first && c <= range.last) {
            return true;
        }
    }
    return false;
}

std::string utf8(char32_t c)
{
    std::string out;
    if (c < 0x80) {
        out += static_cast<char>(c);
    }
    else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
    else {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
    return out;
}

std::vector<char32_t> code_points(const std::string& text)
{
    std::vector<char32_t> out;
    for (std::size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i]);
        const std::size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        char32_t c = length == 1 ? lead : lead & (0x7F >> length);
        for (std::size_t k = 1; k < length; ++k) {
            c = (c << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        }
        out.push_back(c);
        i += length;
    }
    return out;
}

std::string shaped(const std::string& text)
{
    std::vector<char> out(text.size() * 2 + 8, '\0');
    lv_text_ap_proc(text.c_str(), out.data());
    return out.data();
}

void assert_drawn(const std::string& text, const std::string& source)
{
    for (const auto& [name, plain] : fonts) {
        const lv_font_t* font = &ui::text_font(*plain, source);
        for (const char32_t c : code_points(text)) {
            lv_font_glyph_dsc_t glyph{};
            if (!lv_font_get_glyph_dsc(font, &glyph, c, 0)) {
                const std::string message = std::format("U+{:04X} from \"{}\" has no glyph in {}", static_cast<std::uint32_t>(c), source, name);
                TEST_FAIL_MESSAGE(message.c_str());
            }
            const std::int32_t top = (font->line_height - font->base_line) - glyph.box_h - glyph.ofs_y;
            if (top < -(font->line_height / 4) || top + glyph.box_h > font->line_height) {
                const std::string message = std::format("U+{:04X} from \"{}\" reaches outside the {} px line of {} ({} to {})", static_cast<std::uint32_t>(c), source, font->line_height, name, top, top + glyph.box_h);
                TEST_FAIL_MESSAGE(message.c_str());
            }
        }
    }
}

void every_character_a_card_may_hold_has_a_glyph_in_every_font()
{
    for (char32_t c = 0x20; c <= 0x6FF; ++c) {
        if (in_card_text(c)) {
            assert_drawn(utf8(c), utf8(c));
        }
    }
}

void the_characters_the_interface_writes_have_a_glyph_in_every_font()
{
    for (const char32_t c : interface_text) {
        assert_drawn(utf8(c), utf8(c));
    }
}

void every_shaped_form_of_an_arabic_letter_has_a_glyph_in_every_font()
{
    for (char32_t c = 0x621; c <= 0x64A; ++c) {
        if (!in_card_text(c)) {
            continue;
        }
        const std::string letter = utf8(c);
        const std::string tatweel = utf8(0x640);
        for (const std::string& word : {letter, letter + letter + letter, tatweel + letter + tatweel, utf8(0x644) + letter, letter + " " + letter}) {
            assert_drawn(shaped(word), word);
        }
    }
}

void lam_alef_has_a_glyph_in_every_font()
{
    for (const char32_t alef : {0x622, 0x623, 0x625, 0x627}) {
        const std::string word = utf8(0x628) + utf8(0x644) + utf8(alef);
        assert_drawn(shaped(word), word);
        assert_drawn(shaped(utf8(0x644) + utf8(alef)), word);
    }
}

void plain_text_keeps_the_designed_line_and_letters_with_marks_get_room_below_it()
{
    TEST_ASSERT_EQUAL_PTR(&plex_16_medium, &ui::text_font(plex_16_medium, "Night Train"));
    TEST_ASSERT_EQUAL_PTR(&plex_16_medium, &ui::text_font(plex_16_medium, "Connecting\xE2\x80\xA6"));
    TEST_ASSERT_EQUAL_PTR(&plex_16_medium_tall, &ui::text_font(plex_16_medium, "\xC3\x89xta"));
    TEST_ASSERT_EQUAL_PTR(&plex_16_medium_tall, &ui::text_font(plex_16_medium, "Live \xD8\xAF\xD8\xA7\xD9\x88\xD8\xAF"));
    TEST_ASSERT_EQUAL_INT32(plex_22_bold_tall.line_height + plex_22_bold.line_height, ui::text_height(plex_22_bold, "\xD8\xAF\xD8\xA7\xD9\x88\xD8\xAF", 2));
    TEST_ASSERT_EQUAL_INT32(2 * plex_22_bold.line_height, ui::text_height(plex_22_bold, "Night Train", 2));
}

void letters_with_marks_sit_on_the_designed_baseline()
{
    for (const auto& [name, plain] : fonts) {
        const lv_font_t& tall = ui::text_font(*plain, "\xC3\x89");
        if (std::string(name) == "plex_12") {
            TEST_ASSERT_INT32_WITHIN_MESSAGE(1, plain->line_height - plain->base_line, tall.line_height - tall.base_line, name);
        }
        else {
            TEST_ASSERT_EQUAL_INT32_MESSAGE(plain->line_height - plain->base_line, tall.line_height - tall.base_line, name);
        }
    }
}

}

int main()
{
    lv_init();
    UNITY_BEGIN();
    RUN_TEST(every_character_a_card_may_hold_has_a_glyph_in_every_font);
    RUN_TEST(the_characters_the_interface_writes_have_a_glyph_in_every_font);
    RUN_TEST(every_shaped_form_of_an_arabic_letter_has_a_glyph_in_every_font);
    RUN_TEST(lam_alef_has_a_glyph_in_every_font);
    RUN_TEST(plain_text_keeps_the_designed_line_and_letters_with_marks_get_room_below_it);
    RUN_TEST(letters_with_marks_sit_on_the_designed_baseline);
    return UNITY_END();
}
