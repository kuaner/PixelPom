"""Generate 4-bit anti-aliased LVGL v8 C fonts for PixelPom's native LVGL UI.

Usage:
    python3 tools/gen_lvgl_fonts.py
    ~/.platformio/penv/bin/uv run --with pillow python3 tools/gen_lvgl_fonts.py
"""

from __future__ import annotations

import argparse
import re
from pathlib import Path
from typing import Iterable

from PIL import Image, ImageDraw, ImageFont

BASE = Path(__file__).resolve().parents[1]
SRC = BASE / "src"

CJK_CANDIDATES = [
    "/System/Library/Fonts/PingFang.ttc",
    "/System/Library/Fonts/STHeiti Medium.ttc",
    "/System/Library/Fonts/STHeiti Light.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Medium.ttc",
    "/usr/share/fonts/truetype/noto/NotoSansSC-Medium.otf",
    "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
]

CLOCK_CANDIDATES = [
    "/System/Library/Fonts/SFNSRounded.ttf",
    "/System/Library/Fonts/Avenir Next.ttc",
    "/System/Library/Fonts/HelveticaNeue.ttc",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
]


def pick_font(override: str | None, candidates: list[str], label: str) -> Path:
    if override:
        p = Path(override)
        if not p.is_file():
            raise FileNotFoundError(f"{label} font not found: {p}")
        return p
    for path_str in candidates:
        p = Path(path_str)
        if p.is_file():
            return p
    raise FileNotFoundError(f"Could not locate a suitable {label} font; pass --{label}-font")


def collect_text_chars(files: Iterable[Path]) -> list[int]:
    chars: set[int] = set(range(0x20, 0x7F))
    # Common Chinese/English punctuation & digits always included
    extra = "0123456789:.-/%°·，。！？：；（）—、年月日周时分秒"
    for ch in extra:
        chars.add(ord(ch))
    string_re = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
    for path in files:
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        for match in string_re.finditer(text):
            raw = match.group(1)
            # Skip LVGL UTF-8 symbol escapes (\xef\x80...) and printf format tokens
            cleaned = re.sub(r"\\x[0-9a-fA-F]{2}|\\.", "", raw)
            for ch in cleaned:
                cp = ord(ch)
                # Exclude Private Use Area (FontAwesome / LVGL symbols come from fallback)
                if 0x20 <= cp < 0xE000 or (0xF900 <= cp <= 0xFFFF):
                    chars.add(cp)
    return sorted(chars)


