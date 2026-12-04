#!/usr/bin/env bash
# Regenerate the screen fonts (SPEC §5, PLAN 2.2).
#
# Run inside zmk-config's `nix develop`: it provides lv_font_conv and sets
# TERM_SCREEN_MESLO_DIR to MesloLGS Nerd Font, both pinned by its flake.lock,
# so re-running reproduces the committed files byte for byte.
set -euo pipefail

: "${TERM_SCREEN_MESLO_DIR:?run inside zmk-config nix develop (sets TERM_SCREEN_MESLO_DIR)}"
command -v lv_font_conv >/dev/null || { echo "lv_font_conv not found: run inside zmk-config nix develop" >&2; exit 1; }

out="$(cd "$(dirname "$0")/.." && pwd)/boards/shields/term_screen/src/fonts"
regular=MesloLGSNerdFontMono-Regular.ttf
bold=MesloLGSNerdFontMono-Bold.ttf

ascii=0x20-0x7E
prompt=0x276F,0x2588,0xB7,0x2026 # ❯ █ · …
bar=0x2502                # │
lock=0xF023               # nf-fa-lock

# gen <name> <size> <font file> <lv_font_conv glyph options...>
gen() {
    local name=$1 size=$2 font=$3
    shift 3
    # Run from the font directory so the "Opts:" header names the file only,
    # not the nix store path.
    (cd "$TERM_SCREEN_MESLO_DIR" &&
        lv_font_conv --bpp 4 --size "$size" --no-compress --format lvgl \
            --lv-include lvgl.h --lv-font-name "$name" \
            --font "$font" "$@" -o "$out/$name.c")
    # Keep the header machine-independent: drop the output directory.
    sed -i "s| -o $out/| -o |" "$out/$name.c"
    echo "wrote $out/$name.c"
}

gen meslo_14 14 "$regular" --range "$ascii,$prompt"
gen meslo_12 12 "$regular" --range "$ascii,$bar,$lock"
gen meslo_40 40 "$regular" --range "0x41-0x5A,0x30-0x39,$lock"
gen meslo_26 26 "$regular" --range "0x41-0x5A,0x61-0x7A,0x30" --symbols " []#-"
gen meslo_bold_18 18 "$bold" --symbols "belsu0123456789"
