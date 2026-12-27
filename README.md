# CarlNX PC Developer

**Native Windows (`x86_64`) Modding Workbench & Sandbox Launcher for [CarlNX](https://github.com/Holymagi/CarlNX)**

[![Status](https://img.shields.io/badge/Status-Blueprint%20%2F%20Pre--Alpha-orange)](#roadmap)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x86__64%20(Linux%2FmacOS%20v0.3.0)-0078D6)](#platform-support)
[![Renderer](https://img.shields.io/badge/Renderer-GLES2%20(ANGLE%20%2F%20D3D11)-brightgreen)](#planned-features)
[![License](https://img.shields.io/badge/License-GPL--3.0--or--later-blue)](LICENSE)
[![BYOA](https://img.shields.io/badge/Assets-Strictly%20BYOA-lightgrey)](#disclaimer--byoa-policy)

> **Project Status:** Architecture, CLI contract, and UI/UX concepts are finalized. Active development will begin right after **`CarlNX v0.8.1`** and **`v0.8.2` (PS2-style menus)** are completed on the main Nintendo Switch repository so the PC engine stays 100% in sync from day one.

<p align="center">
  <img src="docs/concept-ui.png" alt="CarlNX PC Developer — Modding Workspace Dashboard" width="900" />
  <br />
  <em>Modding Workspace Dashboard Concept — BYOA verification, active mod summary, Switch profile toggles, and embedded live <code>carlnx.log</code> console.</em>
</p>

---

## Gameplay & UI Demo Preview

CarlNX PC Developer runs the game engine (`carlnx_dev.exe`) and the Workbench Launcher as **two separate processes**. Modders get a clean native `720p`/`1080p` viewport while the live console stays alive even if a broken `.txd`, `.dff`, or `.cs` script crashes the game.

### 1. Native PC Gameplay (Clean Viewport + Live Workbench)

<p align="center">
  <img src="docs/concepts/05a-gameplay-non-debug.png" alt="CarlNX PC Developer — Native Gameplay Demo (Non-Debug)" width="960" />
  <br />
  <em>Left: Native <code>carlnx_dev.exe</code> (x86_64, GLES2 via ANGLE D3D11, Handheld 720p) with CarlNX proportional 16:9 HUD. Right: Modding Workbench with live <code>carlnx.log</code> telemetry.</em>
</p>

### 2. Native PC Gameplay with CarlNX Debug Menu (`PC` Mode)

<p align="center">
  <img src="docs/concepts/05b-gameplay-debug-menu.png" alt="CarlNX PC Developer — Native Gameplay Demo with CarlNX Debug Menu" width="960" />
  <br />
  <em>Real CarlNX Debug Menu (<code>L3 + R3</code>) running natively in <code>PC</code> mode — test skins, cheats, teleports, and missions directly on Windows without a Switch or emulator.</em>
</p>

### 3. Virtual SD Mapping & Switch Hardware Parity

<p align="center">
  <img src="docs/concepts/04-virtual-sd-profile.png" alt="CarlNX PC Developer — Virtual SD and Switch Target Profile" width="900" />
  <br />
  <em>Virtual SD (<code>sdmc:/switch/CarlNX/</code>) workspace mapping, automatic Windows case-sensitivity audit, 720p/1080p presets, strict <code>128 MB</code> streaming cap, and controller/touch parity.</em>
</p>

---

## Overview

**CarlNX PC Developer** is a native desktop testing environment built specifically for **CarlNX modders and developers**. Instead of constantly swapping microSD cards, dumping `prod.keys`, or fighting Switch emulators just to test a texture pack, CLEO script, or UI tweak, you can run the exact same `sa_modern` / CarlNX codebase natively on PC under Switch-like constraints.

This repository hosts the **Modding Workbench Launcher UI**, packaging scripts, ANGLE bundling, and modder documentation. The core game engine (`carlnx_dev.exe`) lives upstream in [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX) so Switch `.nro` and PC builds never drift apart.

---

## Disclaimer & BYOA Policy

- **100% Free, Non-Commercial & Open-Source (`GPL-3.0-or-later`):** Never pay for CarlNX or CarlNX PC Developer.
- **Strictly BYOA (Bring Your Own Assets):** Zero copyrighted Rockstar Games / Take-Two Interactive game files, executables, `.nsp` packages, or `prod.keys` are hosted in this repository or in Releases. You must supply your own legally obtained **GTA: San Andreas PC v1.0** files.
- **No Switch Emulation:** Runs natively on desktop hardware — no HorizonOS firmware, no `prod.keys`, and no `.nro` required for everyday mod testing.

---

## Planned Features

- **Switch Target Profiles:** Instant switching between **Handheld (`1280×720`)** and **Docked (`1920×1080`)** with CarlNX proportional 16:9 widescreen HUD/menu scaling.
- **GLES2 Parity via ANGLE (`D3D11`):** Forces the `ES2Shader` renderer path using prebuilt ANGLE (`libEGL.dll` + `libGLESv2.dll`) so shader quirks and texture format issues surface on PC before hitting real Switch hardware.
- **Strict `128 MB` Streaming Budget:** Enforces CarlNX's `128 MB` streaming memory cap instead of letting PC RAM mask out-of-memory crashes.
- **Virtual SD Mapping (`CarlNXVirtualFS`):** Maps `sdmc:/switch/CarlNX/...` (`user/`, `modloader/`, `cleo/`) transparently to a local workspace folder — complete with **automatic Windows case-sensitivity mismatch warnings** (`[WARN] [VirtualFS]`) to catch mods that load on Windows NTFS but fail on Switch.
- **Crash-Resilient Live `carlnx.log` Console:** Because the Launcher UI wraps `carlnx_dev.exe` externally, engine crashes never close the log window — leaving the last loaded `.dff`/`.txd` trail and exit code intact.
- **Modder & Developer Tooling:**
  - Built-in **CarlNX Debug Menu** (`L3 + R3`) with native `PC` telemetry status, gamepad parity (`MODERN` / `PS2 CLASSIC`), PC keyboard cheat entry (replaces `swkbd`), and mouse-simulated Handheld touch for Pause Map & Debug Menu.
  - **Skin & TXD Inspector (log-driven):** Tracks loaded `.dff`/`.txd` assets, dimensions, memory estimates, and warns about oversized textures.

### Mod Compatibility Scope

| Format | Target Support | Notes |
| :--- | :---: | :--- |
| **ModLoader Assets** (`.txd`, `.dff`, `.dat`, `.gxt`) | Planned | Non-destructive overrides via `virtual_sd/switch/CarlNX/modloader/` |
| **CLEO Scripts** (`.cs`) | Planned | Sandbox directory under `virtual_sd/switch/CarlNX/cleo/` |
| **Legacy 32-bit PC Plugins** (`.asi`) | **Not Supported** | `.asi` plugins hook 32-bit x86 `gta_sa.exe` addresses and are incompatible with `x86_64` and Switch `ARM64` |

---

## Platform Support

| Platform | Target Milestone | Graphics Backend | Status |
| :--- | :---: | :--- | :--- |
| **Windows (`x86_64`)** | `v0.1.0` – `v0.2.x` | GLES2 via ANGLE (`D3D11`) | Primary focus (starts after CarlNX `v0.8.2`) |
| **Linux (`x86_64`)** | `v0.3.0` | Native Mesa GLES2 | Planned |
| **macOS (`ARM64` / `x86_64`)** | `v0.3.0` | GLES2 via ANGLE (`Metal`) | Planned |

---

## Architecture

CarlNX PC Developer uses a **two-process wrapper model** with a **partial repository split**:

1. **Engine (`carlnx_dev.exe` — upstream in [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX)):**
   - C++98/C11 `sa_modern` + **SDL2** + **OpenAL Soft** + **ANGLE GLES2 (D3D11)** built with **MSYS2 `UCRT64` (GCC + CMake + Ninja)** to stay closely aligned with `devkitA64`.
   - Clean `720p`/`1080p` viewport controlled via explicit CLI flags and `settings.ini`.
2. **Workbench Launcher UI (this repository):**
   - Handles BYOA v1.0 verification, Virtual SD mapping, Switch profile toggles, and non-destructive mod scanning.
   - Spawns `carlnx_dev.exe` as a child process and streams `stdout` / `carlnx.log` live into the console.

See [`docs/CONCEPT.md`](docs/CONCEPT.md) for the full technical blueprint, guard macro separation, and Launcher → Engine CLI contract.

---

## Roadmap

Implementation starts right after `CarlNX v0.8.2` (PS2-style menus):

| Milestone | Scope | Repository |
| :--- | :--- | :--- |
| **PR 1: Desktop Baseline & CI Fix** | MSYS2 `UCRT64` Windows `x86_64` build, green desktop CI, clean BYOA boot + OpenAL audio | `Holymagi/CarlNX` |
| **PR 2: Feature Guards, Virtual SD & Live Log** | Split Switch-hardware vs CarlNX-common macros, `CarlNXVirtualFS` + case-sensitivity warnings, non-blocking logger + `--log-stdout` | `Holymagi/CarlNX` |
| **PR 3: ANGLE GLES2 & Switch Sim Profile** | Force `ES2Shader` via ANGLE (`D3D11`), 720p/1080p presets, strict `128 MB` streaming cap, Widescreen 16:9 & Debug Menu | `Holymagi/CarlNX` |
| **PR 4: Input Parity & Dev Inspector** | `SDL_GameController` parity, mouse Handheld touch simulation, PC keyboard cheat entry, Skin/TXD load logging | `Holymagi/CarlNX` |
| **PR 5: ModLoader & CLEO Sandbox** | `modloader/` file-override layer (`.txd`, `.dff`, `.dat`, `.gxt`), OOM/texture warnings, `cleo/` (`.cs`) workspace hooks | `Holymagi/CarlNX` |
| **PR 6: Workbench Launcher UI & Portable `.zip`** | Dashboard GUI, Virtual SD/mod scanner, embedded live console, and automated Windows CI `.zip` packaging (SDL2/OpenAL/ANGLE DLLs) | `Holymagi/CarlNX-PC-Developer` |
| **v0.3.0: Linux & macOS Support** | Native Mesa GLES2 (Linux) & ANGLE Metal (macOS) engine builds plus cross-platform Workbench packaging | Both repos |

---

## Related Links

- **Main Nintendo Switch Port:** [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX)
- **Technical Blueprint & CLI Contract:** [`docs/CONCEPT.md`](docs/CONCEPT.md)
- **Upstream Decompilation Base:** `sa_modern`

---

## License

Licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](LICENSE) for details.
