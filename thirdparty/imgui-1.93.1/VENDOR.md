# Dear ImGui 1.93.1 (vendored)

The UI of `CarlNXDevStudio.exe`, CarlNX PC Developer's launcher (`port/devstudio/`, `docs/pc-dev-studio.md`). Nothing of
it is in the game.

- **Upstream:** <https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz> (the release of 26 November 2026),
  sha256 `ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af`. GitHub makes the archive from the tag.
- **Our changes:** none; the files are byte for byte upstream's.
- **Taken:** the library, its SDL3 window and SDL_Renderer backends (`backends/`), and `LICENSE.txt`.
- **Left out:** the other backends, `imgui_demo.cpp`, `misc/`, the examples and the documentation.
- **Licence:** MIT (`LICENSE.txt`). The three `imstb_*.h` files are Sean Barrett's stb libraries, MIT or public domain.

`tools/vendor-thirdparty.py` re-creates this directory from the archive and diffs it.
