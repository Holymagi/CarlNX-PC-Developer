# CarlNX PC Developer — Architecture & UI/UX Blueprint

> **Status:** Implemented. The engine (`v0.8.1`) and the launcher are complete for Windows (`x86_64`), and their source is in this repository; the first public release is being prepared. Linux and macOS are planned for `v0.3.0`. To build it, see [building.md](building.md).

## 1. Goals & Non-Goals

### Goals
* Provide a native Windows `x86_64` modding workbench backed by the exact same `sa_modern` / CarlNX codebase used on Nintendo Switch.
* Eliminate the microSD swap loop, `prod.keys` requirement, and Switch emulator overhead for daily mod & UI testing.
* Catch Switch-specific failure modes early on PC: **128 MB streaming budget**, **GLES2 shader/texture quirks**, and **file path case-sensitivity mismatches**.

### Non-Goals
* **No Switch Emulation:** Does not execute `.nro` binaries or HorizonOS services.
* **No Legacy 32-bit `.asi` Support:** Old PC `.asi` plugins hook 32-bit x86 `gta_sa.exe` addresses and are fundamentally incompatible with `x86_64` and Switch `ARM64`.
* **No Bundled Game Assets:** Strictly BYOA (GTA: San Andreas PC v1.0).

---

## 2. Repository & Two-Process Architecture

### Repositories
* **`Holymagi/CarlNX-PC-Developer` (this repository):** The complete source of PC Developer: the C++98/C11 engine (`carlnx_dev.exe`, built with `-DCARLNX_PC_DEV=ON`), the Launcher GUI, the packaging scripts and modder docs, and the Windows `.zip` releases.
* **`Holymagi/CarlNX` (Switch):** The Nintendo Switch port and its `.nro` releases. Both share the same `sa_modern` / CarlNX engine code; the Switch paths (`__SWITCH__`) are kept here too, so that changes can move between the two.

### Two-Process Wrapper Model
1. **Workbench Launcher UI (`CarlNXDevStudio.exe`):**
   * Validates BYOA PC v1.0 assets, scans `virtual_sd/`, manages launch profiles, and spawns `carlnx_dev.exe` as a child process.
   * Captures `stdout` / `carlnx.log` in real time. **If a faulty mod crashes the game engine, the launcher stays alive** with the trailing asset log and exit code visible.
2. **Game Engine (`carlnx_dev.exe`):**
   * Compiled with **MSYS2 `UCRT64` (GCC + CMake + Ninja)** to stay closely aligned with `devkitA64`.
   * Renders a clean `1280×720` (Handheld) or `1920×1080` (Docked) viewport using **SDL2 + OpenAL Soft + prebuilt ANGLE (`libEGL.dll` / `libGLESv2.dll` on D3D11)**.

### Engine Guard Separation
The engine code separates platform-specific `libnx` hooks from shared CarlNX features ([pc-dev-guards.md](pc-dev-guards.md) has the details):
* `CARLNX_PLATFORM_SWITCH` (`__SWITCH__`): Title Takeover, `hidGetTouchScreenStates`, HD Rumble, `swkbd`, `__libnx_exception_handler`, SaltyNX shared memory.
* `CARLNX_FEATURE_COMMON` (Switch + `CARLNX_PC_DEV`): Proportional 16:9 Widescreen, Debug Menu, PS2 Menus (planned), Walkman Mode, Non-Blocking Logger, and `128 MB` Streaming Cap.

---

## 3. Switch Parity Simulation

### `CarlNXVirtualFS` & Case-Sensitivity Audit
* Maps `sdmc:/switch/CarlNX/...` transparently to `<workspace>/virtual_sd/switch/CarlNX/...` (`user/`, `modloader/`, `cleo/`).
* Because Windows NTFS is case-insensitive while Switch/HorizonOS paths can fail on case mismatch, `CarlNXVirtualFS` resolves the actual on-disk casing (e.g., via `FindFirstFileW` / `GetFinalPathNameByHandleW`) and emits:
  ```text
  [WARN] [VirtualFS] Case mismatch: requested 'models/Player.txd', disk has 'models/player.txd'
  ```

