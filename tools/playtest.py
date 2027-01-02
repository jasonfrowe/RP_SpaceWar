#!/usr/bin/env python3
"""Automated headless playtest, physics/AI/audio verification & screenshot runner for RP_SpaceWar."""

import math
import re
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "llvm-mos" / "release" / "RP_SpaceWar"
ROM = BUILD / "RP_SpaceWar.rp6502"
EMU = BUILD / "rp6502-emu"
DOCS = ROOT / "docs"


def run_script(script, seed=42, mute=True):
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as f:
        f.write(script)
        path = f.name
    cmd = [str(EMU), str(ROM), "--memseed", str(seed), "--script", path]
    if mute:
        cmd.append("--mute")
    res = subprocess.run(cmd, check=True, capture_output=True, text=True)
    Path(path).unlink(missing_ok=True)
    return res.stdout


def parse_dumps(stdout):
    """Parse each `dump` line from rp6502-emu stdout into a bytes object."""
    blocks = []
    for line in stdout.splitlines():
        s = line.strip()
        if s and re.fullmatch(r"(?:[0-9a-fA-F]{2}\s*)+", s):
            blocks.append(bytes.fromhex(s))
    return blocks


def unpack_ship(buf, idx):
    off = idx * 25
    x, y, fx, fy, vx, vy, ang, energy, shield, cool, hcd, hfx, thrust, shg, alive, score, ex, ey, et = (
        struct.unpack_from("<hhBBhhBBBBBBBBBBhhB", buf, off)
    )
    return {
        "x": x / 16.0, "y": y / 16.0, "vx": vx, "vy": vy, "ang": ang,
        "energy": energy, "shield": shield, "alive": alive, "score": score,
    }


def unpack_phaser(buf, idx):
    x, y, vx, vy, life, ang = struct.unpack_from("<hhhhBB", buf, idx * 10)
    return {"x": x / 16.0, "y": y / 16.0, "vx": vx, "vy": vy, "life": life, "ang": ang}


def unpack_torp(buf, idx):
    x, y, fx, fy, vx, vy, life, owner = struct.unpack_from("<hhBBhhBB", buf, idx * 12)
    return {"x": x / 16.0, "y": y / 16.0, "vx": vx, "vy": vy, "life": life, "owner": owner}


def wav_rms_peak(path):
    with wave.open(str(path), "rb") as w:
        n = w.getnframes()
        ch = w.getnchannels()
        sw = w.getsampwidth()
        raw = w.readframes(n)
    assert sw == 2, f"Expected 16-bit WAV, got {sw*8}-bit"
    samples = struct.unpack(f"<{n * ch}h", raw)
    if not samples:
        return 0.0, 0
    peak = max(abs(s) for s in samples)
    rms = math.sqrt(sum(s * s for s in samples) / len(samples))
    return rms, peak


def test_audio():
    with tempfile.TemporaryDirectory() as td:
        title_wav = Path(td) / "title.wav"
        sfx_wav = Path(td) / "sfx.wav"
        # 1. Record 60 frames of Title OPL2 music
        run_script(
            f'run 15\n'
            f'wav "{title_wav}" 60\n',
            seed=42,
            mute=False,
        )
        t_rms, t_peak = wav_rms_peak(title_wav)
        print(f"  [AUDIO] Title OPL2 music: RMS={t_rms:.1f}, peak={t_peak}")
        assert t_peak > 500 and t_rms > 50, f"Title music silent! RMS={t_rms}, peak={t_peak}"

        # 2. Disable music (down x3, right), launch battle, fire phaser & torp, record SFX WAV
        run_script(
            f'run 15\n'
            f'press s\nrun 2\nrelease s\nrun 3\n'
            f'press s\nrun 2\nrelease s\nrun 3\n'
            f'press s\nrun 2\nrelease s\nrun 3\n'
            f'press d\nrun 2\nrelease d\nrun 3\n'
            f'press z\nrun 2\nrelease z\n'
            f'run 22\n'
            f'press z\nwav "{sfx_wav}" 25\nrelease z\n',
            seed=42,
            mute=False,
        )
        s_rms, s_peak = wav_rms_peak(sfx_wav)
        print(f"  [AUDIO] Phaser OPL2 SFX:  RMS={s_rms:.1f}, peak={s_peak}")
        assert s_peak > 300 and s_rms > 20, f"Phaser SFX silent! RMS={s_rms}, peak={s_peak}"


