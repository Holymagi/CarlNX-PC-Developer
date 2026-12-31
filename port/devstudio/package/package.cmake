# CarlNX PC Developer's portable folder and .zip (docs/pc-dev-studio.md):
#   cmake -DBUILD=<build folder> -DSOURCE=<source tree> -DTOOLCHAIN=<ucrt64> -DSTRIP=<strip>
#         -DVERSION=<PC Developer's> -DENGINE_VERSION=<CarlNX's> -P package.cmake
#
# Only what is listed here can be in it. The folder and then the .zip are compared with the list, and a file that isn't on
# it (a save, a log, settings, an .nro, anything of the game's) stops the packaging: nothing is sorted out or deleted,
# since somebody may have started the packaged launcher and played in that folder.
cmake_minimum_required(VERSION 3.21)
foreach(needed BUILD SOURCE TOOLCHAIN STRIP VERSION ENGINE_VERSION)
  if(NOT ${needed})
    message(FATAL_ERROR "package.cmake: -D${needed}= is needed")
  endif()
endforeach()

set(name CarlNX-PC-Developer)
set(root ${BUILD}/package)
set(out ${root}/${name})
set(zip ${root}/${name}-v${VERSION}-win64.zip)

# --- the list: "path in the package|where it is"
set(programs CarlNXDevStudio.exe carlnx_dev.exe)  # stripped
set(dlls
  SDL2.dll SDL3.dll libEGL.dll libGLESv2.dll libgcc_s_seh-1.dll libiconv-2.dll libogg-0.dll libopenal-1.dll
  libstdc++-6.dll libvorbis-0.dll libvorbisfile-3.dll libwinpthread-1.dll zlib1.dll)
set(licences ${TOOLCHAIN}/share/licenses)
set(texts
  "LICENSE.txt|${SOURCE}/LICENSE"
  "NOTICE.md|${SOURCE}/NOTICE.md"
  "CREDITS.md|${SOURCE}/CREDITS.md"
  "licenses/THIRD-PARTY.txt|${CMAKE_CURRENT_LIST_DIR}/THIRD-PARTY.txt"
  "licenses/SDL3.txt|${licences}/SDL3/LICENSE.txt"
  "licenses/SDL2-compat.txt|${licences}/sdl2-compat/LICENSE.txt"
  "licenses/ANGLE.txt|${licences}/angleproject/LICENSE"
  "licenses/OpenAL-Soft-LGPL-2.0.txt|${CMAKE_CURRENT_LIST_DIR}/openal-soft-COPYING.txt"
  "licenses/OpenAL-Soft-PFFFT.txt|${CMAKE_CURRENT_LIST_DIR}/openal-soft-LICENSE-pffft.txt"
  "licenses/OpenAL-Soft-fmt.txt|${CMAKE_CURRENT_LIST_DIR}/fmt-LICENSE.txt"
  "licenses/OpenAL-Soft-GSL.txt|${CMAKE_CURRENT_LIST_DIR}/gsl-LICENSE.txt"
  "licenses/libogg.txt|${licences}/libogg/COPYING"
  "licenses/libvorbis.txt|${SOURCE}/thirdparty/libvorbis-1.3.7/COPYING"
  "licenses/zlib.txt|${licences}/zlib/LICENSE"
  "licenses/libiconv-LGPL-2.1.txt|${licences}/libiconv/COPYING.LIB"
  "licenses/GCC-runtime-GPL-3.0.txt|${licences}/gcc/COPYING3"
  "licenses/GCC-runtime-exception.txt|${licences}/gcc/COPYING.RUNTIME"
  "licenses/winpthreads.txt|${licences}/libwinpthread/COPYING"
  "licenses/Dear-ImGui.txt|${SOURCE}/thirdparty/imgui-1.93.1/LICENSE.txt"
  "licenses/libpng.txt|${SOURCE}/thirdparty/libpng-1.0.12/LICENSE"
  "licenses/zlib-1.1.3.txt|${SOURCE}/thirdparty/zlib-1.1.3/README"
  "licenses/libjpeg.txt|${SOURCE}/thirdparty/jpeg-6b/README"
  "licenses/SilentPatch.txt|${SOURCE}/thirdparty/silentpatch/LICENSE")