### Renderer & Memory Constraints
* **Renderer:** Forced `ES2Shader` path on OpenGL ES 2.0 via **ANGLE (D3D11)** — never permissive desktop OpenGL.
* **Streaming Pool:** Enforced `128 MB` budget matching Switch constraints, logging warnings when modded `.txd`/`.dff` assets approach or exceed safe limits.
* **Mod Scope:**
  * `modloader/`: file-override layer for `.txd`, `.dff`, `.dat`, `.gxt` (without modifying vanilla BYOA files).
  * `cleo/`: sandbox directory for `.cs` scripts.

---

## 4. UI/UX Blueprint (MVP Adjustments)

Based on the early workbench concept (`docs/concept-ui.png`), the MVP applies the following technical refinements:

* **Simplified Navigation (4 Core Sidebar Tabs):**
  1. `Dashboard (Quick Launch)` — BYOA status, active mods summary, Switch profile card, 4 quick toggles, embedded live log console, and `LAUNCH NATIVE` button.
  2. `Mods & CLEO` — Combined view for toggling `modloader/` packs and inspecting `cleo/` `.cs` scripts.
  3. `Virtual SD & Profile` — Folder path management, 720p/1080p preset, `128 MB` cap toggle, and controller/touch settings.
  4. `Live Log` — Full-height log viewer with `[INFO]` / `[WARN]` / `[ERROR]` filtering, search, and copy/export actions.
* **Removed Redundant Chrome:** Drop the classic top menu bar (`File | Edit | ...`); actions live in the sidebar and top-right utility buttons (`Refresh`, `Open Folder`, `Settings`).
* **Accurate Technical Labels:**
  * `Mods & Skins (modloader / cleo)` *(replaces `CarlNX-ASI`)*
  * `GLES2 (ANGLE / D3D11)` *(replaces `GLES2 (Mesa-GL)`)*
  * `Streaming Budget: 128 MB` *(replaces `VRAM Cap: 128 MB`)*
  * Real host GPU + streaming pool metrics in the console *(no synthetic CPU/RAM hardware spoofing)*
* **Log-Driven Skin & TXD Inspector (MVP):** Enabling the toggle passes `--inspect-txd` to the engine, streaming `.dff`/`.txd` load events, texture dimensions, memory estimates, and oversized-texture warnings directly into the Live Console without needing a separate 3D viewer window.

---

## 5. CLI Contract (`Launcher -> carlnx_dev.exe`)

The Launcher controls `carlnx_dev.exe` through explicit CLI flags so the engine stays decoupled and testable standalone from a terminal. The full list of current options is in [pc-dev-guards.md](pc-dev-guards.md#command-line-options); the main ones are:

| Flag | Example | Behavior |
| :--- | :--- | :--- |
| `--game-dir=<path>` | `--game-dir="D:\Games\GTASA_v1.0"` | Path to clean BYOA PC v1.0 game directory |
| `--virtual-sd=<path>` | `--virtual-sd=".\virtual_sd"` | Root folder mapped to `sdmc:/` |
| `--profile=<mode>` | `--profile=handheld` / `docked` | Sets target viewport (`1280×720` or `1920×1080`) and touch simulation |
| `--streaming-mb=<n>` | `--streaming-mb=128` | Enforces Switch streaming pool cap (MB) |
| `--fps-limit=<n>` | `--fps-limit=60` | Frame limiter (`30` or `60`) |
| `--fullscreen` | `--fullscreen` | Starts in borderless full screen, the picture scaled to the desktop; `Alt+Enter` or `F11` switches it in the game |
| `--widescreen=<0\|1>` | `--widescreen=1` | Enables/disables CarlNX proportional 16:9 HUD & menus |
| `--debug-menu` | `--debug-menu` | Enables CarlNX Debug Menu shortcut on boot |
| `--inspect-txd` | `--inspect-txd` | Enables verbose `.dff`/`.txd` load & texture-size warnings |
| `--case-audit` | `--case-audit` | Enables Windows case-sensitivity mismatch warnings in `CarlNXVirtualFS` |
| `--log-stdout` | `--log-stdout` | Mirrors non-blocking `carlnx.log` lines to `stdout` for the Launcher console |
