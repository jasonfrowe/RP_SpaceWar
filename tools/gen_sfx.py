#!/usr/bin/env python3
"""Generate OPL2 sound effects for RP_SpaceWar (Picocomputer RP6502).

Writes:
  music/sfx.bin        packed SFX blob loaded into XRAM_SFX_DATA
  src/gen/sfx_ids.h    effect IDs and byte offsets into sfx.bin
"""

import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VGM_RATE = 44100
OPL_RATE = 49716.0
MOD = {7: 0x11, 8: 0x12}
CAR = {7: 0x14, 8: 0x15}


def fnum_block(hz):
    for block in range(8):
        f = round(hz * (2 ** (20 - block)) / OPL_RATE)
        if 0 < f <= 1023:
            return f, block
    return 1023, 7


class Sfx:
    def __init__(self, ch):
        self.ch = ch
        self.ev = []

    def w(self, reg, val):
        self.ev.append((reg, val & 0xFF, 0))

    def patch(self, mod_mult=1, mod_tl=0, mod_ar=15, mod_dr=8, mod_sl=0, mod_rr=8, mod_wave=0,
              car_mult=1, car_tl=0, car_ar=15, car_dr=8, car_sl=0, car_rr=8, car_wave=0,
              feedback=0, connection=0, sustain=1):
        m, c = MOD[self.ch], CAR[self.ch]
        self.w(0x20 + m, (sustain << 5) | mod_mult)
        self.w(0x20 + c, (sustain << 5) | car_mult)
        self.w(0x40 + m, mod_tl)
        self.w(0x40 + c, car_tl)
        self.w(0x60 + m, (mod_ar << 4) | mod_dr)
        self.w(0x60 + c, (car_ar << 4) | car_dr)
        self.w(0x80 + m, (mod_sl << 4) | mod_rr)
        self.w(0x80 + c, (car_sl << 4) | car_rr)
        self.w(0xE0 + m, mod_wave)
        self.w(0xE0 + c, car_wave)
        self.w(0xC0 + self.ch, (feedback << 1) | connection)
        return self

    def on(self, hz):
        f, b = fnum_block(hz)
        self.w(0xA0 + self.ch, f & 0xFF)
        self.w(0xB0 + self.ch, 0x20 | (b << 2) | (f >> 8))
        return self

    def off(self):
        self.w(0xB0 + self.ch, 0)
        return self

    def wait(self, ms):
        n = round(ms * VGM_RATE / 1000)
        if n > 0 and self.ev:
            r, v, w = self.ev[-1]
            self.ev[-1] = (r, v, w + n)
        return self

    def sweep(self, a, b, ms, steps=8):
        for i in range(steps + 1):
            self.on(a + (b - a) * i / steps)
            if i < steps:
                self.wait(ms / steps)
        return self

    def boom(self, a, b, ms, steps, tl0, tl1):
        for i in range(steps + 1):
            t = i / steps
            self.w(0x40 + MOD[self.ch], round(tl0 + (tl1 - tl0) * t))
            self.on(a + (b - a) * t)
            if i < steps:
                self.wait(ms / steps)
        return self

    def stream(self):
        out = bytearray()
        for r, v, w in self.ev:
            out.extend((0x5A, r, v))
            while w > 0:
                if w == 735:
                    out.append(0x62)
                    w = 0
                else:
                    n = min(w, 65535)
                    out.append(0x61)
                    out.extend(struct.pack("<H", n))
                    w -= n
        out.append(0x66)
        return bytes(out)