def test_weapons_and_orbit_and_ai():
    # Launch default 1P vs ROBOT in PLANET+GRAV mode.
    # 1) Wait 20 frames (initial cooldown=18 expires), fire Phaser South (ang=64), dump t=0 and t=10
    # 2) Wait 16 frames, fire Torpedo South (ang=64), dump t=0 and t=15
    # 3) Continue running for 300 frames, sampling ships[0] & ships[1] every 30 frames!
    lines = [
        "run 20",
        "press z", "run 2", "release z",
        "run 20",
        # Fire Phaser (P1 is facing South, ang=64)
        "press z", "run 2", "release z",
        "dump phasers 20",
        "run 10",
        "dump phasers 20",
        # Wait for cooldown (14 frames total, already ran 11), then fire Torpedo
        "run 6",
        "dump ships 50",
        "press x", "run 2", "release x",
        "dump torps 72",
        "run 15",
        "dump torps 72",
    ]
    # Now sample ships[0] and ships[1] every 30 frames for 300 frames (5 seconds of Gravity dogfight!)
    for step in range(10):
        lines.append("run 30")
        lines.append("dump ships 50")

    out = run_script("\n".join(lines) + "\n", seed=42)
    blocks = parse_dumps(out)
    assert len(blocks) == 15, f"Expected 15 dump blocks, got {len(blocks)}"

    # Check Phaser trajectory (blocks 0 and 1)
    p0 = unpack_phaser(blocks[0], 0)
    p1 = unpack_phaser(blocks[1], 0)
    print(f"  [PHASER] t=0: pos=({p0['x']:.1f},{p0['y']:.1f}) v=({p0['vx']},{p0['vy']}) life={p0['life']}")
    print(f"  [PHASER] t=10: pos=({p1['x']:.1f},{p1['y']:.1f}) v=({p1['vx']},{p1['vy']}) life={p1['life']}")
    assert p0["life"] > 0 and p1["life"] > 0, "Phaser not active!"
    assert abs(p0["vx"]) < 32 and p0["vy"] > 1000, f"Phaser velocity wrong: {p0['vx']}, {p0['vy']}"
    dy_phaser = p1["y"] - p0["y"]
    assert 38.0 <= dy_phaser <= 50.0, f"Phaser traveled {dy_phaser:.1f}px in 10 frames (expected ~45px South)"

    # Check Torpedo trajectory (blocks 2=ships, 3=torps t=0, 4=torps t=15)
    s0_launch = unpack_ship(blocks[2], 0)
    t0 = unpack_torp(blocks[3], 0)
    t1 = unpack_torp(blocks[4], 0)
    print(f"  [TORP]   ship v=({s0_launch['vx']},{s0_launch['vy']}) ang={s0_launch['ang']}")
    print(f"  [TORP]   t=0:  pos=({t0['x']:.1f},{t0['y']:.1f}) v=({t0['vx']},{t0['vy']}) life={t0['life']}")
    print(f"  [TORP]   t=15: pos=({t1['x']:.1f},{t1['y']:.1f}) v=({t1['vx']},{t1['vy']}) life={t1['life']}")
    assert t0["life"] > 0 and t1["life"] > 0, "Torpedo not active!"
    assert t0["vy"] > 500, f"Torpedo vy too slow/wrong: {t0['vy']} (expected ~600 South)"
    dy_torp = t1["y"] - t0["y"]
    assert 22.0 <= dy_torp <= 42.0, f"Torpedo traveled {dy_torp:.1f}px South in 15 frames (expected ~32px)"
    # Under Sun gravity (Sun at x=160, torp at x~64), vx should curve positively (+X) toward Sun!
    assert t1["vx"] > t0["vx"] + 10, f"Torpedo did not curve toward Sun! vx {t0['vx']} -> {t1['vx']}"

    # Check 300 frames of Orbital Physics & AI Survival (blocks 5..14)
    ai_min_sun_dist = 999.0
    ai_alive_frames = 0
    ai_angles = set()
    for i, blk in enumerate(blocks[5:15]):
        sp1 = unpack_ship(blk, 0)
        sai = unpack_ship(blk, 1)
        d_p1 = math.hypot(sp1["x"] - 160.0, sp1["y"] - 126.0)
        d_ai = math.hypot(sai["x"] - 160.0, sai["y"] - 126.0)
        if sai["alive"]:
            ai_alive_frames += 30
            ai_min_sun_dist = min(ai_min_sun_dist, d_ai)
            ai_angles.add(sai["ang"] >> 4)
        print(
            f"  [ORBIT t={(i+1)*30:3d}] P1: ({sp1['x']:5.1f},{sp1['y']:5.1f}) r={d_p1:5.1f} alive={sp1['alive']} sh={sp1['shield']:2d} | "
            f"AI: ({sai['x']:5.1f},{sai['y']:5.1f}) r={d_ai:5.1f} ang={sai['ang']:3d} alive={sai['alive']} sh={sai['shield']:2d}"
        )
    assert ai_alive_frames == 300, f"AI died during 300-frame gravity test! Alive {ai_alive_frames}/300 frames"
    assert ai_min_sun_dist > 16.0, f"AI got dangerously close to Sun: min r={ai_min_sun_dist:.1f}"
    assert len(ai_angles) >= 3, f"AI barely turned during 300 frames! headings={ai_angles}"


