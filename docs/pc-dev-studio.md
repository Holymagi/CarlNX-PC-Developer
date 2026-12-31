# PC Developer: the launcher and the package

`CarlNXDevStudio.exe` (`port/devstudio/`) starts `carlnx_dev.exe`, shows its log, and stays when it crashes. The build
with `-DCARLNX_PC_DEV=ON` makes both, in the build folder.

## Two programs

The launcher shares one file of code with the game, `pc_img.cpp` (a `.img` archive's list of files). It needs three things
of `carlnx_dev.exe`, and a new engine that keeps them works with an old launcher:

- the command line ([pc-dev-guards.md](pc-dev-guards.md#command-line-options)). Options a launcher doesn't know go in its
  *Extra options* field, and are given to the game as they are;
- the log's lines on stdout (`--log-stdout`): `[00:01.234] [WARN] [Mods] text`. A line of another form is shown too, as
  *Other*;
- the exit code: 0 is a normal end, 1 a start that failed, 2 an option it doesn't take, anything else a crash.

Two versions are in its version resource (`platform/pc_dev/version.rc.in`), so the launcher shows them without starting
the game: PC Developer's own (`ProductVersion`, from `CARLNX_PC_VERSION`) and the CarlNX engine's (`EngineVersion`, from
`GTASA_NRO_VERSION`). An engine up to v0.8.1 has one number only, which is then the engine's.

## Files

| | |
|---|---|
| `src/studio_*.cpp` | the parts with no window: settings, command line, log, scans, `.nro` header. `studio_win32.cpp` is the only one with `<windows.h>` |
| `src/app.cpp` | what the launcher knows and does, with nothing of how it's drawn |
| `src/ui_*.cpp` | the pages, with Dear ImGui (`thirdparty/imgui-1.93.1`); `ui_theme.cpp` has the colours and widgets |
| `src/main.cpp` | the window, with SDL3. It draws only when something happened |
| `tests/` | `devstudio_core` and `devstudio_ui`, with `fake_game.cpp` as the game; it has the engine's own option parser |
| `package/` | the portable package |

Fonts are Windows' own (Segoe UI, Segoe MDL2 Assets, Cascadia Mono or Consolas), read where they are.

## What it does

- **First start:** asks for the game's folder and the virtual SD. The game's folder is only read. A missing file the game
  needs stops the launch; a `gta_sa.exe` of another size than v1.0's, or mods left in the folder, are only warned about.
- **Settings** are in `CarlNXDevStudio.ini` next to it. It never writes the game's (`gta_sa.set`, `settings.ini`). A
  virtual SD inside the launcher's folder is kept as a relative path, so the folder can be moved.
- **A mod's switch** renames its folder: one whose name starts with a dot is off, for the engine too. Not while the game
  runs. *Mods & Scripts* off is `--no-mods`, and renames nothing.
- **Stop** closes the game's window, as its X does. If it's still there after four seconds, *Force stop* is offered, and
  asks first. Closing the launcher while the game runs asks whether to close the game too.
- **A crash** shows the exit code, the lines before it and the `[FATAL]` report, to copy or save. The packaged game has no
  symbols; the build's has: `addr2line -f -C -e build/pc-dev/carlnx_dev.exe 0x14000887a` with the report's *image*
  address, of the same build.
- **`gta_sa.nro`** is optional. *Import from file* copies the Switch's to the virtual SD and shows its version and SHA-256
  next to the CarlNX engine's version, not PC Developer's. Only its headers are read. Nothing needs it, and it isn't in
  the package.
- **Paths:** the game's own buffers have 80 characters, so for a longer path the launcher gives it the short (8.3) form.
  Where Windows has none, it says so.

Keys: F5 launches, Shift+F5 stops, Ctrl+1 to Ctrl+4 are the tabs, Ctrl+F searches the log.

Not in it yet: checking for updates, and exporting to a microSD card.

## Testing it

`ctest` has both tests. `devstudio_ui_test <folder>` also saves a picture of each page there. For the whole program,
`CARLNX_STUDIO_TEST=<file>` makes it do the lines added to that file (`src/ui_script.h`), as `GTASA_PORT_TEST_PAD` does for
the game, which gets that variable through the launcher.

## The package

    cmake --build --preset pc-dev --target pc-dev-package

makes `build/pc-dev/package/CarlNX-PC-Developer/` and `CarlNX-PC-Developer-v<CARLNX_PC_VERSION>-win64.zip`: both programs without
symbols, the DLLs, the licences, a short README and an empty virtual SD.

`package/package.cmake` has the list of all that can be in it. It compares the folder before and after, and then the
`.zip`, with that list, and stops at anything else: a save, a log, settings, an `.nro`, a file of the game's. It deletes
nothing, so whoever played in that folder moves their files first. A DLL that a newer MSYS2 adds stops it too, until it's on
the list with its licence.

Publishing the `.zip` needs the source of that build to be public (GPL-3.0), and the LGPL libraries in it (OpenAL Soft,
libiconv) stay separate DLLs.
