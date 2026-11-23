#!/usr/bin/env python3
"""Procedural 4bpp pixel-art asset generator for RP_SpaceWar (Picocomputer RP6502).

Pure Python 3 standard library (no Pillow). Generates:
  - images/*.png         (indexed 4bpp sprite & tile sheets)
  - images/palettes.bin  (preloaded XRAM 16-color RGB555A palettes)
  - src/gen/assets.h     (dimensions, frame counts, palette indices)
"""

import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMG = ROOT / "images"
GEN = ROOT / "src" / "gen"

# ---------------------------------------------------------------------------
# Palettes (16 entries each; index 0 = transparent except PAL_SPACE_BG)
# ---------------------------------------------------------------------------

PALETTES = {
    "PAL_SPACE_BG": [
        (4, 6, 16),      # 0 deep space backdrop
        (10, 14, 34),    # 1 faint nebula blue
        (20, 14, 40),    # 2 faint nebula violet
        (56, 72, 112),   # 3 dim star
        (120, 148, 200), # 4 mid blue star
        (216, 232, 255), # 5 bright blue-white star
        (255, 224, 152), # 6 warm gold star
        (200, 128, 176), # 7 pink star
        (16, 26, 56),    # 8 arena border dark
        (240, 248, 255), # 9 twinkle 0
        (132, 176, 248), # 10 twinkle 1
        (248, 212, 112), # 11 twinkle 2
        (64, 78, 116),   # 12 twinkle 3
        (40, 88, 140),   # 13 bounce wall rim
        (88, 184, 240),  # 14 bounce wall glow
        (255, 255, 255), # 15 white
    ],
    "PAL_HUD": [
        (0, 0, 0),       # 0 C_TRANS
        (10, 16, 36),    # 1 C_PANEL
        (244, 248, 255), # 2 C_WHITE
        (252, 208, 64),  # 3 C_GOLD
        (64, 228, 252),  # 4 C_CYAN
        (72, 236, 120),  # 5 C_GREEN
        (248, 72, 64),   # 6 C_RED
        (252, 148, 48),  # 7 C_ORANGE
        (216, 108, 248), # 8 C_MAGENTA
        (168, 180, 204), # 9 C_GREY
        (92, 106, 136),  # 10 C_DIM
        (28, 44, 84),    # 11 C_FRAME
        (36, 156, 180),  # 12 C_TEAL
        (48, 104, 220),  # 13 C_BLUE
        (24, 96, 52),    # 14 C_DARKGREEN
        (120, 24, 28),   # 15 C_DARKRED
    ],
    "PAL_NEEDLE": [
        (0, 0, 0),       # 0 transparent
        (18, 42, 76),    # 1 dark hull outline
        (36, 84, 140),   # 2 shadow cyan-blue
        (64, 152, 212),  # 3 mid cyan hull
        (112, 220, 252), # 4 bright electric cyan
        (220, 248, 255), # 5 specular highlight
        (255, 255, 255), # 6 pure white core
        (44, 108, 232),  # 7 warp nacelle blue
        (96, 184, 255),  # 8 nacelle glow
        (252, 212, 72),  # 9 bridge gold accent
        (64, 232, 148),  # 10 shield inner
        (128, 252, 255), # 11 shield rim
        (248, 112, 48),  # 12 engine orange
        (255, 208, 72),  # 13 engine yellow
        (255, 248, 200), # 14 engine white
        (160, 200, 240), # 15 light steel
    ],
    "PAL_WEDGE": [
        (0, 0, 0),       # 0 transparent
        (64, 16, 16),    # 1 dark crimson outline
        (132, 32, 24),   # 2 shadow red-orange
        (208, 72, 32),   # 3 mid vermillion hull
        (252, 132, 44),  # 4 bright orange armor
        (255, 204, 88),  # 5 gold highlight
        (255, 248, 210), # 6 pure hot core
        (164, 44, 68),   # 7 wing trim crimson
        (248, 96, 112),  # 8 wing glow
        (80, 224, 252),  # 9 cockpit cyan visor
        (252, 140, 48),  # 10 shield inner
        (255, 224, 112), # 11 shield rim
        (248, 84, 32),   # 12 engine red-orange
        (255, 192, 56),  # 13 engine gold
        (255, 248, 200), # 14 engine white
        (176, 140, 128), # 15 warm steel
    ],
    "PAL_SUN": [
        (0, 0, 0),       # 0 transparent
        (112, 24, 8),    # 1 outer corona red
        (184, 52, 12),   # 2 deep orange flare
        (236, 108, 20),  # 3 bright solar orange
        (252, 176, 36),  # 4 golden photosphere
        (255, 232, 96),  # 5 blazing yellow
        (255, 252, 208), # 6 white-hot core
        (255, 255, 255), # 7 pure white
        (72, 208, 72),   # 8 torp outer green
        (128, 252, 96),  # 9 torp bright lime
        (220, 255, 196), # 10 torp core
        (248, 168, 40),  # 11 phaser edge
        (255, 232, 112), # 12 phaser mid
        (255, 255, 232), # 13 phaser core
        (192, 64, 32),   # 14 boom smoke
        (255, 128, 32),  # 15 boom fire
    ],
    "PAL_REPULSOR": [
        (0, 0, 0),       # 0 transparent
        (36, 12, 84),    # 1 outer violet halo
        (84, 28, 168),   # 2 deep purple plasma
        (140, 56, 232),  # 3 bright violet
        (196, 116, 255), # 4 lavender ring
        (96, 220, 255),  # 5 electric cyan core
        (216, 248, 255), # 6 white-cyan center
        (255, 255, 255), # 7 pure white
        (72, 208, 72),
        (128, 252, 96),
        (220, 255, 196),
        (248, 168, 40),
        (255, 232, 112),
        (255, 255, 232),
        (192, 64, 32),
        (255, 128, 32),
    ],
}


