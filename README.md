<div align="center">

# fortnite-linux-external

**A lightweight external ESP + aimbot for Fortnite on Linux / Proton.**

ESP · Chest ESP · Aimbot · Config profiles

[![Platform](https://img.shields.io/badge/platform-Linux-blue?style=flat-square)]()
[![Tested on](https://img.shields.io/badge/tested%20on-Linux%20Mint%20(X11)-87b13a?style=flat-square)]()
[![Game](https://img.shields.io/badge/Fortnite-44.00-6f42c1?style=flat-square)]()
[![License](https://img.shields.io/badge/license-MIT-informational?style=flat-square)](LICENSE)

</div>

<p align="center">
  <img src="https://github.com/user-attachments/assets/75cb4125-1ad4-48cb-a523-27f57ba1c722" width="880" alt="ESP screenshot">
  <br>
  <img src="https://github.com/user-attachments/assets/d707d845-2a3b-4343-a0c0-d4b182f205d8" width="880" alt="Chest ESP screenshot">
</p>

---

## About

A fully external overlay for Fortnite running through Proton on Linux — no
injection, no driver, no ptrace.

The read path resolves virtual addresses through `/proc/<pid>/pagemap` and
reads physical memory through `/proc/kcore`. That never calls
`ptrace_may_access`, so EAC's `PtraceAccessCheck` LSM hook is not triggered and
no `DenialRecord` is emitted. The cheat lives entirely outside the game
process; nothing is written into the image.

## Features

- **Player ESP** — dynamic box from root to head (follows animations), skeleton,
  names, distance, snaplines, team check, configurable render distance.
- **Chest ESP** — loot containers coloured by rarity, opened filter, distance
  labels and distance fade; scans the persistent level plus every streaming
  sublevel.
- **Aimbot** — XTest mouse input, hold / toggle, sticky target, FOV circle,
  smoothing, target bone selection, and a visible-only wall check.
- **Menu** — rebindable menu and aim keys, black/white theme with an embedded
  font, sliders, three tabs (Main / Visuals / Misc), config save, load and
  rename.
- **Fully external** — no game files modified, no code injected.

## Status

Undetected as of **December 2026** — Fortnite **44.00** (`CL-61384392`).
Tested only on **Linux Mint** with X11; nothing else has been verified.

Offsets are live-verified for this build; see [`docs/OFFSETS.md`](docs/OFFSETS.md).

## Requirements

- **Linux Mint & CachyOS (Recommended)** — the only system this has been tested on (KDE, X11).
  Other distros, desktop environments and Wayland are untested.
- Fortnite running through Proton / Steam
- NVIDIA or AMD GPU
- Root for `/proc/kcore` and `/proc/<pid>/pagemap`

Build dependencies:

```bash
sudo apt install build-essential libglfw3-dev libgl1-mesa-dev \
                 libx11-dev libxext-dev libxi-dev
```

## Build

```bash
make -j$(nproc)
```

The binary is written to `./fncheat`; objects go to `build/`.

## Usage

```bash
sudo ./scripts/run.sh
```

or manually:

```bash
sudo env DISPLAY=:0 XAUTHORITY="$XAUTHORITY" ./fncheat
```

1. Launch Fortnite first.
2. Start the overlay.
3. Press `INSERT` to open the menu.
4. Configure ESP / aim, then close the menu to save the active profile.
5. `END` quits.

## Configuration

Profiles live in `configs/<name>.cfg` and store every setting. `default.cfg` is
loaded on startup and rewritten when the menu closes. Delete the file to reset
to built-in defaults.

## Project layout

```
.
├── src/                  overlay + cheat logic
├── include/              memory read layer, XInput2 bindings
├── third_party/imgui/    Dear ImGui (vendored)
├── scripts/run.sh        session-aware launcher
├── configs/              runtime profiles (generated, git-ignored)
├── docs/OFFSETS.md       verified 44.00 offset reference
├── Makefile
└── LICENSE
```

## Notes

- External only — the game image is never patched, and nothing is written to it.
- Aim moves the mouse through XTest, so it needs no write access to the game.
- Offsets move every patch — re-verify `docs/OFFSETS.md` before shipping a
  build for a new game version.

## Disclaimer

For educational purposes only. Use at your own risk. The author is not
responsible for any bans or damage caused by using this software.

## License

[MIT](LICENSE)
