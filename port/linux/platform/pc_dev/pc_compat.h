// CarlNX PC Developer (CARLNX_PC_DEV, native Windows x86-64 on MinGW-w64): what the port's POSIX platform layer uses
// and Windows' C runtime doesn't have. platform.h includes it in the PC build only. The definitions are in
// pc_win32.cpp, the one file of the build that reads the real <windows.h>: every other unit has the port's stand-in
// (include/windows.h), so nothing here names a Win32 type.
#pragma once

#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>

#ifndef O_NONBLOCK
#define O_NONBLOCK 0  // a plain file's read never blocks (window_sdl2.cpp's test pad file)
#endif

extern "C" {
// POSIX's: a read at an offset. The file's own position moves, which the CD stream's reader doesn't use
ssize_t PortPcPread(int fd, void *buffer, size_t size, long long offset);
// rename() with POSIX's meaning, the file at the new name replaced (the C runtime's fails if there is one): 0, or -1
int PortPcRename(const char *from, const char *to);
// the folder's 8.3 path if it has a shorter one, else the path itself: false if it doesn't fit
bool PortPcShortPath(const char *path, char *out, unsigned size);
// the virtual SD's folder (pc_paths.cpp)
const char *PortPcVirtualSd();
// the folder carlnx_dev.exe is in
bool PortPcExeFolder(char *out, unsigned size);
// the name the disk has for the last part of `path` (a file or folder), in its own case: false if there is none
bool PortPcDiskName(const char *path, char *out, unsigned size);
// all of it on stdout, past the C runtime's buffer and locks: false once nobody can read it
bool PortPcWriteStdout(const char *text, unsigned size);
// the memory this process has of its own, and the PC's that is free and in all
bool PortPcMemory(double *processMB, double *freeMB, double *totalMB);
// an unhandled exception or an abort: the exception, the module and offset of each caller, and the game's state from
// `describe` (addr2line -e carlnx_dev.exe takes the "image" addresses), each line given to `say`, then `end` called
// (pc_log.h's, for carlnx.log). The process ends with the exception's code, for the launcher
void PortPcInstallCrashHandler(void (*describe)(char *text, unsigned size), void (*say)(const char *line),
                               void (*end)());
}

// the renderer's start folder (renderer/glue/rwmbr_os.cpp, a buffer of 1024 or more)
static inline char *realpath(const char *path, char *out) { return _fullpath(out, path, 1024); }
