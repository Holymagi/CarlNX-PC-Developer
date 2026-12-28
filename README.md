# CarlNX PC Developer

**Native Windows (`x86_64`) Modding Workbench & Sandbox Launcher for [CarlNX](https://github.com/Holymagi/CarlNX)**

[![Status](https://img.shields.io/badge/Status-Release%20Prep%20(v0.8.1)-brightgreen)](#roadmap)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x86__64%20(Linux%2FmacOS%20Planned)-0078D6)](#platform-support)
[![Renderer](https://img.shields.io/badge/Renderer-GLES2%20(ANGLE%20%2F%20D3D11)-00B894)](#features)
[![License](https://img.shields.io/badge/License-GPL--3.0--or--later-blue)](LICENSE)
[![BYOA](https://img.shields.io/badge/Assets-Strictly%20BYOA-lightgrey)](#disclaimer--byoa-policy)

> [!NOTE]
> **Built for modders, free for everyone to play.**
> CarlNX PC Developer was primarily designed as a testing workbench for **mod creators and CarlNX developers** who want to build and validate mods under Nintendo Switch limits on PC. That said, **you are completely welcome to use it just to play *GTA: San Andreas* natively on PC** — no Switch, no emulator, and no `.nro` required.

<p align="center">
  <img src="docs/images/devstudio-dashboard.png" alt="CarlNX Dev Studio — Modding Workspace Dashboard" width="960" />
  <br />
  <em>CarlNX Dev Studio (<code>CarlNXDevStudio.exe</code>) — BYOA v1.0 verification, Switch target profiles, quick toggles, and crash-resilient live <code>carlnx.log</code> console.</em>
</p>

---

## Screenshots & In-Game Preview

CarlNX PC Developer runs the game engine (`carlnx_dev.exe`) and the Workbench Launcher (`CarlNXDevStudio.exe`) as **two separate processes**. You get a clean native `720p`/`1080p` viewport while the live log stays alive even if a broken `.txd`, `.dff`, or `.cs` script crashes the game.

### Native PC Gameplay with CarlNX Debug Menu (`1080p Docked` @ `60 FPS`)

<p align="center">
  <img src="docs/images/ingame-debug-menu.png" alt="CarlNX PC Developer — Native 1080p Docked Gameplay with Debug Menu" width="960" />
  <br />
  <em>Native <code>carlnx_dev.exe</code> running in Docked <code>1920×1080</code> at 60 FPS on integrated Intel UHD Graphics with the built-in CarlNX Debug Menu (<code>F10</code> or <code>L3 + R3</code>) and real-time <code>128 MB</code> streaming pool telemetry.</em>
</p>

### Clean Handheld Viewport (`720p`)

<p align="center">
  <img src="docs/images/ingame-main-menu.png" alt="CarlNX PC Developer — Clean Handheld 720p Main Menu" width="840" />
  <br />
  <em>Clean native Handheld (<code>1280×720</code>) viewport with proportional 16:9 UI scaling.</em>
</p>

<details>
<summary><b>More Launcher Screenshots (Mods &amp; CLEO, Virtual SD &amp; Profile, Live Log)</b></summary>

<br />

<p align="center">
  <img src="docs/images/devstudio-mods-cleo.png" alt="CarlNX Dev Studio — Mods and CLEO Manager" width="920" />
  <br />
  <em><b>Mods &amp; CLEO</b> — Toggle individual <code>modloader/</code> packs and <code>cleo/</code> scripts, or flip everything off with <code>--no-mods</code> for clean-game comparison.</em>
</p>

<p align="center">
  <img src="docs/images/devstudio-virtual-sd-profile.png" alt="CarlNX Dev Studio — Virtual SD and Switch Profile" width="920" />
  <br />
  <em><b>Virtual SD &amp; Profile</b> — Configure Handheld/Docked presets, 30/60 FPS cap, streaming budget, case-sensitivity checks, optional <code>gta_sa.nro</code> parity check, and CLI flags.</em>
</p>

<p align="center">
  <img src="docs/images/devstudio-live-log.png" alt="CarlNX Dev Studio — Live Log Console" width="920" />
  <br />
  <em><b>Live Log</b> — Real-time filtered log viewer with tag chips, text search, copy/save controls, and post-crash report capture.</em>
</p>

</details>

---

## Overview

**CarlNX PC Developer** is a native desktop environment built for **CarlNX modders, testers, and players**.

Instead of constantly swapping microSD cards, dumping `prod.keys`, or wrestling with Switch emulators just to verify a skin, texture pack, CLEO script, or UI tweak, you can run the exact same `sa_modern` / CarlNX codebase natively on Windows under Switch-accurate constraints. And if you simply want a lightweight, modern, portable way to play *GTA: San Andreas* on a laptop or Windows handheld (like an ROG Ally) with 16:9 widescreen, 60 FPS, and gamepad support, you can jump right in too.

---

## Quick Start (Portable Release — Coming Soon)

> [!IMPORTANT]
> **Strictly BYOA (Bring Your Own Assets).**
> Zero copyrighted Rockstar Games / Take-Two Interactive game files, executables, `.nsp` packages, or `prod.keys` are distributed here or in Releases. You must supply your own legally obtained **GTA: San Andreas PC v1.0** folder. Your original game folder is treated as **strictly read-only** and will never be modified.

1. Download and extract the portable `CarlNX-PC-Developer-win64.zip` package to a short folder path (for example `C:\Games\CarlNX-PC-Developer\`).
2. Launch **`CarlNXDevStudio.exe`**.
   - *Note:* The binaries are not code-signed, so Windows SmartScreen may show a warning on first run — click **More info → Run anyway**.
3. On the setup screen, point **Game Folder** to your clean **GTA: San Andreas PC v1.0** directory.
4. *(Optional)* Drop mods into `virtual_sd/switch/CarlNX/modloader/` or `.cs` scripts into `virtual_sd/switch/CarlNX/cleo/` using the quick folder buttons.
5. Pick **Handheld (`720p`)** or **Docked (`1080p`)**, press **Launch Game**, and play — press **`F10`** (or **`L3 + R3`** on a gamepad) anytime to open the CarlNX Debug Menu.

---

## Features

- **Switch Target Profiles:** Instant switching between **Handheld (`1280×720`)** and **Docked (`1920×1080`)**, `30` / `60` FPS limiter, and CarlNX proportional **16:9 Widescreen** HUD, radar, and menu scaling.
- **GLES2 Parity via ANGLE (`D3D11`):** Runs the `ES2Shader` renderer path using bundled ANGLE (`libEGL.dll` + `libGLESv2.dll`) so shader quirks and texture issues surface on PC before hitting real Switch hardware — while staying super lightweight even on integrated Intel UHD / HD graphics.
- **Strict `128 MB` Streaming Budget:** Enforces CarlNX's Switch streaming memory cap (configurable in the profile tab) and names the specific mod files responsible when pool limits are exceeded.
- **Virtual SD Mapping (`CarlNXVirtualFS`):** Maps `sdmc:/switch/CarlNX/...` (`user/`, `modloader/`, `cleo/`) cleanly to a local workspace folder while keeping your vanilla GTA: SA folder read-only. Includes **Windows case-sensitivity auditing** (`--case-audit` / `--case-strict`) to catch filename-casing bugs that work on NTFS but fail on Switch.
- **Crash-Resilient Live `carlnx.log` Console:** Because `CarlNXDevStudio.exe` wraps `carlnx_dev.exe` externally, engine crashes never close your console — leaving the exit code, last log lines, and full crash report intact so you can disable the culprit mod right from the launcher.
- **Modder & Developer Tooling:**
  - Built-in **CarlNX Debug Menu** (`F10` / `L3 + R3`) with live FPS, resolution, GPU, RAM, and streaming pool readout.
  - Full **Gamepad Parity** (`Modern` / `PS2 Classic` layouts), mouse-as-touch for Handheld menus/map, keyboard/mouse Freecam, and PC keyboard cheat entry.
  - **Skin & TXD Inspector (`--inspect-txd`):** Logs loaded `.dff`/`.txd` assets, dimensions, memory footprint, and oversized/NPOT texture warnings.
  - **Optional `gta_sa.nro` Parity Check:** Import your Switch `gta_sa.nro` header (optional, never required) to verify version and SHA-256 parity against the PC engine.

### Mod Compatibility Scope

| Format | Status | Notes |
| :--- | :---: | :--- |
| **ModLoader Assets** (`.txd`, `.dff`, `.dat`, `.gxt`, `.ifp`, `.cfg`, `.ide`, `.ipl`) | **Supported** | Non-destructive overrides via `virtual_sd/switch/CarlNX/modloader/` with read-only vanilla game protection and `--no-mods` toggle |
| **CLEO Scripts** (`.cs`) | **Supported (Sandboxed)** | Runs from `virtual_sd/switch/CarlNX/cleo/`; unsafe 32-bit x86 memory opcodes (`0A8C`, `0AA5`) are safely blocked and logged |
| **Legacy 32-bit PC Plugins** (`.asi`) | **Not Supported** | Skipped safely with a warning — `.asi` plugins hook 32-bit x86 `gta_sa.exe` addresses and are incompatible with `x86_64` and Switch `ARM64` |

---

## Platform Support

| Platform | Target Milestone | Graphics Backend | Status |
| :--- | :---: | :--- | :--- |
| **Windows (`x86_64`)** | `v0.1.0` (`engine v0.8.1`) | GLES2 via ANGLE (`D3D11`) | **Implemented — Preparing Public Release** |
| **Linux (`x86_64`)** | `v0.3.0` | Native Mesa GLES2 | Planned *(Windows `.exe` can be tested via Proton in the meantime)* |
| **macOS (`ARM64` / `x86_64`)** | `v0.3.0` | GLES2 via ANGLE (`Metal`) | Planned |

---

## Architecture

CarlNX PC Developer uses a **two-process architecture** built from the shared CarlNX codebase:

1. **Engine (`carlnx_dev.exe`):**
   - `sa_modern` / CarlNX + **SDL2** + **OpenAL Soft** + **ANGLE GLES2 (`D3D11`)**, compiled with **MSYS2 `UCRT64`** (GCC + CMake + Ninja) to stay closely aligned with `devkitA64`.
   - Controlled via explicit CLI flags (`--game-dir`, `--virtual-sd`, `--profile`, `--fps-limit`, `--streaming-mb`, `--widescreen`, `--debug-menu`, `--inspect-txd`, `--case-audit`, `--case-strict`, `--no-mods`, `--log-stdout`).
2. **Workbench Launcher UI (`CarlNXDevStudio.exe`):**
   - Portable C++17 + **Dear ImGui 1.93.1** + **SDL3** with event-driven redraw (near-zero idle CPU/GPU usage).
   - Handles BYOA v1.0 checks, Virtual SD & mod/script scanning, profile management, child-process lifecycle, crash capture, and live log streaming.

See [`docs/CONCEPT.md`](docs/CONCEPT.md) and [`docs/pc-dev-studio.md`](docs/pc-dev-studio.md) for the full technical design, feature guards, and CLI contract.

To build both programs from source, see [`docs/building.md`](docs/building.md).

---

## Roadmap

| Milestone | Scope | Status |
| :--- | :--- | :---: |
| **PR 1: Desktop Baseline** | MSYS2 `UCRT64` Windows `x86_64` build, clean BYOA boot + OpenAL Soft audio | ✅ Done |
| **PR 2: Feature Guards, Virtual SD & Live Log** | Switch vs CarlNX-common macros, `CarlNXVirtualFS` + case-sensitivity auditing, non-blocking logger + `--log-stdout` | ✅ Done |
| **PR 3: ANGLE GLES2 & Switch Sim Profile** | Forced `ES2Shader` via ANGLE (`D3D11`), 720p/1080p presets, `128 MB` streaming cap, Widescreen 16:9 & Debug Menu | ✅ Done |
| **PR 4: Input Parity & Dev Inspector** | `SDL_GameController` parity, mouse-as-touch, Freecam KB/M, keyboard cheat entry, `--inspect-txd` | ✅ Done |
| **PR 5: ModLoader & CLEO Sandbox** | `modloader/` (8 file types) with read-only vanilla guard, sandboxed `cleo/` (`.cs`), `--no-mods` toggle, pool warnings | ✅ Done |
| **PR 6: Workbench Launcher UI & Portable `.zip`** | `CarlNXDevStudio.exe` (Dear ImGui 1.93.1 + SDL3), crash panel, strict allowlist `package.cmake`, bundled third-party licenses | ✅ Done |
| **Initial Public Release** | Final manual verification, public source sync, and Windows `x86_64` portable `.zip` release | 🚧 Up Next |
| **v0.3.0: Linux & macOS Support** | Native Mesa GLES2 (Linux / Steam Deck) & ANGLE Metal (macOS) builds + cross-platform packaging | 📋 Planned |

---

## Disclaimer & BYOA Policy

- **100% Free, Non-Commercial & Open-Source (`GPL-3.0-or-later`):** Never pay for CarlNX or CarlNX PC Developer.
- **No Piracy / No Game Assets:** Do not ask for or share copyrighted *GTA: San Andreas* files, ISOs, or Switch keys in Issues or Discord.
- Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive, or Nintendo. All trademarks belong to their respective owners.

---

## Credits & Community

- **Developers:** Holymagi & FuraHan
- **Base Decompilation:** `Almamu/sa_modern`
- **Special Thanks:** Poro, Makiii, wwwwwe4331
- **Main Nintendo Switch Port:** [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX)
- **Discord:** [discord.gg/zmZqHVWUhZ](https://discord.gg/zmZqHVWUhZ)
- **Support / Donate (Tako):** [tako.id/hananookleafproject/gift](https://tako.id/hananookleafproject/gift)

---

## License

Licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](LICENSE) and [`docs/third-party.md`](docs/third-party.md) for bundled third-party library licenses.