def rgb555_a(r, g, b, opaque=True):
    r5 = (r >> 3) & 0x1F
    g5 = (g >> 3) & 0x1F
    b5 = (b >> 3) & 0x1F
    a = 1 if opaque else 0
    return (b5 << 11) | (g5 << 6) | (a << 5) | r5


def _chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)


def write_indexed_png(path, rows, palette):
    h = len(rows)
    w = len(rows[0])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 3, 0, 0, 0)
    plte = bytearray()
    for r, g, b in palette:
        plte.extend((r, g, b))
    raw = bytearray()
    for row in rows:
        raw.append(0)
        raw.extend(row)
    png = b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", ihdr) + _chunk(b"PLTE", bytes(plte)) + _chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + _chunk(b"IEND", b"")
    Path(path).write_bytes(png)


def hstack(frames):
    h = len(frames[0])
    out = [bytearray() for _ in range(h)]
    for f in frames:
        for y in range(h):
            out[y].extend(f[y])
    return out


def parse_frame(txt, w, h):
    lines = [ln.strip() for ln in txt.strip().splitlines() if ln.strip()]
    assert len(lines) == h, f"Expected {h} rows, got {len(lines)}"
    rows = []
    for ln in lines:
        assert len(ln) == w, f"Expected {w} cols, got {len(ln)}: {ln}"
        r = bytearray(w)
        for x, ch in enumerate(ln):
            r[x] = 0 if ch == "." else int(ch, 16)
        rows.append(r)
    return rows


# ---------------------------------------------------------------------------
# 16-Heading Rotated Warships (Needle & Wedge, 16x16 each)
# ---------------------------------------------------------------------------

