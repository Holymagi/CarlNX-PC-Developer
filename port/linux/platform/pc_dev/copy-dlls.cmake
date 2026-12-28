# CarlNX PC Developer: the DLLs carlnx_dev.exe loads from MSYS2's UCRT64 (SDL2, OpenAL Soft, ANGLE, the compiler's), put
# next to it, so that it starts from any shell and takes no other copy from the PATH.
#   cmake -DEXE=<exe> -DDLL_DIR=<ucrt64/bin> -P copy-dlls.cmake
if(POLICY CMP0207)
  cmake_policy(SET CMP0207 NEW)
endif()
get_filename_component(out ${EXE} DIRECTORY)
# loaded at run time, not imported: SDL's EGL, and the SDL3 that MSYS2's SDL2 (sdl2-compat) is a layer on
set(loaded ${DLL_DIR}/libEGL.dll)
if(EXISTS ${DLL_DIR}/SDL3.dll)
  list(APPEND loaded ${DLL_DIR}/SDL3.dll)
endif()
file(GET_RUNTIME_DEPENDENCIES EXECUTABLES ${EXE} LIBRARIES ${loaded}
     RESOLVED_DEPENDENCIES_VAR dlls UNRESOLVED_DEPENDENCIES_VAR missing
     # a build after the first finds each in both places: next to the exe and in UCRT64
     CONFLICTING_DEPENDENCIES_PREFIX both
     DIRECTORIES ${DLL_DIR}
     PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
     POST_EXCLUDE_REGEXES ".*[Ss][Yy][Ss][Tt][Ee][Mm]32.*")
if(missing)
  message(WARNING "carlnx_dev.exe's DLLs not found: ${missing}")
endif()
foreach(dll ${dlls} ${both_FILENAMES} ${loaded})
  # from UCRT64 always, not the copy already next to the exe
  get_filename_component(name ${dll} NAME)
  if(EXISTS ${DLL_DIR}/${name})
    file(COPY_FILE ${DLL_DIR}/${name} ${out}/${name} ONLY_IF_DIFFERENT)
  endif()
endforeach()
