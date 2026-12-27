# CarlNX PC Developer

**Native Windows (`x86_64`) Modding Workbench & Sandbox Launcher for [CarlNX](https://github.com/Holymagi/CarlNX)**

[![Status](https://img.shields.io/badge/Status-Planning%20%2F%20Pre--Alpha-orange)](#roadmap)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x86__64-0078D6)](#architecture)
[![Renderer](https://img.shields.io/badge/Renderer-GLES2%20(ANGLE%20%2F%20D3D11)-brightgreen)](#planned-features)
[![License](https://img.shields.io/badge/License-GPL--3.0--or--later-blue)](LICENSE)
[![BYOA](https://img.shields.io/badge/Assets-Strictly%20BYOA-lightgrey)](#disclaimer--byoa-policy)

> **Project Status:** Architecture & UI/UX blueprint finalized. Active implementation will begin right after **`CarlNX v0.8.1`** and **`v0.8.2` (PS2-style menus)** are completed on the main Switch repository so the PC engine stays 100% in sync.

<p align="center">
  <img src="docs/concept-ui.png" alt="CarlNX PC Developer UI Concept" width="850" />
  <br />
  <em>Early UI/UX Workbench Concept — see <a href="docs/CONCEPT.md">docs/CONCEPT.md</a> for the full technical blueprint and MVP refinements.</em>
</p>

---

## Overview

**CarlNX PC Developer** is a native Windows `x86_64` testing environment built specifically for **CarlNX modders and developers**. Instead of constantly swapping microSD cards, dumping `prod.keys`, or fighting Switch emulators just to test a texture pack, script, or UI tweak, you can run the exact same `sa_modern` / CarlNX codebase natively on PC under Switch-like constraints.

This repository hosts the **Modding Workbench Launcher UI**, packaging scripts, ANGLE bundling, and modder documentation. The core game engine (`carlnx_dev.exe`) remains in the upstream [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX) repository so Switch and PC builds never drift apart.

---

## Disclaimer & BYOA Policy

* **100% Free, Non-Commercial & Open-Source (`GPL-3.0-or-later`):** Never pay for CarlNX or CarlNX PC Developer.
* **Strictly BYOA (Bring Your Own Assets):** Zero copyrighted Rockstar Games / Take-Two Interactive game files, executables, `.nsp` packages, or `prod.keys` are hosted in this repository or in Releases. You must supply your own legally obtained **GTA: San Andreas PC v1.0** files.
* **No Switch Emulation:** Runs natively on Windows `x86_64` — no firmware, no `prod.keys`, and no `.nro` required for everyday mod testing.

---

## Planned Features

* **Switch Target Profiles:** Instant switching between **Handheld (`1280×720`)** and **Docked (`1920×1080`)** with CarlNX proportional 16:9 widescreen HUD/menu scaling.
* **GLES2 Parity via ANGLE (`D3D11`):** Forces the `ES2Shader` renderer path using prebuilt ANGLE (`libEGL.dll` + `libGLESv2.dll`) so shader quirks and texture format issues surface on PC before hitting real Switch hardware.
* **Strict `128 MB` Streaming Budget:** Enforces CarlNX's `128 MB` streaming memory cap instead of letting PC RAM mask out-of-memory crashes.
* **Virtual SD Mapping (`CarlNXVirtualFS`):** Maps `sdmc:/switch/CarlNX/...` (`user/`, `modloader/`, `cleo/`) transparently to a local workspace folder — complete with **automatic Windows case-sensitivity mismatch warnings** (`[WARN] [VirtualFS]`) to catch mods that work on Windows but break on Switch.
* **Crash-Resilient Live `carlnx.log` Console:** The Launcher UI runs as a separate wrapper process around `carlnx_dev.exe`. If a broken `.txd`, `.dff`, or script crashes the engine, the workbench stays alive with the last log lines, loaded asset trail, and exit code intact.
* **Modder & Developer Tooling:**
  * Built-in **CarlNX Debug Menu** (`L3 + R3`), gamepad parity (`MODERN` / `PS2 CLASSIC`), and mouse-simulated Handheld touch for Pause Map & Debug Menu.
  * **Skin & TXD Inspector (log-driven):** Tracks loaded `.dff`/`.txd` assets, dimensions, and warns about oversized textures.

### Mod Compatibility Scope

| Format | Target Support | Notes |
| :--- | :---: | :--- |
| **ModLoader Assets** (`.txd`, `.dff`, `.dat`, `.gxt`) | Planned | Tested via `virtual_sd/switch/CarlNX/modloader/` without overwriting vanilla files |
| **CLEO Scripts** (`.cs`) | Planned | Sandbox directory under `virtual_sd/switch/CarlNX/cleo/` |
| **Legacy 32-bit PC Plugins** (`.asi`) | **Not Supported** | `.asi` plugins hook 32-bit x86 `gta_sa.exe` memory addresses and are incompatible with `x86_64` and Switch `ARM64` |

---

## Architecture

CarlNX PC Developer uses a **two-process wrapper model** to keep the core engine clean and logs alive during crashes:

1. **Engine (`carlnx_dev.exe` — built from [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX)):**
   * C++98/C11 `sa_modern` + **SDL2** + **OpenAL Soft** + **ANGLE GLES2 (D3D11)** compiled with **MSYS2 `UCRT64` (GCC + CMake + Ninja)** to stay closely aligned with `devkitA64`.
   * Clean 720p/1080p game viewport controlled via CLI flags and `settings.ini`.
2. **Workbench Launcher UI (this repository):**
   * Manages BYOA validation, Virtual SD paths, Switch profile toggles, and mod scanning.
   * Launches `carlnx_dev.exe` as a child process and streams `stdout` / `carlnx.log` live into the dashboard console.

See [`docs/CONCEPT.md`](docs/CONCEPT.md) for the full technical blueprint, UI/UX refinements, and CLI contract.

---

## Roadmap

Development is split into incremental PRs starting after `CarlNX v0.8.2`:

| Milestone | Scope | Repository |
| :--- | :--- | :--- |
| **PR 1: Desktop Baseline & CI Fix** | MSYS2 `UCRT64` Windows `x86_64` build, green desktop CI, clean BYOA boot + OpenAL audio | `Holymagi/CarlNX` |
| **PR 2: Feature Guards, Virtual SD & Live Log** | Split Switch-hardware vs CarlNX-common macros, `CarlNXVirtualFS` + case-sensitivity warnings, non-blocking logger + `--log-stdout` | `Holymagi/CarlNX` |
| **PR 3: ANGLE GLES2 & Switch Sim Profile** | Force `ES2Shader` via ANGLE (`D3D11`), 720p/1080p presets, strict `128 MB` streaming cap, Widescreen 16:9 & Debug Menu | `Holymagi/CarlNX` |
| **PR 4: Input Parity & Dev Inspector** | `SDL_GameController` parity, mouse Handheld touch simulation, PC keyboard cheat entry, Skin/TXD load logging | `Holymagi/CarlNX` |
| **PR 5: ModLoader & CLEO Sandbox** | `modloader/` file-override layer (`.txd`, `.dff`, `.dat`, `.gxt`), OOM/texture warnings, `cleo/` (`.cs`) workspace hooks | `Holymagi/CarlNX` |
| **PR 6: Workbench Launcher UI & Portable `.zip`** | Dashboard GUI, mod/Virtual SD scanner, embedded live console, and automated CI release packaging (with SDL2/OpenAL/ANGLE DLLs) | `Holymagi/CarlNX-PC-Developer` |

---

## Related Links

* **Main Nintendo Switch Port:** [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX)
* **Upstream Decompilation Base:** `sa_modern`

---

## License

Licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](LICENSE) for details.
