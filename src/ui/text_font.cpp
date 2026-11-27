#include "ui/text_font.hpp"

#include <array>
#include <utility>

#include "ui/theme.hpp"

namespace ui {
namespace {

const std::array<std::pair<const lv_font_t*, const lv_font_t*>, 12> tall_fonts{{
    {&plex_12, &plex_12_tall},
    {&plex_13, &plex_13_tall},
    {&plex_14, &plex_14_tall},
    {&plex_16_medium, &plex_16_medium_tall},
    {&plex_17_medium, &plex_17_medium_tall},
    {&plex_18_semibold, &plex_18_semibold_tall},
    {&plex_18_bold, &plex_18_bold_tall},
    {&plex_20_medium, &plex_20_medium_tall},
    {&plex_20_bold, &plex_20_bold_tall},
    {&plex_22_bold, &plex_22_bold_tall},
    {&plex_28_bold, &plex_28_bold_tall},
    {&plex_32_bold, &plex_32_bold_tall},
}};

bool has_two_byte_character(std::string_view text)
{
    for (const char byte : text) {
        const auto lead = static_cast<unsigned char>(byte);
        if (lead >= 0xC2 && lead <= 0xDF) {
            return true;
        }
    }
    return false;
}

}

const lv_font_t& text_font(const lv_font_t& font, std::string_view text)
{
    if (!has_two_byte_character(text)) {
        return font;
    }
    for (const auto& [plain, tall] : tall_fonts) {
        if (plain == &font) {
            return *tall;
        }
    }
    return font;
}

std::int32_t text_height(const lv_font_t& font, std::string_view text, std::int32_t lines)
{
    return text_font(font, text).line_height + (lines - 1) * font.line_height;
}

}