def render_ship_16(kind):
    """Render 16 crisp 4bpp rotational headings (0=East, 4=South, 8=West, 12=North)."""
    frames = []
    for h_idx in range(16):
        ang = h_idx * (2.0 * math.pi / 16.0)
        ca, sa = math.cos(ang), math.sin(ang)
        grid = [bytearray(16) for _ in range(16)]
        for py in range(16):
            for px in range(16):
                # Transform pixel relative to center (7.5, 7.5) into ship-local (u=forward, v=right)
                dx = px - 7.5
                dy = py - 7.5
                u = dx * ca + dy * sa
                v = -dx * sa + dy * ca
                av = abs(v)
                col = 0

                if kind == "needle":
                    # Sleek Enterprise-inspired Needle Cruiser:
                    # Sharp forward spearhead (u: +1.5..+6.8), circular saucer/hull (u: -1.5..+3.5),
                    # and twin rear warp nacelles (u: -6.5..-1.2, |v|: 2.4..4.4)
                    in_spear = (u >= 0.0 and u <= 6.8 and av <= max(0.55, (6.8 - u) * 0.32))
                    in_body  = ((u - 0.8) ** 2 + (v * 1.15) ** 2 <= 9.5)
                    in_strut = (u >= -4.8 and u <= -0.8 and av <= 3.6 and (u <= -1.4 or av <= 1.8))
                    in_nac   = (u >= -6.6 and u <= -1.2 and av >= 2.2 and av <= 4.3)
                    in_tail  = (u >= -5.2 and u <= -0.5 and av <= 1.1)
                    if in_spear or in_body or in_nac or in_tail or (in_strut and abs(u + 2.8) < 1.1):
                        # Specular shading from top-left + cockpit highlight
                        if u > 4.2 and av < 0.85:
                            col = 6  # bright white nose tip
                        elif in_nac:
                            col = 8 if av > 3.1 else 7  # glowing blue warp nacelles
                        elif (u - 1.5) ** 2 + v ** 2 <= 1.8:
                            col = 9  # gold bridge dome
                        elif v < -0.5:
                            col = 5 if u > 0.5 else 4
                        elif v > 1.2:
                            col = 2
                        else:
                            col = 4 if u > -0.5 else 3
                else:
                    # Stout Klingon-inspired Wedge Heavy Interceptor:
                    # Swept armored delta wings + prominent cockpit + twin rear cannons
                    in_delta = (u >= -5.6 and u <= 6.4 and av <= 0.65 + (6.4 - u) * 0.56)
                    notch    = (u < -3.0 and av < 2.2)  # rear engine bay cutout
                    if in_delta and not notch:
                        if u > 4.6 and av < 1.0:
                            col = 6  # hot nose tip
                        elif (u - 0.6) ** 2 + (v * 1.2) ** 2 <= 2.8:
                            col = 9  # bright cyan cockpit visor
                        elif av > 4.2 and u < -1.0:
                            col = 8  # crimson wingtip blasters
                        elif av > 3.0 and u < 0.5:
                            col = 7  # crimson armor wing panel
                        elif v < -0.4:
                            col = 5 if u > -1.0 else 4
                        elif v > 1.5:
                            col = 2
                        else:
                            col = 4 if u > -2.0 else 3

                grid[py][px] = col

        # Add crisp 1px dark outline (index 1) around interior hull for pop against stars
        out = [bytearray(row) for row in grid]
        for py in range(16):
            for px in range(16):
                if grid[py][px] == 0:
                    for oy, ox in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                        ny, nx = py + oy, px + ox
                        if 0 <= ny < 16 and 0 <= nx < 16 and grid[ny][nx] > 1:
                            out[py][px] = 1
                            break
        frames.append(out)
    return frames


# ---------------------------------------------------------------------------
# Animated 24x24 Central Sun (4 frames, works with PAL_SUN & PAL_REPULSOR!)
# ---------------------------------------------------------------------------

