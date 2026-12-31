| `--no-mods` | the clean game: neither `modloader` nor `cleo` is read (below); it has no value |
# PC Developer: guards and options

How CarlNX's own code is split between the Switch and the PC Developer build (`-DCARLNX_PC_DEV=ON`), what is still
Switch-only, and which PR is planned to move it. State as of the v1.0.0 engine.
The launcher and the package: [pc-dev-studio.md](pc-dev-studio.md).

## The guards

`port/linux/CMakeLists.txt` defines them.

| Guard | Defined for | Use it for |
| :--- | :--- | :--- |
| `CARLNX_PLATFORM_SWITCH` | the Switch (the same as `__SWITCH__`) | what needs HorizonOS or libnx: applets, `svcGetInfo`, HD rumble, the gyro, NWindow, SaltyNX |
| `CARLNX_FEATURE_COMMON` | the Switch and `CARLNX_PC_DEV` | CarlNX features that both should have |
| `CARLNX_PC_DEV` | the PC Developer build | the PC harness, in `port/linux/platform/pc_dev/` |

The plain Linux and macOS builds have none of the three. The first two are always defined where they apply, so
`#ifdef` is enough.

To move a feature to the PC: change its `#ifdef __SWITCH__` to `#ifdef CARLNX_FEATURE_COMMON`, and leave the calls into
libnx in an inner `#ifdef CARLNX_PLATFORM_SWITCH`. The Switch then compiles the same code as before.

PR 2 moved the log's lines and what they need, PR 3 and PR 4 the groups below, and the render queue's fix came
after PR 6. The v1.0.0 engine brought the last group. Every other `__SWITCH__` block is as it was.

## Moved in PR 3

| Group | Where | What stays on the Switch |
| :--- | :--- | :--- |
| Widescreen 16:9: HUD, menu, map and font scale | `Draw.cpp`, `dma.h`, `hud.cpp`, `Frontend.cpp`, `Radar.cpp`, `sprite2d.cpp` | nothing |
| Debug Menu, its overlay, telemetry and Freecam | `CarlNXDebugMenu.cpp`, `hud.cpp`, `Pad.cpp`, `cheat.h`, `clothes.cpp`, `streaming.cpp`, `Streaming.h`, `entryexits.cpp` | rumble, clocks, temperature and battery |
| Walkman | `CarlNXWalkman.cpp`, `AERadioTrackManager.cpp`, `AEVehicleAudioEntity.cpp`, `AEAmbienceTrackManager.cpp`, `AudioEngine.cpp`, `AEStreamThread.cpp` (`IsTrackLoading` only) | the stream thread that doesn't hold its lock while it decodes |

The PC has its own code for three more: the streaming limit (`pc_game.cpp`), the profiles' sizes and windows
(`pc_video.cpp`), and the menu's keyboard keys and texts.

The Switch has room for more entry exits than PC's 400 (`entryexits.h`). The PC build keeps 400, as the clean game has.

## Moved in PR 4

| Group | Where | What stays on the Switch |
| :--- | :--- | :--- |
| Control layouts (MODERN, PS2 CLASSIC), stick dead zone, triggers, remapping screen | `ControllerConfig.cpp`, `Pad.cpp`, `script5.cpp`, `event.cpp`, `osw_linux.cpp`, `window_sdl2.cpp`, `Frontend.cpp`, `Frontend_PC.cpp`, `Menus.cpp` | gyro and vibration with their menu rows; all pads merged into one; the control method forced to JOYPAD |
| Button prompt icons | `font.cpp`, `font.h`, `messages.cpp`, `hud.cpp`, `MenuSystem.cpp` | nothing |
| Small aiming fixes for a gamepad | `TaskPlayer.cpp`, `Weapon.cpp` | nothing |
| Touch in the menus, on the map and in the Debug Menu | `CarlNXTouch.cpp`, `Pad.cpp`, `Frontend.cpp`, `Frontend_PC.cpp` | the panel itself (`switch_boot.c`); the PC has the mouse (`pc_touch.cpp`) |
| The Debug Menu's cheat keyboard | `CarlNXDebugMenu.cpp` | `swkbd`; the PC has a box to type in (`pc_text_entry.cpp`) |

