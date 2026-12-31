# CarlNXDevStudio.exe, CarlNX PC Developer's launcher (docs/pc-dev-studio.md). Its own program: it shares carlnx_dev.exe's
# command line and log lines, and one file of its code, pc_img.cpp, so that both say the same of a .img archive.
# port/linux/CMakeLists.txt adds it with -DCARLNX_PC_DEV=ON, so that one build makes both; the folder can move to a
# repository of its own with that file.
set(CMAKE_CXX_STANDARD 17)  # and no newer one, whose UTF-8 paths have another type
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The parts with no window, which the test has too. Only studio_win32.cpp is Windows'
add_library(devstudio_core STATIC src/studio_command.cpp src/studio_files.cpp src/studio_log.cpp src/studio_nro.cpp
            src/studio_scan.cpp src/studio_settings.cpp src/studio_win32.cpp ../linux/platform/pc_dev/pc_img.cpp)
target_compile_options(devstudio_core PRIVATE -Wall -Wextra)
target_compile_definitions(devstudio_core PUBLIC UNICODE _UNICODE)
target_link_libraries(devstudio_core PUBLIC version shell32)

# The UI: Dear ImGui (thirdparty/imgui-1.93.1), as it is, on SDL3's renderer. app.cpp has what the launcher does, the ui_
# files how it looks
pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
set(IMGUI ${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/imgui-1.93.1)
add_library(devstudio_imgui STATIC ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp
            ${IMGUI}/imgui_widgets.cpp ${IMGUI}/backends/imgui_impl_sdl3.cpp
            ${IMGUI}/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(devstudio_imgui SYSTEM PUBLIC ${IMGUI})
target_compile_options(devstudio_imgui PRIVATE -O2 -w)
target_compile_definitions(devstudio_imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS IMGUI_DISABLE_DEMO_WINDOWS
                           IMGUI_DISABLE_DEBUG_TOOLS IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS)
target_link_libraries(devstudio_imgui PUBLIC PkgConfig::SDL3)
add_library(devstudio_ui STATIC src/app.cpp src/ui_dashboard.cpp src/ui_log.cpp src/ui_mods.cpp src/ui_profile.cpp
            src/ui_script.cpp src/ui_setup.cpp src/ui_theme.cpp src/ui_views.cpp)
target_compile_options(devstudio_ui PRIVATE -Wall -Wextra)
target_link_libraries(devstudio_ui PUBLIC devstudio_core devstudio_imgui)

configure_file(studio.rc.in ${CMAKE_CURRENT_BINARY_DIR}/studio.rc @ONLY)
add_executable(CarlNXDevStudio WIN32 src/main.cpp ${CMAKE_CURRENT_BINARY_DIR}/studio.rc)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/studio.rc PROPERTIES OBJECT_DEPENDS
                            "${CMAKE_CURRENT_SOURCE_DIR}/carlnx.ico;${CMAKE_CURRENT_SOURCE_DIR}/studio.manifest")
target_compile_options(CarlNXDevStudio PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
target_link_libraries(CarlNXDevStudio PRIVATE devstudio_ui)
target_link_options(CarlNXDevStudio PRIVATE -municode)  # SDL_main.h's wWinMain

# fake_game.cpp is the game's stand-in, with the engine's own command-line parser
add_executable(devstudio_fake_game tests/fake_game.cpp tests/fake_game.rc ../linux/platform/pc_dev/pc_cli.cpp)
add_executable(devstudio_core_test tests/core_test.cpp tests/old_game.rc)
target_link_libraries(devstudio_core_test PRIVATE devstudio_core)
# the pages drawn off screen and clicked through, by SDL's software renderer
add_executable(devstudio_ui_test tests/ui_test.cpp)
target_link_libraries(devstudio_ui_test PRIVATE devstudio_ui)
add_dependencies(devstudio_core_test devstudio_fake_game)
add_dependencies(devstudio_ui_test devstudio_fake_game)
foreach(program CarlNXDevStudio devstudio_fake_game devstudio_core_test devstudio_ui_test)
  set_target_properties(${program} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
add_test(NAME devstudio_core COMMAND devstudio_core_test)
add_test(NAME devstudio_ui COMMAND devstudio_ui_test)

# The portable folder and .zip, in the build folder's package/. Not a part of the usual build
get_filename_component(TOOLCHAIN_BIN ${CMAKE_CXX_COMPILER} DIRECTORY)
add_custom_target(pc-dev-package
  COMMAND ${CMAKE_COMMAND} -DBUILD=${CMAKE_BINARY_DIR} -DSOURCE=${ROOT} -DTOOLCHAIN=${TOOLCHAIN_BIN}/..
          -DSTRIP=${CMAKE_STRIP} -DVERSION=${CARLNX_PC_VERSION} -DENGINE_VERSION=${GTASA_NRO_VERSION}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/package/package.cmake
  DEPENDS gta_sa CarlNXDevStudio VERBATIM)
