#!/usr/bin/env python3
"""Automated headless playtest & screenshot runner for RP_SpaceWar."""

import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "llvm-mos" / "release" / "RP_SpaceWar"
ROM = BUILD / "RP_SpaceWar.rp6502"
EMU = BUILD / "rp6502-emu"
DOCS = ROOT / "docs"


def run_script(script, seed=42):
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as f:
        f.write(script)
        path = f.name
    subprocess.run([str(EMU), str(ROM), "--mute", "--memseed", str(seed), "--script", path], check=True)


def main():
    DOCS.mkdir(exist_ok=True)
    # 1. Title screen + 1P vs Robot Newtonian Sun battle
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
        f'press escape\nrun 2\nrelease escape\nrun 12\n'
        # Switch to Repulsor mode (down -> right -> right) and launch!
        f'press s\nrun 2\nrelease s\nrun 4\n'
        f'press d\nrun 2\nrelease d\nrun 4\n'
        f'press d\nrun 2\nrelease d\nrun 4\n'
        f'press z\nrun 2\nrelease z\n'
        f'run 45\n'
        f'press x\nrun 6\nrelease x\nrun 25\n'
        f'shot "{DOCS}/battle_repulsor.png"\n',
        seed=42,
    )
    print("All RP_SpaceWar playtest checks & screenshots passed!")


if __name__ == "__main__":
    main()