set(empty virtual_sd/switch/CarlNX/cleo virtual_sd/switch/CarlNX/modloader virtual_sd/switch/CarlNX/user)

set(expected README.txt ${programs} ${dlls} ${empty})
foreach(text ${texts})
  string(REGEX REPLACE "[|].*" "" to "${text}")
  list(APPEND expected ${to})
endforeach()
foreach(path ${expected})  # and the folders on the way
  get_filename_component(folder ${path} DIRECTORY)
  while(folder)
    list(APPEND expected ${folder})
    get_filename_component(folder ${folder} DIRECTORY)
  endwhile()
endforeach()
list(REMOVE_DUPLICATES expected)
list(SORT expected)

# what's in the folder and isn't on the list, or the other way around
function(compare found what)
  set(strange ${found})
  list(REMOVE_ITEM strange ${expected})
  if(strange)
    list(JOIN strange "\n  " strange)
    message(FATAL_ERROR "${what} has what isn't on package.cmake's list, so nothing was packaged. Move it away if it's "
                        "yours:\n  ${strange}")
  endif()
  if(ARGN)
    return()
  endif()
  set(absent ${expected})
  list(REMOVE_ITEM absent ${found})
  if(absent)
    message(FATAL_ERROR "${what} lacks: ${absent}")
  endif()
endfunction()

file(GLOB_RECURSE found LIST_DIRECTORIES true RELATIVE ${out} ${out}/* ${out}/.*)
compare("${found}" "${out}" "before")
# a DLL that a newer toolchain needs has to be put on the list, with its licence
file(GLOB built RELATIVE ${BUILD} ${BUILD}/*.dll)
list(REMOVE_ITEM built ${dlls})
if(built)
  message(FATAL_ERROR "The build has DLLs that aren't on package.cmake's list: ${built}")
endif()

# --- the folder
file(MAKE_DIRECTORY ${out}/licenses)
foreach(folder ${empty})
  file(MAKE_DIRECTORY ${out}/${folder})
endforeach()
foreach(program ${programs})
  execute_process(COMMAND ${STRIP} -o ${out}/${program} ${BUILD}/${program} COMMAND_ERROR_IS_FATAL ANY)
endforeach()
foreach(dll ${dlls})
  file(COPY_FILE ${BUILD}/${dll} ${out}/${dll})
endforeach()
foreach(text ${texts})
  string(REPLACE "|" ";" pair "${text}")
  list(GET pair 0 to)
  list(GET pair 1 from)
  file(COPY_FILE ${from} ${out}/${to})
endforeach()
configure_file(${CMAKE_CURRENT_LIST_DIR}/README.txt.in ${out}/README.txt @ONLY NEWLINE_STYLE DOS)

file(GLOB_RECURSE found LIST_DIRECTORIES true RELATIVE ${out} ${out}/* ${out}/.*)
compare("${found}" "${out}")

# --- the .zip, and its own list
file(REMOVE ${zip})
execute_process(COMMAND ${CMAKE_COMMAND} -E tar cf ${zip} --format=zip ${name} WORKING_DIRECTORY ${root}
                COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${CMAKE_COMMAND} -E tar tf ${zip} OUTPUT_VARIABLE listing COMMAND_ERROR_IS_FATAL ANY)
string(REGEX REPLACE "\r?\n" ";" listing "${listing}")
set(inside)
foreach(path ${listing})
  string(REGEX REPLACE "/$" "" path "${path}")
  if(path STREQUAL name OR path STREQUAL "")
    continue()
  endif()
  string(REGEX REPLACE "^${name}/" "" path "${path}")
  list(APPEND inside ${path})
endforeach()
compare("${inside}" "${zip}")
file(SIZE ${zip} size)
file(SHA256 ${zip} hash)
math(EXPR size "${size} / 1024")
message(STATUS "${zip}: ${size} KB, SHA-256 ${hash}")