## Moved after PR 6

| Group | Where | What stays on the Switch |
| :--- | :--- | :--- |
| The render queue's limits (below) | `RenderQueue.cpp`, `RenderQueue.h`, `RQBuffer.cpp`, `RQES2Shader.cpp` | the long-frame tracer's timers |

The queue between the game and the drawing thread is 1 MB. A command larger than all of it, such as the vertices of a
modded skin, was copied past its end, and the game crashed in `RQVertexBuffer::Update`. Now the queue grows, and stays so:
`[WARN] [RenderQueue] grown from 1048576 to 1245184 bytes for a 1143824 byte command (model bmost, ID 15)`. The name is
the PC's only. If there is no memory for it, the log says so and the game stops before anything is overwritten. A shader's
first use could also pass the end of a nearly full queue, by up to 285 bytes; it asks for enough room now. A command that
still passes the end is an `[ERROR] [RenderQueue] OVERRUN` line. The Switch has had all this since v0.6.0.

## Moved with v1.0.0

What CarlNX v0.9.0 to v1.0.0 added on the Switch, shared since PC Developer has that engine.

| Group | Where | What stays on the Switch |
| :--- | :--- | :--- |
| Sound effects that went silent in the rain, bad volumes, the `[Audio]` line after `[Telemetry]` | `AEAudioHardwarePC.cpp`, `AESoundManager.cpp`, `AEWeatherAudioEntity.cpp`, `AEVehicleAudioEntity.cpp`, `AudioEngineInit_overlay.cpp`, `CarlNXAudioStats.h` | the beat header's cache (v0.7.0) |
| VSYNC in the Advanced display page (`VSync` in `settings.ini`) and the frame limiter that makes up for 2 ms at most | `Frontend_PC.cpp`, `Frontend.cpp`, `Menus.cpp`, `osw_linux.cpp` | nothing |
| CAMERA and AIM SENSITIVITY in Joypad Settings: the right stick's, not the mouse's | `Camera.cpp`, `osw_linux.cpp`, `Frontend_PC.cpp`, `Frontend.cpp`, `Menus.cpp` | controller type and its picture, vibration strength, gyro |
| Freecam's tripod, zoom and poses, and its end before a save or a restart | `CarlNXPose.cpp`, `Camera.cpp`, `PlayerPed.cpp`, `stuntjump.cpp`, `ControllerConfig.cpp`, `Game.cpp`, `PCSave.cpp` | nothing |
| Benchmark | `CarlNXBenchmark.cpp` | clocks, and where a frame's time went |

`pc_switch.cpp` answers for the console: `PortSwitchIsDocked` is true with `--profile=docked` only, and
`PortSwitchAwayCount` is always 0. The benchmark's report is `carlnx_benchmark.txt` in `virtual_sd/switch/CarlNX/`.

**The watermark** is `CARLNX PC DEVELOPER` with `CARLNX_PC_VERSION`, whatever `CARLNX_BETA_BUILD` is: that one is the Switch's.
*Version Watermark* in the Debug Menu's Settings turns it off (`ShowWatermark` in `settings.ini`). `GTASA_NRO_VERSION` is the
engine's version, in the log and in the benchmark's report.

## Still Switch-only

