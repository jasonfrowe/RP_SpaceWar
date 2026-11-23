#!/usr/bin/env python3
"""Generate looping OPL2 VGM music tracks for RP_SpaceWar (Title.vgm, Battle.vgm)."""

import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MUSIC = ROOT / "music"
VGM_RATE = 44100
OPL_RATE = 49716.0

MOD_OFF = [0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12]
CAR_OFF = [0x03, 0x04, 0x05, 0x0B, 0x0C, 0x0D, 0x13, 0x14, 0x15]

NOTE_SEMI = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11}


def note_hz(name):
    if len(name) == 3:
        n, o = name[:2], int(name[2])
    else:
        n, o = name[0], int(name[1])
    midi = (o + 1) * 12 + NOTE_SEMI[n]
    return 440.0 * (2.0 ** ((midi - 69) / 12.0))


def fnum_block(hz):
    for b in range(8):
        f = round(hz * (2 ** (20 - b)) / OPL_RATE)
        if 0 < f <= 1023:
            return f, b
    return 1023, 7


class VgmWriter:
    def __init__(self):
        self.data = bytearray()
        self.samples = 0
        self.loop_offset = None
        self.loop_samples_start = 0

    def w(self, reg, val):
        self.data.extend((0x5A, reg & 0xFF, val & 0xFF))

    def patch(self, ch, mod_mult=1, mod_tl=20, mod_ar=15, mod_dr=6, mod_sl=3, mod_rr=7, mod_wave=0,
              car_mult=1, car_tl=8, car_ar=15, car_dr=5, car_sl=2, car_rr=7, car_wave=0, fb=2, conn=0):
        m, c = MOD_OFF[ch], CAR_OFF[ch]
        self.w(0x20 + m, 0x20 | mod_mult)
        self.w(0x20 + c, 0x20 | car_mult)
        self.w(0x40 + m, mod_tl)
        self.w(0x40 + c, car_tl)
        self.w(0x60 + m, (mod_ar << 4) | mod_dr)
        self.w(0x60 + c, (car_ar << 4) | car_dr)
        self.w(0x80 + m, (mod_sl << 4) | mod_rr)
        self.w(0x80 + c, (car_sl << 4) | car_rr)
        self.w(0xE0 + m, mod_wave)
        self.w(0xE0 + c, car_wave)
        self.w(0xC0 + ch, (fb << 1) | conn)

    def key_on(self, ch, note):
        f, b = fnum_block(note_hz(note))
        self.w(0xB0 + ch, 0)
        self.w(0xA0 + ch, f & 0xFF)
        self.w(0xB0 + ch, 0x20 | (b << 2) | (f >> 8))

    def key_off(self, ch):
        self.w(0xB0 + ch, 0)

    def wait(self, samples):
        self.samples += samples
        w = samples
        while w > 0:
            n = min(w, 65535)
            self.data.append(0x61)
            self.data.extend(struct.pack("<H", n))
            w -= n

    def mark_loop(self):
        self.loop_offset = len(self.data)
        self.loop_samples_start = self.samples

    def write(self, path):
        self.data.append(0x66)
        hdr = bytearray(0x80)
        hdr[0:4] = b"Vgm "
        struct.pack_into("<I", hdr, 0x04, (0x80 + len(self.data)) - 4)
        struct.pack_into("<I", hdr, 0x08, 0x00000151)  # v1.51
        struct.pack_into("<I", hdr, 0x18, self.samples)
        if self.loop_offset is not None:
            struct.pack_into("<I", hdr, 0x1C, (0x80 + self.loop_offset) - 0x1C)
            struct.pack_into("<I", hdr, 0x20, self.samples - self.loop_samples_start)
        struct.pack_into("<I", hdr, 0x24, 60)
        struct.pack_into("<I", hdr, 0x34, 0x80 - 0x34)  # data offset
        struct.pack_into("<I", hdr, 0x50, 3579545)       # YM3812 clock
        Path(path).write_bytes(bytes(hdr) + bytes(self.data))


