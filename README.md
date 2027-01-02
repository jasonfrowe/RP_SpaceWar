# Spacewar (Picocomputer RP6502)

<!-- rp6502
preset: llvm-mos/Release
publish: RP_SpaceWar.zip
frames: 60
-->
[![RP_SpaceWar](https://jasonfrowe.github.io/RP_SpaceWar/RP_SpaceWar/screenshot.png)](https://jasonfrowe.github.io/RP_SpaceWar/RP_SpaceWar/)

A Picocomputer RP6502 port of **Spacewar 7800** (inspired by Bill Seiler's 1985 DOS classic *Spacewar*), upgraded for the RP6502's 8 MHz W65C02S CPU, 320×240 3-plane 4bpp VGA graphics, Yamaha OPL2 FM audio, dual USB gamepad / split keyboard input, and `SAVE:` persistence — with pure software fixed-point Newtonian $1/r^2$ orbital physics (no MathUnit required).

## Features

- **Two Iconic Warships**: 16-heading 4bpp shaded **Needle** (Electric Cyan cruiser) and **Wedge** (Vermillion Orange heavy interceptor) with flickering thruster plumes and shimmering octagonal deflector shields.
- **True Newtonian $1/r^2$ Gravity Physics**: Software fixed-point orbital mechanics with 4 arena modes: **Planet+Grav** (Golden Sun), **Planet Only**, **Repulsor** (Anti-Gravity Singularity), and **Deep Space**, plus **Wrap Edges** or **Bounce Wall** borders.
- **Tactical Arsenal**: Fast straight-line **Phasers**, up to **6 gravity-curved Photon Torpedoes** per ship, **Deflector Shield Recharge**, and emergency **Hyperspace** jumps.
- **1P vs Smart Autopilot AI or 2P Head-to-Head**: Computer opponent with 32-frame look-ahead sun avoidance, orbital stall protection, and 14-frame relative-velocity lead-target aiming — or play 2P on dual USB gamepads or split keyboard.
- **Yamaha OPL2 FM Audio**: 2 looping VGM synth tracks (`Title.vgm`, `Battle.vgm`) + 10 priority-managed FM sound effects.
- **Persistent Match Stats**: All-time Needle vs. Wedge match wins saved automatically to `SAVE:sw_stats.dat`.

| Title Screen | Newtonian Sun Battle | Repulsor Singularity |
|---|---|---|
| ![Title](docs/title.png) | ![Sun Battle](docs/battle_sun.png) | ![Repulsor](docs/battle_repulsor.png) |

## Controls

| Action | Player 1 (Gamepad 1 / Keyboard) | Player 2 (Gamepad 2 / Keyboard) |
|---|---|---|
| Rotate Left / Right | D-Pad L/R or `A` / `D` *(+ Arrows in 1P)* | D-Pad L/R or `Left` / `Right` |
| Thrust | D-Pad Up or `W` | D-Pad Up or `Up` |
| Recharge Shields | D-Pad Down or `S` | D-Pad Down or `Down` |
| Fire Phaser | `A` or `Z` / `Space` / `Enter` | `A` or `J` / `,` |
| Fire Photon Torpedo | `X` | `X` or `K` / `.` |
| Hyperspace Jump | `B` / `L1` / `R1` or `C` / `Q` / `E` | `B` / `L1` / `R1` or `L` / `/` |
| Pause | `START` or `Esc` / `P` | `START` |

On the menus `A` (or `Enter`) chooses and `B` (or `Esc`) goes back. The pause has *Resume* and *Title screen*, and the title has *Quit* if a launcher, such as the [Arcade](https://github.com/jasonfrowe/RP6502_Arcade), started the game.

## Building & Running

```bash
cmake --preset llvm-mos/Release
cmake --build --preset llvm-mos/Release
python3 tools/playtest.py
```