def make_sun():
    frames = []
    for ph in range(4):
        grid = [bytearray(24) for _ in range(24)]
        phase_ang = ph * (math.pi / 4.0)
        for y in range(24):
            for x in range(24):
                dx = x - 11.5
                dy = y - 11.5
                r = math.hypot(dx, dy)
                ang = math.atan2(dy, dx)
                flare = 1.6 * math.sin(ang * 6.0 + phase_ang) + 0.9 * math.cos(ang * 4.0 - phase_ang * 2.0)
                if r < 3.0:
                    c = 7
                elif r < 5.0:
                    c = 6
                elif r < 7.0:
                    c = 5 if ((x + y + ph) & 3) else 6
                elif r < 8.6:
                    c = 4
                elif r < 9.6 + flare * 0.55:
                    c = 3 if r < 9.4 else 2
                elif r < 10.6 + flare * 0.85:
                    c = 1
                else:
                    c = 0
                grid[y][x] = c
        frames.append(grid)
    return frames


# ---------------------------------------------------------------------------
# Weapons, Thrust Flame, Deflector Shield & Explosions
# ---------------------------------------------------------------------------

def make_phaser():
    """8x8 phaser bolt: 4 orientations (H, V, DR, DL)."""
    f_h = parse_frame("""
    ........
    ........
    ..BBBB..
    .BCCCCB.
    BCDDDDCB
    .BCCCCB.
    ..BBBB..
    ........
    """, 8, 8)
    f_v = parse_frame("""
    ........
    ...BB...
    ..BCCB..
    ..BCTB..
    ..BCTB..
    ..BCCB..
    ...BB...
    ........
    """.replace("T", "D"), 8, 8)
    f_dr = parse_frame("""
    ........
    .BB.....
    .BCB....
    ..BCD...
    ...DCB..
    ....BCB.
    .....BB.
    ........
    """, 8, 8)
    f_dl = parse_frame("""
    ........
    .....BB.
    ....BCB.
    ...DCB..
    ..BCD...
    .BCB....
    .BB.....
    ........
    """, 8, 8)
    return [f_h, f_v, f_dr, f_dl]


def make_torp():
    """8x8 pulsing emerald photon torpedo (4 frames)."""
    f0 = parse_frame("""
    ........
    ...88...
    ..8998..
    .89AA98.
    .89AA98.
    ..8998..
    ...88...
    ........
    """, 8, 8)
    f1 = parse_frame("""
    ...88...
    ...99...
    ..9AA9..
    89A77A98
    89A77A98
    ..9AA9..
    ...99...
    ...88...
    """, 8, 8)
    f2 = parse_frame("""
    ........
    .8.99.8.
    ..9AA9..
    .9A77A9.
    .9A77A9.
    ..9AA9..
    .8.99.8.
    ........
    """, 8, 8)
    f3 = parse_frame("""
    ........
    ...99...
    ..9AA9..
    ..A77A..
    ..A77A..
    ..9AA9..
    ...99...
    ........
    """, 8, 8)
    return [f0, f1, f2, f3]


def make_flame():
    """8x8 flickering engine exhaust plume (2 frames)."""
    f0 = parse_frame("""
    ........
    ...CC...
    ..CDDC..
    ..DEED..
    ..CDDC..
    ...CC...
    ........
    ........
    """, 8, 8)
    f1 = parse_frame("""
    ........
    ..CCCC..
    .CDDDDC.
    .CDEEDC.
    .CDDDDC.
    ..CCCC..
    ........
    ........
    """, 8, 8)
    return [f0, f1]


def make_shield():
    """24x24 shimmering octagonal energy deflector shield (2 frames)."""
    frames = []
    for ph in range(2):
        grid = [bytearray(24) for _ in range(24)]
        for y in range(24):
            for x in range(24):
                dx = abs(x - 11.5)
                dy = abs(y - 11.5)
                r = math.hypot(dx, dy)
                if 9.6 <= r <= 11.3:
                    if ((x + y + ph) & 1) == 0:
                        grid[y][x] = 11 if r > 10.4 else 10
        frames.append(grid)
    return frames