| Group | Where | Planned |
| :--- | :--- | :--- |
| User Tracks fixes and the stream thread's rework | `AEStreamThread.cpp`, `AEAudioHardwarePC.cpp`, `AEUserRadioTrackManager.cpp` | not planned yet |
| Rumble, gyro | `Pad.cpp`, `Weapon.cpp`, `Vehicle.cpp`, `Camera.cpp` | stays on the Switch |
| Boot, applet, crash screen, SaltyNX, SD paths, OpenAL Soft 1.21.1 work-arounds | `switch_*.c`, `osw_linux.cpp`, `paths.cpp`, `dsound_openal.cpp` | stays on the Switch |
| Upscaler (AMD CAS, SGSR, FSR 1.0) | `rwmbr_gl.cpp`, `rwmbr_os.cpp`, `upscale_glsl.h`, `RQES2Texture.cpp` | stays on the Switch (below) |
| Saves replaced by way of a backup | `PCSave.cpp`, `win32.cpp` | not needed: Windows replaces a file in one step |
| Built-in shader list, texture recycler, long-frame tracer | `osw_linux.cpp`, `RQES2Texture.cpp`, `rwmbr_gl.cpp` | not planned |

**The upscaler** has a stub on the PC: always OFF, and *SWITCH ONLY* in the Debug Menu. Its four shaders are
`#version 310 es`, for `textureGather`. The PC asks ANGLE for an ES 2 context, for the same shaders as the Switch's, and
gets ES 3.0 on Direct3D 11, which doesn't compile them. ES 3.1 there needs another kind of context for the whole game and a
GPU of feature level 11_0. A mode in a `settings.ini` from a Switch is ignored, and stays in the file.

## Gamepad, keyboard and mouse

- **The device in use** is the one used last. Prompts (icons or key names), the menus' footer and the camera's aiming
  follow it at once. It is for the session only: the menu's Configuration setting doesn't change with it. While a target
  is aimed at, and for a quarter of a second after a stick or button is let go, the device keeps its place.
- **Face buttons go by their place**, with the Switch's names and icons: A is the right one, B the lower one, X the
  upper one, Y the left one, whatever is printed on the pad. The Debug Menu does the same.
- **Start** is Esc: it opens the pause menu, and cancels.
- **CONTROL LAYOUT** (MODERN or PS2 CLASSIC) is in Controller Setup, **STICK DEADZONE** and the two sensitivities in Joypad Settings. With
  Configuration on JOYPAD, Redefine Controls is the Switch's remapping screen; on MOUSE + KEYS it is PC's, for the
  keyboard and mouse only. Layout, dead zone and remapping are saved in `settings.ini`, as on the Switch.
- The gamepad's bindings always come from the preset. The ones a PC `gta_sa.set` has are not used.
- **Touch**: with `--profile=handheld` the left mouse button is a finger on the Switch's 1280x720 panel, in the menus,
  on the map and in the Debug Menu. A tap picks, a drag moves a slider, a list or the map, and a long press on the map
  sets the waypoint. Pointing without pressing does nothing, as on the Switch. The wheel zooms the map in place of two
  fingers. In play the mouse is a mouse, and so it is everywhere with the other profiles.
- **The cheat box** (Debug Menu, "Enter PC Cheat Code") takes the letters and digits: Enter or A runs the code,
  Backspace deletes, Esc, B or Start leaves it. No key reaches the game while it is open.
- **Freecam** by keyboard: WASD or the arrows move, the mouse looks, E and Q go up and down, Shift is fast and Ctrl
  slow, Enter teleports CJ, F steps the world's speed, H turns the clean HUD on and off, Backspace leaves. The tripod is in the
  Debug Menu only.
- **Rumble and gyro** stay on the Switch.

`GTASA_PORT_TEST_PAD` (`docs/linux-port.md`) also takes a mouse in this build: `mouse <x> <y>`,
`mousemove <dx> <dy>`, `mousebutton <0 left, 1 right, 2 middle> <0|1>`, `mousewheel <notches> 0`.

## Command-line options

A wrong value ends the program with exit code 2 and a line on stderr. An unknown option is ignored, with a warning in
the log.