def build_all():
    fx = {}

    # 0: Phaser chirp (bright sci-fi zap, ch 7)
    fx["SFX_PHASER"] = (
        Sfx(7)
        .patch(mod_mult=3, mod_tl=18, mod_dr=10, car_mult=1, car_tl=6, car_dr=8, car_rr=12, feedback=3)
        .sweep(1520, 420, 85, 8)
        .off()
    )

    # 1: Photon Torpedo launch (deep resonant whoosh, ch 7)
    fx["SFX_TORP"] = (
        Sfx(7)
        .patch(mod_mult=2, mod_tl=12, mod_dr=7, car_mult=1, car_tl=6, car_dr=6, car_rr=9, feedback=5, mod_wave=1)
        .sweep(520, 140, 140, 10)
        .off()
    )

    # 2: Rocket thrust rumble (short gritty pulse, ch 8)
    fx["SFX_THRUST"] = (
        Sfx(8)
        .patch(mod_mult=1, mod_tl=4, mod_dr=12, car_mult=1, car_tl=20, car_dr=10, car_rr=14, feedback=7, mod_wave=2)
        .boom(95, 62, 55, 4, 4, 18)
        .off()
    )

    # 3: Shield recharge hum (shimmering harmonic pulse, ch 8)
    fx["SFX_SHIELD"] = (
        Sfx(8)
        .patch(mod_mult=4, mod_tl=26, mod_dr=9, car_mult=2, car_tl=16, car_dr=8, car_rr=11, feedback=1)
        .sweep(380, 560, 60, 4)
        .off()
    )

    # 4: Hull/Shield impact alarm (metallic crunch, ch 8)
    fx["SFX_HIT"] = (
        Sfx(8)
        .patch(mod_mult=5, mod_tl=6, mod_dr=9, car_mult=1, car_tl=6, car_dr=9, car_rr=11, feedback=7, mod_wave=3)
        .boom(340, 90, 140, 8, 6, 30)
        .off()
    )

    # 5: Ship explosion detonation (big rolling FM boom, ch 8)
    fx["SFX_BOOM"] = (
        Sfx(8)
        .patch(mod_mult=1, mod_tl=0, mod_dr=4, car_mult=1, car_tl=2, car_dr=5, car_rr=6, feedback=7, mod_wave=2, car_wave=1)
        .boom(210, 38, 420, 18, 0, 40)
        .off()
    )

    # 6: Hyperspace warp (ascending sci-fi shimmer, ch 7)
    fx["SFX_HYPER"] = (
        Sfx(7)
        .patch(mod_mult=6, mod_tl=16, mod_dr=7, car_mult=2, car_tl=8, car_dr=7, car_rr=10, feedback=4, mod_wave=1)
        .sweep(240, 1680, 180, 12)
        .off()
    )

    # 7: Menu cursor blip (crisp retro tick, ch 7)
    fx["SFX_BLIP"] = (
        Sfx(7)
        .patch(mod_mult=2, mod_tl=28, mod_dr=13, car_mult=1, car_tl=12, car_dr=12, car_rr=14)
        .on(880).wait(32).off()
    )

    # 8: Round win sting (bright 3-note chime, ch 7)
    fx["SFX_ROUND"] = (
        Sfx(7)
        .patch(mod_mult=2, mod_tl=22, mod_dr=7, car_mult=1, car_tl=8, car_dr=6, car_rr=8)
        .on(523.25).wait(90).on(659.25).wait(90).on(783.99).wait(180).off()
    )

    # 9: Match victory fanfare (heroic arpeggio, ch 7)
    fx["SFX_FANFARE"] = (
        Sfx(7)
        .patch(mod_mult=2, mod_tl=18, mod_dr=5, car_mult=1, car_tl=6, car_dr=5, car_rr=7, feedback=2)
        .on(523.25).wait(100).on(659.25).wait(100).on(783.99).wait(100).on(1046.5).wait(300).off()
    )

    return fx


def main():
    fx = build_all()
    blob = bytearray()
    offsets = []
    names = list(fx.keys())
    for name in names:
        offsets.append(len(blob))
        blob.extend(fx[name].stream())

    (ROOT / "music").mkdir(exist_ok=True)
    (ROOT / "src" / "gen").mkdir(parents=True, exist_ok=True)
    (ROOT / "music" / "sfx.bin").write_bytes(bytes(blob))

    lines = [
        "/* Generated by tools/gen_sfx.py — do not edit by hand. */",
        "#ifndef GEN_SFX_IDS_H",
        "#define GEN_SFX_IDS_H",
        "",
        "#include <stdint.h>",
        "",
    ]
    for i, name in enumerate(names):
        lines.append(f"#define {name} {i}u")
    lines.append(f"#define SFX_COUNT {len(names)}u")
    lines.append(f"#define SFX_BLOB_SIZE {len(blob)}u")
    lines.append("")
    lines.append("#ifdef SFX_OFFSETS")
    lines.append("static const uint16_t sfx_offsets[SFX_COUNT] = {")
    lines.append("    " + ", ".join(f"{o}u" for o in offsets))
    lines.append("};")
    lines.append("#endif")
    lines.append("")
    lines.append("#endif /* GEN_SFX_IDS_H */")
    lines.append("")
    (ROOT / "src" / "gen" / "sfx_ids.h").write_text("\n".join(lines))
    print(f"Generated music/sfx.bin ({len(blob)}B, {len(names)} effects) and src/gen/sfx_ids.h")


if __name__ == "__main__":
    main()
