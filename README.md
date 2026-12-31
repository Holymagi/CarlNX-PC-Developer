# CarlNX PC Developer

**A native Windows (`x86_64`) modding workbench for [CarlNX](https://github.com/Holymagi/CarlNX), the Nintendo Switch port of *GTA: San Andreas***

[![Release](https://img.shields.io/badge/Release-v1.0.0-brightgreen)](https://github.com/Holymagi/CarlNX-PC-Developer/releases)
[![Engine](https://img.shields.io/badge/Engine-CarlNX%20v1.0.0-00B894)](https://github.com/Holymagi/CarlNX/releases/tag/v1.0.0)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x86__64-0078D6)](#platform-support)
[![License](https://img.shields.io/badge/License-GPL--3.0--or--later-blue)](LICENSE)
[![BYOA](https://img.shields.io/badge/Assets-Strictly%20BYOA-lightgrey)](#disclaimer--byoa-policy)

Test skins, textures, archives and scripts on your PC, with the same engine and the same limits as on the Switch: no microSD swapping, no emulator, no `prod.keys`. It is made for modders, and you are just as welcome to only play the game with it.

**PC Developer `v1.0.0` is built directly on the engine of CarlNX Switch `v1.0.0`**, for 1:1 parity with what your mods meet on the console. The version before it, `v0.1.0`, had engine `v0.8.1`.

<p align="center">
  <img src="docs/images/devstudio-dashboard.png" alt="CarlNX Dev Studio: the dashboard" width="960" />
  <br />
  <em>The launcher, <code>CarlNXDevStudio.exe</code>: your game's files, your mods, the Switch profile, and the game's live log.</em>
</p>

---

## Download & Quick Start

> [!IMPORTANT]
> **Strictly BYOA (Bring Your Own Assets).** You need your own legally obtained, clean **GTA: San Andreas PC v1.0**. No game file is included, here or in the releases. Your game folder is only read, never changed.
>
> This is a native Windows program, **not a Switch emulator**. It needs no Switch, no `prod.keys` and no `.nro`.

| | |
| :--- | :--- |
| File | `CarlNX-PC-Developer-v1.0.0-win64.zip` (about 12.6 MB), on the [Releases page](https://github.com/Holymagi/CarlNX-PC-Developer/releases) |
| SHA-256 | `2b852a5f11527bd6ceda31b01eb5341ecb4b32a3bea4e1034abba61aba970a20` |

1. Extract the `.zip` to a folder with a short path, such as `C:\Games\`.
2. Start **`CarlNXDevStudio.exe`**. The programs aren't signed, so Windows SmartScreen may warn: **More info → Run anyway**.
3. Choose the folder of your clean **GTA: San Andreas PC v1.0**.
4. *(Optional)* Put mods in `virtual_sd\switch\CarlNX\modloader\`, a folder for each, and `.cs` scripts in `virtual_sd\switch\CarlNX\cleo\`.
5. Pick **Handheld** (`1280×720`) or **Docked** (`1920×1080`), and press **LAUNCH NATIVE**.

To check the download, in PowerShell:

```powershell
Get-FileHash .\CarlNX-PC-Developer-v1.0.0-win64.zip -Algorithm SHA256
```

| Key | In the game |
| :--- | :--- |
| `Alt+Enter` or `F11` | Borderless full screen, on and off |
| `F10` or `L3 + R3` | The Debug Menu: Freecam, the benchmark, spawner, teleports and more |

---

## What's in v1.0.0

### The CarlNX v1.0.0 engine

- **Audio in the rain:** sound effects no longer go silent in the rain. The log's `[Audio]` line shows the sounds and channels in use.
- **No audio device, no crash:** on a PC with no sound output, the game runs on in silence.
- **VSync** in the display's Advanced page, and the Switch's **new frame limiter** at 30 or 60 FPS.
- **Camera and aim sensitivity** for the gamepad's right stick, apart from the mouse's.
- **Freecam:** a tripod (the camera stays while CJ walks), zoom and roll, and poses for CJ. `F` steps the world's speed, and `H` turns the clean HUD on and off. It ends by itself before a save or a restart, so a save never has any of it.
- **Benchmark** in the Debug Menu, with its results in `carlnx_benchmark.txt`. They are your PC's, not a Switch's.
- **Dynamic `RenderQueue`:** it grows for a high-poly skin that needs more, and the log names the model.

### Modding

- **Whole `.img` archives in `modloader/`:** `gta3.img`, `player.img`, `cuts.img` and more are used in place of the game's own.
  - A loose file wins over the same file in a mod's `.img`, and that wins over the game's.
  - The `VER2` header and the file list are checked first. A damaged archive isn't used, and the log says why.
  - An archive that was changed but **not rebuilt** gets a warning, since the Switch can read the wrong data from it.
- **Sandboxed `cleo/`:** `.cs` scripts run in PC Developer's own runner, which stops a script that reaches for the 32-bit game's memory or code.
- **Skin & TXD Inspector** (`--inspect-txd`): texture sizes for each `.txd`, and vertices, triangles, bones and the largest mesh for each `.dff`, with a warning for what may be too much for the Switch.
- **Virtual SD:** `sdmc:/switch/CarlNX/` is a folder on your PC, with the same layout as on the microSD card.
- **Case audit** (`--case-audit`, `--case-strict`): finds file names in the wrong case, which Windows accepts and a Switch may not.
- **128 MB streaming budget**, as on the Switch. The log warns when it's nearly full, and names the largest mods in it.

### The launcher

- **The game runs in its own process.** If a mod crashes it, the launcher stays open with the last log lines, the crash report and the exit code.
- **Borderless full screen** by a switch in the launcher, `--fullscreen`, `Alt+Enter` or `F11`. The game still draws at the profile's size.
- **PC Developer's version and the engine's are shown apart.** An optional `gta_sa.nro` is compared with the **engine's** version. It is never run.

<details>
<summary><b>More screenshots</b></summary>

<br />

<p align="center">
  <img src="docs/images/devstudio-mods-cleo.png" alt="The launcher: Mods and CLEO" width="920" />
  <br />
  <em><b>Mods &amp; CLEO:</b> each mod with its own switch, and warnings for a heavy texture and for an archive that needs a rebuild.</em>
</p>

<p align="center">
  <img src="docs/images/devstudio-virtual-sd-profile.png" alt="The launcher: Virtual SD and Profile" width="920" />
  <br />
  <em><b>Virtual SD &amp; Profile:</b> folders, resolution, frame rate, streaming budget, full screen and checks.</em>
</p>

<p align="center">
  <img src="docs/images/devstudio-live-log.png" alt="The launcher: Live Log" width="920" />
  <br />
  <em><b>Live Log:</b> filters and search, to copy or save.</em>
</p>

<p align="center">
  <img src="docs/images/ingame-debug-menu.png" alt="The Debug Menu in the game, Docked 1920x1080" width="920" />
  <br />
  <em>The Debug Menu in the Docked profile (<code>1920×1080</code>), on integrated Intel UHD Graphics.</em>
</p>

<p align="center">
  <img src="docs/images/ingame-main-menu.png" alt="The main menu, Handheld 1280x720" width="840" />
  <br />
  <em>The main menu in the Handheld profile (<code>1280×720</code>).</em>
</p>

</details>

---

## Mod Compatibility

| Format | Works | Notes |
| :--- | :---: | :--- |
| `.txd` `.dff` `.dat` `.gxt` `.ifp` `.cfg` `.ide` `.ipl` | ✅ | In a folder for each mod in `modloader/` |
| `.img` | ✅ | Whole archives named as the game's. One with a new name isn't loaded |
| `.cs` (CLEO) | ✅ | In `cleo/`, sandboxed. A script that isn't supported is stopped, and the log says at which opcode |
| `.asi` | ❌ | 32-bit x86 code for the original `gta_sa.exe`: neither this program nor a Switch can run it |

`--no-mods`, or *Mods & Scripts* in the launcher, starts the clean game to compare with.

---

## Graphics

The game always draws with the Switch's shader path (`ES2Shader`), through **ANGLE on Direct3D 11**. Shader and texture problems can show up on the PC before they reach a Switch, and it stays light enough for laptops with integrated graphics.

**The Switch's upscaler is `SWITCH ONLY`.** Its shaders (AMD CAS, Snapdragon GSR, FSR 1.0) need OpenGL ES 3.1, and ANGLE gives this engine OpenGL ES 3.0 on Direct3D 11. Its row is in the Debug Menu, but always off. Rumble and gyro are the Switch's too.

---

## Platform Support

| Platform | Graphics | Status |
| :--- | :--- | :--- |
| **Windows** (`x86_64`) | ANGLE (Direct3D 11) | **`v1.0.0`** |
| **Linux** (`x86_64`) | Mesa GLES2 | Planned after `v1.0.0` |
| **macOS** | ANGLE (Metal) | Planned after `v1.0.0` |

---

## Documentation

| | |
| :--- | :--- |
| [`docs/CONCEPT.md`](docs/CONCEPT.md) | What PC Developer is, and how it is put together |
| [`docs/pc-dev-guards.md`](docs/pc-dev-guards.md) | Every command-line option, mods, archives and scripts in detail, and what stays on the Switch |
| [`docs/pc-dev-studio.md`](docs/pc-dev-studio.md) | The launcher and the package |
| [`docs/building.md`](docs/building.md) | Building both programs from source, with MSYS2 `UCRT64` |
| [`docs/third-party.md`](docs/third-party.md) | Other people's work in it, and its licences |

---

## Disclaimer & BYOA Policy

- **Free and open source.** Never pay for CarlNX or CarlNX PC Developer.
- **No piracy.** Don't ask for or share *GTA: San Andreas* files, ISOs or Switch keys in Issues or on Discord.
- Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive or Nintendo. All trademarks belong to their owners.

---

## Credits & Community

- **Developers:** Holymagi & FuraHan
- **Base Decompilation:** `Almamu/sa_modern`
- **Special Thanks:** Poro, Makiii, wwwwwe4331
- **Main Nintendo Switch Port:** [`Holymagi/CarlNX`](https://github.com/Holymagi/CarlNX)
- **Discord:** [discord.gg/zmZqHVWUhZ](https://discord.gg/zmZqHVWUhZ)
- **Support / Donate (Tako):** [tako.id/hananookleafproject/gift](https://tako.id/hananookleafproject/gift)

More in [CREDITS.md](CREDITS.md) and [NOTICE.md](NOTICE.md).

---

## License

**GNU General Public License v3.0 or later** (`GPL-3.0-or-later`): see [LICENSE](LICENSE). The licences of the bundled libraries are in [`docs/third-party.md`](docs/third-party.md).