| Option | State |
| :--- | :--- |
| `--game-dir=<path>` (or `--data`) | works |
| `--virtual-sd=<path>` | works; without it, `virtual_sd` in the source tree for a build folder, else next to the program |
| `--case-audit`, `--case-audit=full` | works |
| `--case-strict` | works; turns the audit on |
| `--log-stdout` | works |
| `--profile=handheld` | 1280x720 in a window; no start-up dialog; widescreen on; the mouse is a finger in the menus |
| `--profile=docked` | 1920x1080 without a border on the whole desktop, scaled on a smaller one; no dialog; widescreen on |
| `--fullscreen` | starts in borderless full screen, as after Alt+Enter (below) |
| `--widescreen=0\|1` | over the profile's; without either, the menu's setting |
| `--fps-limit=30\|60` | until the menu's limit is changed; without it, the menu's |
| `--streaming-mb=<50 to 256>` | without it `StreamingBudgetMB` in `settings.ini`, else 128 |
| `--debug-menu` | F10 or L3 + R3 opens the Debug Menu; without it nothing does |
| `--inspect-txd` | each TXD and model is a line in the log, with its sizes and warnings (below) |

The profile, full screen, widescreen and FPS options are for the session: they are not written to `gta_sa.set` or `settings.ini`.

### A PC without an audio output

With no sound card, over some remote desktops or with the Windows Audio service off, OpenAL Soft has no device to open and
PC v1.0's game faults at the menu's first sound. Here the game goes on without sound: `dsound_openal.cpp` (`OpenSilent`)
mixes into memory, so sounds still start and end in time, and the log has `[OpenAL] WARN: this PC has no audio output`. An
output plugged in later is used from the next start.

### Borderless full screen

**Alt+Enter** or **F11** turns it on and off while the game runs, in play, in the menus and in the movies. The game doesn't
see those keys, so F11 can't be one of its controls. It's a window without a border on the whole desktop
(`SDL_WINDOW_FULLSCREEN_DESKTOP`), so the display's mode doesn't change and Alt+Tab works as usual.

Only the window changes. The game still draws at the profile's 1280x720 or 1920x1080, and that picture is scaled to the
desktop, with black bars where its aspect isn't 16:9. The GL context stays, and so do memory use and what a Switch would
show. The mouse and the handheld profile's finger follow the scaled picture.

Going back gives the window there was, in its old place. Where the profile fills the desktop by itself (docked on a 1920x1080
one), it's a window with a frame, made smaller to fit. The log has a `[Window]` line for each change. The switch isn't
remembered: the next start goes by `--fullscreen`, which is *Borderless fullscreen* in the launcher.

## Mods: the `modloader` folder

A folder in `virtual_sd/switch/CarlNX/modloader/` is a mod. Its files are read in place of the game's, which never
change. Only on the PC: the Switch's mods go through the plugins of `CarlNX-Mods`, and nothing here is in its build.

- **Types**: `.txd .dff .dat .gxt .ifp .cfg .ide .ipl`, and whole `.img` archives (below). A file replaces the game's
  whole: two mods' `handling.cfg` aren't merged. `.asi` (x86 code) and `.cs` (it goes in `cleo`) are named in the log and
  skipped.
- **Which file it replaces**: the longest end of its path that the game has (`Pack/data/maps/peds.ide`), else its name,
  if the game has it once. The files of `gta3.img`, `gta_int.img` and `cutscene.img`, and CJ's clothes in `player.img`,
  go by name. For the few names that are in `player.img` and in another archive, put the clothes' in a folder called
  `player.img`.
- **New files**: a `.dff` or `.txd` the game doesn't have is added, for a mod that has its `.ide` lines in one of the
  game's own `.ide` files. Clothes can only be replaced.
- **Two mods with the same file**: the last folder in alphabetical order is used, with a warning.
- **Off**: a folder whose name starts with a dot, or all of them, and `cleo`, with `--no-mods`.
- **The case audit** compares a mod's names with the game's. With `--case-strict` one that differs isn't used.

`[Mods]` in the log has each file with what it replaces, and why one isn't used. One over 8 MB has a warning: the clean
game's largest is 2.5 MB. For a whole archive that is about the files in it, not its own size.

### Whole `.img` archives