def make_boom():
    """24x24 multi-stage fiery explosion (4 frames)."""
    frames = []
    radii = [(0.0, 5.5), (1.5, 8.8), (4.2, 10.8), (7.5, 11.6)]
    for ph, (r_in, r_out) in enumerate(radii):
        grid = [bytearray(24) for _ in range(24)]
        for y in range(24):
            for x in range(24):
                dx = x - 11.5
                dy = y - 11.5
                r = math.hypot(dx, dy)
                ang = math.atan2(dy, dx)
                jag = 1.4 * math.sin(ang * 7.0 + ph * 1.3) + 0.8 * math.cos(ang * 5.0 - ph)
                if r_in + jag * 0.4 <= r <= r_out + jag * 0.7:
                    t = (r - r_in) / max(0.5, r_out - r_in)
                    if ph == 0:
                        c = 7 if t < 0.4 else (5 if t < 0.75 else 3)
                    elif ph == 1:
                        c = 6 if t < 0.35 else (4 if t < 0.7 else 2)
                    elif ph == 2:
                        c = 5 if t < 0.35 else (3 if t < 0.7 else 1)
                    else:
                        c = 15 if ((x + y) & 1) == 0 else 14
                    grid[y][x] = c
        frames.append(grid)
    return frames


# ---------------------------------------------------------------------------
# Background Starfield & 4bpp Cockpit HUD Tiles (8x8)
# ---------------------------------------------------------------------------

def make_space_tiles():
    """8x8 deep space starfield tiles (8 tiles) + bounce wall rim tile (tile 8)."""
    tiles = []
    # 0: empty space
    tiles.append([bytearray(8) for _ in range(8)])
    # 1..6: varied star dots
    star_pts = [
        [(2, 3, 3)],
        [(5, 2, 4)],
        [(3, 5, 5), (3, 4, 3)],
        [(6, 6, 6)],
        [(1, 5, 7)],
        [(4, 2, 9)],  # twinkling star
    ]
    for pts in star_pts:
        g = [bytearray(8) for _ in range(8)]
        for x, y, c in pts:
            g[y][x] = c
        tiles.append(g)
    # 7: subtle nebula wisp + twinkling star
    g = [bytearray(8) for _ in range(8)]
    for y in range(2, 6):
        for x in range(2, 6):
            g[y][x] = 1 if ((x + y) & 1) == 0 else 2
    g[4][4] = 10
    tiles.append(g)
    return tiles


def make_hud_tiles():
    """8x8 4bpp cockpit HUD tiles (uses PAL_HUD colors)."""
    tiles = []
    # 0: HT_PANEL (dark navy cockpit panel)
    tiles.append([bytearray([1] * 8) for _ in range(8)])
    # 1: HT_TOP_RIM (beveled cyan bottom edge for top HUD row 1)
    g = [bytearray([1] * 8) for _ in range(8)]
    g[6] = bytearray([11] * 8)
    g[7] = bytearray([4] * 8)
    tiles.append(g)
    # 2: HT_DIV (vertical steel divider)
    g = [bytearray([1] * 8) for _ in range(8)]
    for y in range(1, 7):
        g[y][3] = 11
        g[y][4] = 10
    tiles.append(g)
    # 3: HT_BAR_EMPTY (beveled bar trough)
    g = [bytearray([1] * 8) for _ in range(8)]
    g[1] = bytearray([11] * 8)
    for y in range(2, 6):
        g[y] = bytearray([0] * 8)
    g[6] = bytearray([11] * 8)
    tiles.append(g)

    # 4..7: CYAN bar (1..4 steps), 8..11: ORANGE bar, 12..15: GREEN bar, 16..19: GOLD bar, 20..23: RED bar
    bar_specs = [
        (4, 12),   # Cyan (P1)
        (7, 15),   # Orange (P2)
        (5, 14),   # Green
        (3, 7),    # Gold
        (6, 15),   # Red
    ]
    for hi, lo in bar_specs:
        for step in range(1, 5):
            px_w = step * 2
            g = [bytearray([1] * 8) for _ in range(8)]
            g[1] = bytearray([11] * 8)
            for y in range(2, 6):
                for x in range(8):
                    if x < px_w:
                        g[y][x] = hi if y < 4 else lo
                    else:
                        g[y][x] = 0
            g[6] = bytearray([11] * 8)
            tiles.append(g)

    return tiles