def pack_4bpp(img: Image.Image) -> list[int]:
    pixels = list(img.get_flattened_data() if hasattr(img, "get_flattened_data") else img.getdata())
    out: list[int] = []
    for i in range(0, len(pixels), 2):
        hi = (pixels[i] * 15 + 127) // 255
        lo = ((pixels[i + 1] * 15 + 127) // 255) if (i + 1) < len(pixels) else 0
        out.append(((hi & 0xF) << 4) | (lo & 0xF))
    return out


def render_font(
    name: str,
    font_path: Path,
    size: int,
    codepoints: list[int],
    fallback: str | None = None,
    tabular_digits: bool = False,
    font_index: int = 0,
    weight: int | None = None,
) -> str:
    ttf = ImageFont.truetype(str(font_path), size, index=font_index)
    if weight is not None and hasattr(ttf, "set_variation_by_axes"):
        try:
            ttf.set_variation_by_axes([weight])
        except Exception:
            pass
    ascent, descent = ttf.getmetrics()
    # Keep tight, balanced line metrics
    pad = max(8, size // 2)
    canvas_w = size * 3 + pad * 2
    canvas_h = size * 3 + pad * 2
    origin_x = pad
    baseline_y = pad + ascent + size // 2

    # Compute uniform tabular advance and cap-height center for digits if requested
    tabular_adv = 0
    zero_mid_y = None
    if tabular_digits:
        for d in "0123456789":
            w = ttf.getlength(d)
            if w > tabular_adv:
                tabular_adv = int(round(w))
        zimg = Image.new("L", (canvas_w, canvas_h), 0)
        ImageDraw.Draw(zimg).text((origin_x, baseline_y), "0", font=ttf, fill=255, anchor="ls")
        zb = zimg.getbbox()
        if zb:
            zero_mid_y = (zb[1] + zb[3]) / 2.0

    bitmap_bytes: list[int] = []
    glyph_dscs: list[tuple[int, int, int, int, int, int, int]] = []
    # (cp, bitmap_index, adv_w_fp4, box_w, box_h, ofs_x, ofs_y)

    min_top = 0
    max_bottom = 0

    for cp in codepoints:
        ch = chr(cp)
        img = Image.new("L", (canvas_w, canvas_h), 0)
        draw = ImageDraw.Draw(img)
        draw.text((origin_x, baseline_y), ch, font=ttf, fill=255, anchor="ls")
        bbox = img.getbbox()
        raw_adv = ttf.getlength(ch)

        if tabular_digits and (ch.isdigit() or ch == "-"):
            adv_px = float(tabular_adv)
        else:
            adv_px = raw_adv

        adv_fp4 = max(0, min(4095, int(round(adv_px * 16))))

        if bbox is None:
            glyph_dscs.append((cp, len(bitmap_bytes), adv_fp4, 0, 0, 0, 0))
            continue

        x0, y0, x1, y1 = bbox
        cropped = img.crop(bbox)
        box_w, box_h = cropped.size
        ofs_x = x0 - origin_x
        if tabular_digits and (ch.isdigit() or ch == "-"):
            # Center glyph inside uniform tabular cell
            ofs_x = int(round((adv_px - box_w) / 2.0))
        # LVGL ofs_y: distance from baseline to bottom of glyph box (up is positive)
        ofs_y = baseline_y - y1
        if tabular_digits and ch == ":" and zero_mid_y is not None:
            # Optically center ':' between tabular clock digits
            colon_mid_y = (y0 + y1) / 2.0
            ofs_y += int(round(colon_mid_y - zero_mid_y))

        top_rel = y0 - baseline_y  # negative above baseline
        bot_rel = y1 - baseline_y  # positive below baseline
        min_top = min(min_top, top_rel)
        max_bottom = max(max_bottom, bot_rel)

        ofs_x = max(-128, min(127, ofs_x))
        ofs_y = max(-128, min(127, ofs_y))
        assert box_w <= 255 and box_h <= 255, f"Glyph {ch!r} too large: {box_w}x{box_h}"

        bidx = len(bitmap_bytes)
        bitmap_bytes.extend(pack_4bpp(cropped))
        glyph_dscs.append((cp, bidx, adv_fp4, box_w, box_h, ofs_x, ofs_y))

    assert len(bitmap_bytes) < (1 << 20), f"Font {name} bitmap exceeds 1MB limit"

    base_line = max(0, max_bottom)
    line_height = max(size, (-min_top) + base_line)

    # Split codepoints into clean LVGL cmaps
    cmaps: list[dict] = []
    ascii_cps = [cp for cp in codepoints if 0x20 <= cp <= 0x7E]
    other_cps = [cp for cp in codepoints if cp < 0x20 or cp > 0x7E]

    # Build contiguous ASCII cmap if full printable range is present
    gid = 1
    if ascii_cps and ascii_cps == list(range(ascii_cps[0], ascii_cps[-1] + 1)):
        cmaps.append(
            {
                "type": "LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY",
                "range_start": ascii_cps[0],
                "range_length": len(ascii_cps),
                "glyph_id_start": gid,
                "unicode_list": None,
            }
        )
        gid += len(ascii_cps)
    else:
        other_cps = sorted(codepoints)

    # Chunk sparse codepoints so (max - min) fits in uint16_t
    chunk: list[int] = []
    for cp in other_cps:
        if chunk and (cp - chunk[0]) >= 65000:
            cmaps.append(
                {
                    "type": "LV_FONT_FMT_TXT_CMAP_SPARSE_TINY",
                    "range_start": chunk[0],
                    "range_length": chunk[-1] - chunk[0] + 1,
                    "glyph_id_start": gid,
                    "unicode_list": [c - chunk[0] for c in chunk],
                }
            )
            gid += len(chunk)
            chunk = []
        chunk.append(cp)
    if chunk:
        cmaps.append(
            {
                "type": "LV_FONT_FMT_TXT_CMAP_SPARSE_TINY",
                "range_start": chunk[0],
                "range_length": chunk[-1] - chunk[0] + 1,
                "glyph_id_start": gid,
                "unicode_list": [c - chunk[0] for c in chunk],
            }
        )
        gid += len(chunk)

    lines: list[str] = []
    lines.append(f"/* ===== {name} ({size}px, {len(codepoints)} glyphs, {len(bitmap_bytes)} B) ===== */")
    lines.append(f"static LV_ATTRIBUTE_LARGE_CONST const uint8_t {name}_bitmap[] = {{")
    for i in range(0, len(bitmap_bytes), 16):
        row = ", ".join(f"0x{b:02x}" for b in bitmap_bytes[i : i + 16])
        lines.append(f"    {row},")
    if not bitmap_bytes:
        lines.append("    0x00,")
    lines.append("};")
    lines.append("")

    lines.append(f"static const lv_font_fmt_txt_glyph_dsc_t {name}_glyph_dsc[] = {{")
    lines.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
    for cp, bidx, adv_fp4, bw, bh, ox, oy in glyph_dscs:
        lines.append(
            f"    {{.bitmap_index = {bidx}, .adv_w = {adv_fp4}, .box_w = {bw}, .box_h = {bh}, "
            f".ofs_x = {ox}, .ofs_y = {oy}}}, /* U+{cp:04X} */"
        )
    lines.append("};")
    lines.append("")

    for idx, cm in enumerate(cmaps):
        if cm["unicode_list"] is not None:
            lines.append(f"static const uint16_t {name}_unicode_list_{idx}[] = {{")
            ulist = cm["unicode_list"]
            for i in range(0, len(ulist), 12):
                row = ", ".join(f"0x{v:04x}" for v in ulist[i : i + 12])
                lines.append(f"    {row},")
            lines.append("};")
            lines.append("")

    lines.append(f"static const lv_font_fmt_txt_cmap_t {name}_cmaps[] = {{")
    for idx, cm in enumerate(cmaps):
        if cm["unicode_list"] is not None:
            ulist_ref = f"{name}_unicode_list_{idx}"
            llen = len(cm["unicode_list"])
        else:
            ulist_ref = "NULL"
            llen = 0
        lines.append("    {")
        lines.append(f"        .range_start = 0x{cm['range_start']:X},")
        lines.append(f"        .range_length = {cm['range_length']},")
        lines.append(f"        .glyph_id_start = {cm['glyph_id_start']},")
        lines.append(f"        .unicode_list = {ulist_ref},")
        lines.append("        .glyph_id_ofs_list = NULL,")
        lines.append(f"        .list_length = {llen},")
        lines.append(f"        .type = {cm['type']},")
        lines.append("    },")
    lines.append("};")
    lines.append("")

    lines.append(f"static lv_font_fmt_txt_glyph_cache_t {name}_cache;")
    lines.append(f"static const lv_font_fmt_txt_dsc_t {name}_dsc = {{")
    lines.append(f"    .glyph_bitmap = {name}_bitmap,")
    lines.append(f"    .glyph_dsc = {name}_glyph_dsc,")
    lines.append(f"    .cmaps = {name}_cmaps,")
    lines.append("    .kern_dsc = NULL,")
    lines.append("    .kern_scale = 0,")
    lines.append(f"    .cmap_num = {len(cmaps)},")
    lines.append("    .bpp = 4,")
    lines.append("    .kern_classes = 0,")
    lines.append("    .bitmap_format = 0,")
    lines.append(f"    .cache = &{name}_cache,")
    lines.append("};")
    lines.append("")

    lines.append(f"const lv_font_t {name} = {{")
    lines.append("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,")
    lines.append("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
    lines.append(f"    .line_height = {line_height},")
    lines.append(f"    .base_line = {base_line},")
    lines.append("    .subpx = LV_FONT_SUBPX_NONE,")
    lines.append("    .underline_position = -1,")
    lines.append("    .underline_thickness = 1,")
    lines.append(f"    .dsc = &{name}_dsc,")
    if fallback:
        lines.append(f"    .fallback = &{fallback},")
    lines.append("};")
    lines.append("")
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--cjk-font", help="Path to CJK sans-serif TTF/TTC/OTF")
    parser.add_argument("--clock-font", help="Path to geometric/rounded sans-serif TTF/TTC/OTF")
    parser.add_argument("--clock-weight", type=int, default=500, help="Variable font weight for clock numerals")
    args = parser.parse_args()

    cjk_font = pick_font(args.cjk_font, CJK_CANDIDATES, "cjk")
    clock_font = pick_font(args.clock_font, CLOCK_CANDIDATES, "clock")

    text_cps = collect_text_chars([SRC / "ui_lvgl.c", SRC / "desk.c"])
    digit_cps = sorted(ord(c) for c in " 0123456789:-")

    header = """#pragma once
#include "lvgl.h"

LV_FONT_DECLARE(ui_font_14);
LV_FONT_DECLARE(ui_font_18);
LV_FONT_DECLARE(ui_font_22);
LV_FONT_DECLARE(ui_font_timer_52);
LV_FONT_DECLARE(ui_font_clock_84);
"""
    (SRC / "ui_fonts.h").write_text(header, encoding="utf-8")

    parts = [
        "/* Auto-generated by tools/gen_lvgl_fonts.py. Subset of Noto Sans CJK SC & Outfit (OFL-1.1). */",
        '#include "ui_fonts.h"',
        "",
        render_font("ui_font_14", cjk_font, 14, text_cps, fallback="lv_font_montserrat_14"),
        render_font("ui_font_18", cjk_font, 18, text_cps, fallback="lv_font_montserrat_16"),
        render_font("ui_font_22", cjk_font, 22, text_cps, fallback="lv_font_montserrat_20"),
        render_font("ui_font_timer_52", clock_font, 52, digit_cps, tabular_digits=True, weight=args.clock_weight),
        render_font("ui_font_clock_84", clock_font, 84, digit_cps, tabular_digits=True, weight=args.clock_weight),
    ]
    out_c = SRC / "ui_fonts.c"
    out_c.write_text("\n".join(parts), encoding="utf-8")
    print(
        f"Generated {out_c.relative_to(BASE)} ({out_c.stat().st_size // 1024} KB) "
        f"using CJK={cjk_font.name}, Clock={clock_font.name}, {len(text_cps)} text glyphs."
    )


if __name__ == "__main__":
    main()