A mod can have its own `gta3.img`, `gta_int.img`, `cutscene.img`, `player.img`, `cuts.img`, `script.img` or
`carrec.img`. The game reads it in place of its own, from the mod's folder: nothing is unpacked or copied, and it can be
over 4 GB (`cuts.img` 2 GB). An archive of another name isn't used, nor `anim.img`, which the game never reads.

- **What goes first**: a mod's single file, then a mod's archive, then the game's. Of two mods with the same archive, the
  last folder's is used. Their files aren't merged.
- **A damaged one isn't used**: not `VER2`, cut short, a file past its end, or one that can't be opened. `[ERROR] [Mods]`
  says why, and the next mod's archive is read, else the game's own.
- **Without some of the game's files** it's used, with a warning that has their number and the first five names. The game
  may stop where it needs one. A mod's single file of that name fills the gap.
- **More than the game has room for**: its lists have fixed sizes (255 collision files, 256 `.ipl`, 550 clothes and so
  on). What doesn't fit is an `[ERROR]` line, and isn't used.
- **Changed without a rebuild**: some tools put a changed file at the archive's end. The game reads files that are next to
  each other in the list at once, and expects them next to each other in the archive too. Here such files are read one by
  one, from the right place. The Switch's game doesn't do that and can read the wrong data, so there is a warning:
  rebuild the archive in your `.img` tool.
- **The `.ipl` files in another order** have a warning too: a save has them by number, so one made with another archive
  may load the wrong parts of the map. The save's format never changes.

```
[INFO] [Mods] models/gta3.img <- Pack/models/gta3.img (whole archive: 16297 files, 7 of another size, 0 new, 0 missing)
[INFO] [CdStream] archive[9] is a mod's: modloader/Pack/models/gta3.img
```

With `--inspect-txd`, the line of a file in it ends with `, from modloader/Pack/models/gta3.img`. The case audit looks at
the archive's own name; the game doesn't go by the case of the names in it.

`pc_img.cpp` reads an archive's list of files, for the game and for the launcher. `tests/pc_dev_archives.cpp` reads one
of over 4 GB through the game's CD stream.

### The game's folder

**The game's folder is read only.** What would write, rename or delete in `--game-dir` fails, with
`[ERROR] [VirtualFS] Refused to write...` in the log. The virtual SD is the only place that is written, even when it is
inside the game's folder. If the game's files are on the virtual SD itself, only `user`, `modloader` and `cleo` are.

## Scripts: the `cleo` folder

The `.cs` files in `virtual_sd/switch/CarlNX/cleo/` start with a new game and after each load. This is a small runner of
its own (`pc_cleo.cpp`), not the CLEO 5 port that the Switch has as a plugin. **A script that runs here may still need a
test on a Switch, and one that stops here may work there.**

- **What works**: all of the game's own commands, and of CLEO 4's: numbers and bits (0A8E to 0A91, 0AEE, 0AEF, 0B10 to
  0B1D), functions and gosubs (0AA0, 0AA1, 0AB1, 0AB2), other scripts (0A92, 0A93, 0ABA), keys (0AB0), shared variables
  (0AB3, 0AB4), vehicles (0AB7, 0AB8, 0ABD to 0ABF, 0ADB), memory of its own (0AC8, 0AC9), text (0ACA to 0AD1, 0AD3),
  files (0A9A to 0A9E, 0AAB, 0AD5 to 0AD9, 0AE4, 0AE5) and `.ini` files (0AF0 to 0AF5).
- **What stops a script**, with `[ERROR] [CLEO] x.cs stopped at 0x0012, opcode 0A8C: ...` in the log: the 32-bit PC game's
  memory and code (0A8C, 0A8D, 0AA5 to 0AA8, pointers, DLLs), CLEO's audio streams, an unknown opcode, a jump out of the
  script, and a million commands with no wait. The game and the other scripts go on.