def render_track(path, bpm, lead, bass, arp):
    v = VgmWriter()
    v.w(0x01, 0x20)  # enable waveform select
    # Ch 0: Bright retro synth lead
    v.patch(0, mod_mult=2, mod_tl=22, mod_dr=6, car_mult=1, car_tl=8, car_dr=4, car_sl=3, car_rr=7, fb=3, mod_wave=1)
    # Ch 1: Punchy FM bass
    v.patch(1, mod_mult=1, mod_tl=16, mod_dr=8, car_mult=1, car_tl=6, car_dr=5, car_sl=4, car_rr=8, fb=4)
    # Ch 2: Shimmering space arpeggio
    v.patch(2, mod_mult=3, mod_tl=30, mod_dr=8, car_mult=2, car_tl=15, car_dr=7, car_sl=5, car_rr=9, fb=1)

    step = round(VGM_RATE * 60.0 / bpm / 4.0)  # 16th note
    n = len(lead)
    assert len(bass) == n and len(arp) == n
    v.mark_loop()
    for i in range(n):
        for ch, seq in ((0, lead), (1, bass), (2, arp)):
            ev = seq[i]
            if ev == "-":
                v.key_off(ch)
            elif ev != ".":
                v.key_on(ch, ev)
        v.wait(step)
    v.write(path)
    print(f"Generated {path.name} ({path.stat().st_size:,}B, {n} steps @ {bpm} BPM)")


def main():
    MUSIC.mkdir(exist_ok=True)

    # Title.vgm: Heroic 1985 retro space fanfare in D minor (64 steps = 4 bars)
    t_lead = (
        "D4 . . F4 A4 . G4 . F4 . D4 . C4 . - . "
        "D4 . . F4 A4 . C5 . A#4 . A4 . G4 . - . "
        "A4 . . C5 D5 . C5 . A#4 . A4 . G4 . F4 . "
        "E4 . G4 . A4 . G4 . F4 . E4 . D4 . - ."
    ).split()
    t_bass = (
        "D2 . D3 . D2 . D3 . D2 . D3 . C2 . C3 . "
        "D2 . D3 . D2 . D3 . G2 . G3 . G2 . G3 . "
        "F2 . F3 . F2 . F3 . G2 . G3 . A#2 . A#3 . "
        "A2 . A3 . A2 . A3 . D2 . D3 . D2 . - ."
    ).split()
    t_arp = (
        "A3 D4 F4 A4 A3 D4 F4 A4 A3 D4 F4 A4 G3 C4 E4 G4 "
        "A3 D4 F4 A4 A3 D4 F4 A4 G3 A#3 D4 G4 G3 A#3 D4 G4 "
        "A3 C4 F4 A4 A3 C4 F4 A4 G3 A#3 D4 G4 F3 A#3 D4 F4 "
        "A3 C#4 E4 A4 A3 C#4 E4 A4 A3 D4 F4 A4 - . - ."
    ).split()
    render_track(MUSIC / "Title.vgm", 116, t_lead, t_bass, t_arp)

    # Battle.vgm: Driving tactical dogfight synth pulse in E minor (64 steps = 4 bars)
    b_lead = (
        "E4 . G4 . B4 . E5 . D5 . B4 . A4 . G4 . "
        "E4 . G4 . A4 . B4 . G4 . - . E4 . - . "
        "C5 . B4 . A4 . G4 . A4 . B4 . D5 . C5 . "
        "B4 . A4 . G4 . F#4 . E4 . B4 . E5 . - ."
    ).split()
    b_bass = (
        "E2 E2 E3 E2 E2 E2 E3 E2 D2 D2 D3 D2 D2 D2 D3 D2 "
        "C2 C2 C3 C2 C2 C2 C3 C2 B1 B1 B2 B1 B1 B1 B2 B1 "
        "C2 C2 C3 C2 D2 D2 D3 D2 E2 E2 E3 E2 G2 G2 G3 G2 "
        "A2 A2 A3 A2 B2 B2 B3 B2 E2 E2 E3 E2 E2 . - ."
    ).split()
    b_arp = (
        "E3 G3 B3 E4 E3 G3 B3 E4 D3 F#3 A3 D4 D3 F#3 A3 D4 "
        "C3 E3 G3 C4 C3 E3 G3 C4 B2 D#3 F#3 B3 B2 D#3 F#3 B3 "
        "C3 E3 G3 C4 D3 F#3 A3 D4 E3 G3 B3 E4 G3 B3 D4 G4 "
        "A3 C4 E4 A4 B3 D#4 F#4 B4 E3 G3 B3 E4 - . - ."
    ).split()
    render_track(MUSIC / "Battle.vgm", 136, b_lead, b_bass, b_arp)


if __name__ == "__main__":
    main()
