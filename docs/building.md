# Building CarlNX PC Developer

This repository has all the source of `carlnx_dev.exe` (the engine) and `CarlNXDevStudio.exe` (the launcher). One build
makes both. No game file is needed to build, only to play.

## Windows

1. Install [MSYS2](https://www.msys2.org/), and open its **UCRT64** shell (not MSYS, MINGW64 or devkitPro's).
2. Install the compiler and the libraries:

   ```sh
   pacman -S --needed git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,python,sdl2-compat,sdl3,angleproject,openal,libvorbis,libogg}
   ```

3. Clone into a folder **without spaces** in its path, and build:

   ```sh
   git clone https://github.com/Holymagi/CarlNX-PC-Developer.git
   cd CarlNX-PC-Developer/port/linux
   unset DEVKITPRO
   cmake --preset pc-dev
   cmake --build --preset pc-dev
   ```

Both programs and the DLLs they load are then in `build/pc-dev/`. Start `CarlNXDevStudio.exe` there, or the engine alone:

```sh
./carlnx_dev.exe --game-dir="D:/Games/GTASA_v1.0" --virtual-sd=./virtual_sd --profile=docked --log-stdout
```

The other options are in [pc-dev-guards.md](pc-dev-guards.md#command-line-options).

`unset DEVKITPRO` is for a PC that has devkitPro too, whose installer sets that variable for all of Windows: without the
`pc-dev` preset it would make this the Switch's build. On other PCs it does nothing.

## Versions

`port/linux/CMakePresets.json` has two, and a release changes only the one that moved:

| | Now | Where it is |
|---|---|---|
| `CARLNX_PC_VERSION` | `1.0.0` | PC Developer's: the watermark, both programs' properties, the `.zip`'s name |
| `GTASA_NRO_VERSION` | `1.0.0` | the CarlNX engine's: the log and `EngineVersion` in `carlnx_dev.exe`, which the launcher compares with a `gta_sa.nro` |

`CARLNX_BETA_BUILD` is `OFF`: the `BETA` watermark is the Switch's.

## Tests

```sh
ctest --test-dir build/pc-dev --output-on-failure    # from the repository's root
```

They need no game files.

## The portable .zip

```sh
cmake --build --preset pc-dev --target pc-dev-package    # from port/linux
```

makes `build/pc-dev/package/CarlNX-PC-Developer-v<version>-win64.zip`. The `licenses/` folder in it is put together from
MSYS2's packages, `port/devstudio/package/` and `thirdparty/`; the list is in
[THIRD-PARTY.txt](../port/devstudio/package/THIRD-PARTY.txt). See [pc-dev-studio.md](pc-dev-studio.md#the-package).

PC Developer 1.0.0 is built with GCC 16.2.0, SDL3 3.4.22, sdl2-compat 2.32.76, ANGLE 2.1.r25748, OpenAL Soft 1.25.2,
libvorbis 1.3.7, libogg 1.3.6 and zlib 1.4. A newer MSYS2 may add a DLL, and the packaging then stops until it's on
`package.cmake`'s list with its licence.

## Linux and macOS

`-DCARLNX_PC_DEV=ON` is Windows only for now, and so is the launcher (`studio_win32.cpp` is its one file with Windows
calls). Bringing both to Linux and macOS is planned for after 1.0.0, and help is welcome. The engine's own Linux and macOS
ports, without PC Developer's features, are in the same `port/linux/CMakeLists.txt`: [linux-port.md](linux-port.md) and
[macos-port.md](macos-port.md) are upstream sa_modern's documents about them, and may mention parts of it that aren't
here.

## Where things are

| | |
|---|---|
| `src/` | the game and RenderWare, from sa_modern and CarlNX |
| `port/linux/` | the build, the platform layer, the renderer and the audio. `platform/pc_dev/` is PC Developer's |
| `port/devstudio/` | the launcher and the package |
| `port/macos/`, `port/windows/` | sa_modern's other ports |
| `thirdparty/` | the libraries compiled in ([third-party.md](third-party.md)) |
| `tools/` | what the build runs, and small tools for working on the code |

The Switch's `.nro` is built from [Holymagi/CarlNX](https://github.com/Holymagi/CarlNX), not from here.
`#ifdef __SWITCH__` code is the same as there, so please keep it working.

## Before a pull request

- The game's and the engine's `.cpp` files are C++98 (`-std=gnu++98`): `NULL`, no `auto`, no `nullptr`. The launcher is C++17.
- PC Developer's own code goes in `port/linux/platform/pc_dev/` or under `CARLNX_PC_DEV`; [pc-dev-guards.md](pc-dev-guards.md) explains the guards.
- Never change how a save is laid out: saves are the original PC v1.0's.
- Never add a file of the game, of a mod, of the Switch's SDK, or a key.