- 0AA9 (is the game's version the original) is false.
- **Files** are those of the `cleo` folder, as `CLEO\x.ini`. A path to anywhere else isn't opened.
- **Saves** never have these scripts in them, so 0A95 does nothing but say so. What a script did to the world is saved.
- `.asi` and `.cleo` files are named in the log and skipped.
- A crash's report names the script that was running, with its offset and opcode.

## The renderer

Always ANGLE on Direct3D 11 (`ANGLE_DEFAULT_PLATFORM` is overridden). With anything else the program ends with
`[FATAL] [Renderer]` and exit code 1. `[Renderer] EGL ...` in the log names what runs.

## The streaming pool

The limit is the Switch's kind: the game unloads the least used models to stay under it. Two warnings:

- `[Streaming] The pool is nearly full`: past 90 %, once, and again only after less than 75 %.
- `[Streaming] The pool is over its limit`: nothing more can be unloaded; every ten seconds at most, with a count.

If mods are in the pool, a second line says how much of it they are, and names the five largest.

The pool counts the files' sizes, as on the Switch, not the memory of the process (`process=` in `[Telemetry]`).

## The skin and TXD inspector

With `--inspect-txd`, each texture dictionary and model is a line in the log the first time the game loads it, as
`[Inspect] infernus.txd: 5 texture(s), 420 KB, vehicle infernus (ID 411)`. Peds, vehicles and weapons have a line for
each texture too: size, format, levels and memory. Files of their own, such as `hud.txd`, are there as well.
A mod's file ends with `, from modloader/Pack/infernus.txd`.

A model's line has its sizes: `[Inspect] DFF bmost.dff: ped, ID 15, 2490 KB, bmost.txd, 31541 vertices, 44987 triangles, 32
bones, largest mesh 1233 KB`. The vertices and triangles are of all its geometries. A mesh is a material's part of the
model, and its size is what the renderer sends for it: every vertex from the lowest to the highest number it uses, needed
or not.

`[WARN] [Inspect]` is for:

- a texture whose size isn't a power of two, or is over 1024 pixels (the clean game's own largest);
- a TXD that is damaged, or made for a console or a phone;
- a model on ID 273 or 289. The Debug Menu uses those two, which the clean game leaves empty, for its story characters,
  and turns them off if a mod has either;
- a skinned model (a ped or clothes) of over 10000 vertices or 15000 triangles. It's an estimate of what is a lot for the
  Switch, about five times the clean game's largest skin (2089 and 2704), not a measured limit;
- a mesh over 1 MB, which the render queue has to grow for. CarlNX before v0.6.0 and PC Developer before this fix crash;
- a model over 1 MB whose meshes take more than twice what its vertices need, because each mesh's are spread over the whole
  model. Sorting the vertices by material in the model editor makes it smaller and faster;
- a skin with more bones than the renderer can move on the GPU (128, or fewer on a weak one);
- a DFF that can't be read to its end, or isn't PC's. It isn't checked further.

None of the clean game's 15325 models in its archives has a warning.

The memory is that of the texture's data, with a palette's as 32-bit. Nothing is changed or refused.

## The case audit

Windows opens a file whatever the case of its name.

- **`modloader/`, `cleo/` and `user/`**: each wrong name is a `[WARN] [VirtualFS] Case mismatch` line, and with
  `--case-strict` the file isn't opened.
- **The game's own files**: the clean PC game itself asks for about 190 names in another case than the disk's, and the
  Switch build matches those without regard to case. They are only counted, in one line; `--case-audit=full` names them.
  Strict mode doesn't refuse them.

`settings.ini` and `carlnx.log` are opened before or outside this layer; the start-up check of the folder's layout
covers their names.

## The log

`user/carlnx.log`, with the last session's in `carlnx.prev.log`. A thread writes each line as it comes, so the lines
before a crash are kept, followed by `[FATAL] [CRASH]` with the exception and the callers. What goes to stderr is logged
as `[stderr]`, the game's own prints as `[print]`. With `--log-stdout`, stdout has the log's lines and nothing else.
