# CarlNX PC Developer — Architecture & UI/UX Blueprint

> **Status:** PC Developer `1.0.0`, on the CarlNX `v1.0.0` engine (the Nintendo Switch release's). The engine and the launcher are for Windows (`x86_64`). Linux and macOS come after it. To build it, see [building.md](building.md).

## 1. Goals & Non-Goals

### Goals
* A native Windows `x86_64` workbench for testing skins, assets and scripts, with the same `sa_modern` / CarlNX engine code as on the Nintendo Switch.
* No microSD swapping, `prod.keys` or Switch emulator for daily mod and UI tests.
* Catch on the PC what fails on the Switch: the **128 MB streaming budget**, **GLES2 shader and texture limits**, **high-poly skins**, and **file names in the wrong case**.

### Non-Goals
* **No Switch emulation:** it never runs `.nro` files or HorizonOS services.
* **No 32-bit `.asi` plugins:** they patch addresses of the x86 `gta_sa.exe`, which neither `x86_64` nor the Switch's `ARM64` has.
* **No game files included:** bring your own GTA: San Andreas PC v1.0 (BYOA).

---

## 2. Two Versions

PC Developer and its engine are numbered apart, since a fix to the launcher isn't a new engine.

| | PC Developer | CarlNX engine |
| :--- | :--- | :--- |
| Now | `1.0.0` | `1.0.0` |
| CMake (`port/linux/CMakePresets.json`) | `CARLNX_PC_VERSION` | `GTASA_NRO_VERSION` |
| In `carlnx_dev.exe`'s version resource | `FileVersion`, `ProductVersion` | `EngineVersion` |
| Shown | the watermark `CARLNX PC DEVELOPER 1.0.0`, the Debug Menu, the `.zip`'s name | the log's first line, the benchmark's report |
| Compared with `gta_sa.nro` | never | always |

The launcher shows both next to its title. The game's log has both in one line: `[Boot] pc_version=1.0.0 engine_version=1.0.0 platform=windows-x86_64`.

The watermark is *Version Watermark* in the Debug Menu's Settings, on by default. It has no `BETA`: that is the Switch's, from `CARLNX_BETA_BUILD`, which is off here. Freecam's clean pictures and the benchmark don't have it.

---

## 3. Repositories & Two-Process Architecture

### Repositories
* **`Holymagi/CarlNX-PC-Developer`:** all the source of PC Developer: the engine (`carlnx_dev.exe`, C++98 and C11, built with `-DCARLNX_PC_DEV=ON`), the launcher, the packaging and the documents for modders, and the Windows `.zip` releases.
* **`Holymagi/CarlNX`:** the Nintendo Switch port and its `.nro` releases. The engine's code is the same in both, with the Switch's paths (`__SWITCH__`) kept here, so that changes can move between them.

### Two processes
1. **The launcher (`CarlNXDevStudio.exe`):**
   * checks the game's files, lists what's on the virtual SD, keeps the settings and starts `carlnx_dev.exe`;
   * shows its log as it's written. **When a mod crashes the game, the launcher stays**, with the last lines, the crash report and the exit code.
2. **The engine (`carlnx_dev.exe`):**
   * built with **MSYS2 `UCRT64`** (GCC, CMake, Ninja), close to the Switch's `devkitA64`;
   * draws at `1280×720` (Handheld) or `1920×1080` (Docked) with **SDL2, OpenAL Soft and ANGLE** (`libEGL.dll`, `libGLESv2.dll`, on Direct3D 11).

### Guards
[pc-dev-guards.md](pc-dev-guards.md) has the details.
* `CARLNX_PLATFORM_SWITCH` (the same as `__SWITCH__`): what needs HorizonOS or libnx, such as applets, the touch panel, HD Rumble, gyro, `swkbd`, the crash screen and SaltyNX. The upscaler too (section 5).
* `CARLNX_FEATURE_COMMON` (the Switch and PC Developer): widescreen, the Debug Menu, Freecam, the benchmark, Walkman, control layouts, the log, the audio fixes, VSync, the frame limiter and the render queue.
* `CARLNX_PC_DEV`: the PC's own, in `port/linux/platform/pc_dev/`: the virtual SD, `modloader/`, `cleo/`, the inspector, full screen and the command line.

---

## 4. Switch Parity

### Virtual SD & case audit
* `sdmc:/switch/CarlNX/...` is `<workspace>/virtual_sd/switch/CarlNX/...`: `user/` (saves, settings, log), `modloader/` and `cleo/`. The game's own folder is only read.
* Windows opens a file whatever the case of its name, and a Switch may not. The audit compares each name with the disk's:
  ```text
  [WARN] [VirtualFS] Case mismatch: requested 'models/Player.txd', disk has 'models/player.txd'
  ```
  With `--case-strict` a mod's file with a wrong name isn't used.

### Renderer
* The `ES2Shader` path, always on **ANGLE (Direct3D 11)**, never desktop OpenGL.
* **Dynamic `RenderQueue`:** the queue between the game and the drawing thread starts at 1 MB and grows for a skin that needs more, as on the Switch. The log says so, with the model's name.

### Memory
* **Streaming budget:** `128 MB` as on the Switch, or 50 to 256 MB with `--streaming-mb`. The log warns when it's nearly full or passed, and names the largest mods in it.

### Mods
* `modloader/`: a folder for each mod, whose files are read in place of the game's: `.txd .dff .dat .gxt .ifp .cfg .ide .ipl`, and whole `.img` archives such as `gta3.img`.
* `cleo/`: `.cs` scripts, in a runner of PC Developer's own.
* **TXD and DFF inspector (`--inspect-txd`):** each texture dictionary and model as it's loaded, with texture sizes, vertices, triangles, bones and its largest mesh, and a warning for what may be too much for the Switch.

---

## 5. What the v1.0.0 Engine Brought

| Feature | On the PC |
| :--- | :--- |
| **Audio in the rain** | Sound effects no longer go silent in the rain. The log has an `[Audio]` line with the sounds and channels in use |
| **VSync** | A row in the Advanced display page, `VSync` in `settings.ini` |
| **Frame limiter** | The Switch's new one, which makes up for a late frame by 2 ms at most. 30 or 60 FPS with `--fps-limit`, or the menu's |
| **Camera and aim sensitivity** | In Joypad Settings, for the gamepad's right stick. The mouse has its own |
| **Freecam** | A tripod (*Control CJ* mode: the camera stays, CJ walks), zoom and roll, and poses for CJ. It ends by itself before a save is written or the game restarts, so a save never has any of it |
| **Benchmark** | *Run Benchmark (5 Passes)* in the Debug Menu. Results are added to `virtual_sd/switch/CarlNX/carlnx_benchmark.txt`. They are this PC's, not a Switch's |
| **Upscaler** | **`SWITCH ONLY`** |

**Why the upscaler is `SWITCH ONLY`:** its shaders (AMD CAS, SGSR, FSR 1.0) need OpenGL ES 3.1, for `textureGather`. The engine's context on ANGLE's Direct3D 11 is OpenGL ES 3.0. So the row is in the Debug Menu, but always off, and the PC's picture has no upscaling filter. A mode in a `settings.ini` from a Switch is ignored and kept.

Also Switch-only: rumble, gyro, and the console's clocks, temperature and battery.

### Borderless full screen
`Alt+Enter` or `F11` in the game, *Borderless fullscreen* in the launcher, or `--fullscreen`. The game still draws at the profile's size, and that picture is scaled to the desktop. Nothing else changes: not the display's mode, the GL context, or memory use.

---

## 6. The Launcher

Four tabs, with no menu bar:
1. **Dashboard:** the game's files, active mods and the Switch profile, four quick toggles (*Debug Menu*, *Widescreen 16:9*, *Skin & TXD Inspector*, *Mods & Scripts*), the live log, and `LAUNCH NATIVE`.
2. **Mods & CLEO:** each `modloader/` folder with its switch, and the scripts.
3. **Virtual SD & Profile:** folders, 720p or 1080p, FPS, streaming budget, full screen, case audit, the command line, and *Switch parity*, which compares an optional `gta_sa.nro` with the **engine's** version. The `.nro` is never run.
4. **Live Log:** the whole log, with filters and search, to copy or save.

It names things as they are: *Streaming budget*, not VRAM; the PC's real GPU in the log, not a pretended Switch's. [pc-dev-studio.md](pc-dev-studio.md) has the rest.

---

## 7. Command Line (Launcher → `carlnx_dev.exe`)

The launcher only uses the command line, so the engine can be started and tested without it. The full list is in [pc-dev-guards.md](pc-dev-guards.md#command-line-options).

| Option | Example | What it does |
| :--- | :--- | :--- |
| `--game-dir=<path>` | `--game-dir="D:\Games\GTASA_v1.0"` | The clean PC v1.0 game's folder, only read |
| `--virtual-sd=<path>` | `--virtual-sd=".\virtual_sd"` | The folder that is `sdmc:/` |
| `--profile=<mode>` | `--profile=handheld` / `docked` | `1280×720` with touch in the menus, or `1920×1080` |
| `--streaming-mb=<n>` | `--streaming-mb=128` | The streaming budget, 50 to 256 MB |
| `--fps-limit=<n>` | `--fps-limit=60` | `30` or `60` |
| `--fullscreen` | `--fullscreen` | Starts in borderless full screen |
| `--widescreen=<0\|1>` | `--widescreen=1` | Proportional 16:9 HUD and menus |
| `--debug-menu` | `--debug-menu` | `F10` or `L3 + R3` opens the Debug Menu |
| `--inspect-txd` | `--inspect-txd` | The TXD and DFF inspector |
| `--case-audit[=full]` | `--case-audit` | Warns about names in the wrong case |
| `--case-strict` | `--case-strict` | Doesn't use a mod's file with such a name |
| `--no-mods` | `--no-mods` | The clean game, without `modloader/` and `cleo/` |
| `--log-stdout` | `--log-stdout` | The log on stdout too, for the launcher |
