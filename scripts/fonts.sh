#!/usr/bin/env bash
set -euo pipefail

out="$(dirname "$0")/../src/ui/fonts"
latin="0x20-0x7E,0xA0-0x17F,0x2026,0x2212"
arabic="0x60C,0x61B,0x61F,0x621-0x63A,0x640-0x64A,0x660-0x669,0xFE70-0xFE74,0xFE76-0xFEFC"

glyphs() {
    sed -n 's/.*\.box_h = \(-\?[0-9]*\), .*\.ofs_y = \(-\?[0-9]*\)}.*/\1 \2/p' "$1"
}

extents() {
    awk '{ if ($1 + $2 > above) above = $1 + $2; if (-$2 > below) below = -$2 } END { print above + 0, below + 0 }'
}

plain_extents() {
    local count
    count=$(glyphs "$1" | wc -l)
    glyphs "$1" | awk -v count="$count" 'NR >= 2 && NR <= 96 || NR > count - 2' | extents
}

line_box() {
    sed -i "0,/^    \.line_height = [0-9]*,/s//    .line_height = $(( $2 + $3 )),/; 0,/^    \.base_line = [0-9]*,/s//    .base_line = $3,/" "$1"
}

tall_font() {
    local file=$1 name=$2 fallback=$3 above below reach_above reach_below tall_above tall_below fields
    read -r above below < <(plain_extents "$file")
    read -r reach_above reach_below < <(cat <(glyphs "$file") <(glyphs "$fallback") | extents)
    line_box "$file" "$above" "$below"
    tall_above=$above
    tall_below=$(( reach_below > below ? reach_below : below ))
    while (( reach_above - tall_above > (tall_above + tall_below) / 4 )); do
        tall_above=$(( tall_above + 1 ))
    done
    fields=$(awk -v name="$name" '
        $0 == "lv_font_t " name " = {" { copy = 1; next }
        copy && !started && $0 == "#endif" { started = 1; next }
        copy && started { print }
        copy && started && $0 == "};" { exit }
    ' "$file" |
        sed "s/^    \.line_height = [0-9]*,/    .line_height = $(( tall_above + tall_below )),/; s/^    \.base_line = [0-9]*,/    .base_line = $tall_below,/")
    sed -i '$d' "$file"
    printf '\nconst lv_font_t %s_tall = {\n%s\n#endif\n' "$name" "$fields" >> "$file"
}

convert() {
    local name=$1 file=$2 size=$3 range=$4 fallback=$5
    lv_font_conv --format lvgl --bpp 4 --no-compress --size "$size" \
        --font "$IBM_PLEX/$file" --range "$range" \
        --lv-include lvgl.h --lv-font-name "$name" -o "$out/$name.raw.c"
    gcc -fpreprocessed -dD -E -P "$out/$name.raw.c" > "$out/$name.c"
    rm "$out/$name.raw.c"
    if [ -n "$fallback" ]; then
        sed -i "s/^    .fallback = NULL,$/    .fallback = \&$fallback,/" "$out/$name.c"
        sed -i "0,/^const lv_font_t $name = {/s//extern const lv_font_t $fallback;\n\nconst lv_font_t $name = {/" "$out/$name.c"
        tall_font "$out/$name.c" "$name" "$out/$fallback.c"
    fi
}

arabic_font() {
    convert "$1" "IBMPlexSansArabic-$2.ttf" "$3" "$arabic" ""
}

latin_font() {
    convert "$1" "IBMPlexSans-$2.ttf" "$3" "$latin" "$4"
}

arabic_font plex_ar_15 Regular 15
arabic_font plex_ar_17_medium Medium 17
arabic_font plex_ar_17_semibold SemiBold 17
arabic_font plex_ar_18_bold Bold 18
arabic_font plex_ar_20_medium Medium 20
arabic_font plex_ar_20_bold Bold 20
arabic_font plex_ar_22_bold Bold 22
arabic_font plex_ar_28_bold Bold 28
arabic_font plex_ar_32_bold Bold 32

latin_font plex_12 Regular 12 plex_ar_15
latin_font plex_13 Regular 13 plex_ar_15
latin_font plex_14 Regular 14 plex_ar_15
latin_font plex_16_medium Medium 16 plex_ar_17_medium
latin_font plex_17_medium Medium 17 plex_ar_17_medium
latin_font plex_18_semibold SemiBold 18 plex_ar_17_semibold
latin_font plex_18_bold Bold 18 plex_ar_18_bold
latin_font plex_20_medium Medium 20 plex_ar_20_medium
latin_font plex_20_bold Bold 20 plex_ar_20_bold
latin_font plex_22_bold Bold 22 plex_ar_22_bold
latin_font plex_28_bold Bold 28 plex_ar_28_bold
latin_font plex_32_bold Bold 32 plex_ar_32_bold