def main():
    IMG.mkdir(parents=True, exist_ok=True)
    GEN.mkdir(parents=True, exist_ok=True)

    sheets = [
        ("needle",      16, 16, render_ship_16("needle"), PALETTES["PAL_NEEDLE"]),
        ("wedge",       16, 16, render_ship_16("wedge"),  PALETTES["PAL_WEDGE"]),
        ("sun",         24, 24, make_sun(),               PALETTES["PAL_SUN"]),
        ("phaser",       8,  8, make_phaser(),            PALETTES["PAL_SUN"]),
        ("torp",         8,  8, make_torp(),              PALETTES["PAL_SUN"]),
        ("flame",        8,  8, make_flame(),             PALETTES["PAL_NEEDLE"]),
        ("shield",      24, 24, make_shield(),            PALETTES["PAL_NEEDLE"]),
        ("boom",        24, 24, make_boom(),              PALETTES["PAL_SUN"]),
        ("tiles_space",  8,  8, make_space_tiles(),       PALETTES["PAL_SPACE_BG"]),
        ("tiles_hud",    8,  8, make_hud_tiles(),         PALETTES["PAL_HUD"]),
    ]

    h_lines = [
        "/* Generated by tools/gen_art.py — do not edit by hand. */",
        "#ifndef GEN_ASSETS_H",
        "#define GEN_ASSETS_H",
        "",
        "#include <stdint.h>",
        "",
    ]

    for name, fw, fh, frames, pal in sheets:
        write_indexed_png(IMG / f"{name}.png", hstack(frames), pal)
        u = name.upper()
        fbytes = (fw * fh) // 2
        h_lines.append(f"#define {u}_W {fw}u")
        h_lines.append(f"#define {u}_H {fh}u")
        h_lines.append(f"#define {u}_FRAMES {len(frames)}u")
        h_lines.append(f"#define {u}_FRAME_BYTES {fbytes}u")
        h_lines.append(f"#define {u}_TOTAL_BYTES {fbytes * len(frames)}u")
        h_lines.append("")

    pal_names = list(PALETTES.keys())
    for i, pname in enumerate(pal_names):
        h_lines.append(f"#define {pname} {i}u")
    h_lines.append(f"#define PAL_COUNT {len(pal_names)}u")
    h_lines.append("")

    hud_colors = [
        ("C_TRANS", 0), ("C_PANEL", 1), ("C_WHITE", 2), ("C_GOLD", 3),
        ("C_CYAN", 4), ("C_GREEN", 5), ("C_RED", 6), ("C_ORANGE", 7),
        ("C_MAGENTA", 8), ("C_GREY", 9), ("C_DIM", 10), ("C_FRAME", 11),
        ("C_TEAL", 12), ("C_BLUE", 13), ("C_DARKGREEN", 14), ("C_DARKRED", 15),
    ]
    for cname, cid in hud_colors:
        h_lines.append(f"#define {cname} {cid}u")
    h_lines.append("")
    h_lines.append("#endif /* GEN_ASSETS_H */")
    h_lines.append("")

    pal_bin = bytearray()
    for pname in pal_names:
        for i, (r, g, b) in enumerate(PALETTES[pname]):
            v = rgb555_a(r, g, b, opaque=(i != 0 or pname == "PAL_SPACE_BG"))
            pal_bin.extend(struct.pack("<H", v))
    (IMG / "palettes.bin").write_bytes(pal_bin)
    (GEN / "assets.h").write_text("\n".join(h_lines))
    print(f"Generated {len(sheets)} PNG sheets, images/palettes.bin ({len(pal_bin)}B), and src/gen/assets.h")


if __name__ == "__main__":
    main()