def test_quit():
    """QUIT is there for the gamepad, on the title, if a launcher started the game; the pause of either player goes there."""
    def k(pad, *names):
        return "".join(f"pad {pad} press {n}\nrun 3\npad {pad} release {n}\nrun 5\n" for n in names)
    start = "pad 0 connect sticks\npad 1 connect sticks\nrun 20\n"
    out = run_script(start + k(0, "b") + "dump menu_sel 1\n" + k(0, "up") + "dump menu_sel 1\n")
    assert [b[0] for b in parse_dumps(out)] == [0, 4], "QUIT without a launcher!"
    start += "poke menu_rows 6\n"  # As if there were one
    run_script(start + k(0, "up", "a") + "expect exit 0\n")
    run_script(start + k(0, "a") + "run 30\n" + k(0, "start", "up", "a") + "run 10\n" + k(0, "b", "a") + "expect exit 0\n")
    # The other pad pauses and ends the match; then the title's QUIT
    run_script(start + k(0, "a") + "run 30\n" + k(1, "start", "down", "a") + "run 10\n" + k(0, "up", "a") + "expect exit 0\n")
    # Paused, nothing moves; and the A of RESUME is not a shot
    out = run_script(start + k(0, "a") + "run 30\n" + k(0, "start") + "dump ships 50\nrun 60\ndump ships 50\n"
                     + "pad 0 press a\nrun 10\ndump phasers 10\ndump ships 50\n")
    before, after, shot, resumed = parse_dumps(out)
    assert before == after, "The ships move in the pause!"
    assert unpack_phaser(shot, 0)["life"] == 0, "RESUME fires a phaser!"
    assert resumed != after, "The game does not go on after RESUME!"


def capture_docs_screenshots():
    run_script(
        f'run 30\n'
        f'shot "{DOCS}/title.png"\n'
        f'press z\nrun 2\nrelease z\n'
        f'run 35\n'
        f'press w\npress x\nrun 12\nrelease x\nrun 18\nrelease w\n'
        f'press z\nrun 10\nrelease z\nrun 25\n'
        f'shot "{DOCS}/battle_sun.png"\n'
        f'press s\nrun 15\n'
        f'shot "{DOCS}/battle_shield.png"\n'
        f'release s\nrun 10\n'
        f'press escape\nrun 2\nrelease escape\nrun 4\n'
        f'press s\nrun 2\nrelease s\nrun 4\n'  # END MATCH
        f'press z\nrun 2\nrelease z\nrun 12\n'
        f'press s\nrun 2\nrelease s\nrun 4\n'
        f'press d\nrun 2\nrelease d\nrun 4\n'
        f'press d\nrun 2\nrelease d\nrun 4\n'
        f'press z\nrun 2\nrelease z\n'
        f'run 45\n'
        f'press x\nrun 6\nrelease x\nrun 25\n'
        f'shot "{DOCS}/battle_repulsor.png"\n',
        seed=42,
    )


def main():
    DOCS.mkdir(exist_ok=True)
    print("1. Testing OPL2 Music & SFX audio output...")
    test_audio()
    print("2. Testing Phaser, Torpedo, Gravity Orbit & AI Survival...")
    test_weapons_and_orbit_and_ai()
    print("3. Testing QUIT and the pause...")
    test_quit()
    print("4. Capturing docs screenshots...")
    capture_docs_screenshots()
    print("All RP_SpaceWar playtest, physics, AI & audio checks PASSED!")


if __name__ == "__main__":
    main()
