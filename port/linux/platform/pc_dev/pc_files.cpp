// CarlNX PC Developer: the game's file calls on Windows, in place of win32.cpp. The Win32 subset the game's generic
// units call (include/windows.h: files, threads, semaphores, critical sections, the clock) is Windows' own here, from
// kernel32, so only what the port adds is left: the renamed C runtime calls (gtasa_linux_compat.h), COM's few names,
// and the interlocked adds, which are compiler intrinsics on x86-64 and not in kernel32.
//
// Paths go through ResolvePath, which is where CarlNXVirtualFS (pc_vfs.h) maps the virtual SD and checks their case: the
// C runtime's here, and the Win32 calls that take a path (windows.h gives those these names), which the streamed sounds,
// the user tracks' scan and the saves make.
#include <windows.h>

#include "../platform.h"

#include "pc_mods.h"
#include "pc_vfs.h"

#include <errno.h>
#include <io.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unistd.h>

// the compat header's renames are what this file implements
#undef fopen
#undef chdir
#undef mkdir
#undef CreateFileA
#undef DeleteFileA
#undef MoveFileExA
#undef FindFirstFileA
#undef GetFileAttributesA

// the stand-in's structures are given to the real kernel32: they must be its size
static_assert(sizeof(CRITICAL_SECTION) == 40, "CRITICAL_SECTION is Win64's");
static_assert(sizeof(WIN32_FIND_DATAA) == 320, "WIN32_FIND_DATAA is Win32's");
static_assert(sizeof(LARGE_INTEGER) == 8, "LARGE_INTEGER is Win32's");
static_assert(sizeof(SYSTEMTIME) == 16, "SYSTEMTIME is Win32's");
static_assert(sizeof(LONG_PTR) == sizeof(void *), "LONG_PTR holds a pointer");
static_assert(sizeof(DWORD) == 4, "DWORD is 32-bit");

extern "C" const IID IID_IUnknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
extern "C" const IID IID_IStream = {0x0000000C, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
// COM has nothing to start: the audio device (audio/dsound_openal.cpp) is a plain C++ object
extern "C" HRESULT WINAPI CoInitialize(LPVOID) { return S_OK; }
extern "C" void WINAPI CoUninitialize(void) {}

extern "C" LONG WINAPI InterlockedIncrement(LONG volatile *value) { return __sync_add_and_fetch(value, 1); }
extern "C" LONG WINAPI InterlockedDecrement(LONG volatile *value) { return __sync_sub_and_fetch(value, 1); }

// The game's path as the C runtime takes it, "sdmc:/" as the virtual SD's folder; empty, which nothing opens, if
// --case-strict refuses it. Windows matches the case and drops a component's trailing spaces and dots
// itself; the separators are made one kind, doubled ones ("User Tracks\\*.*") single, and a trailing one is dropped
// (stat fails on it), but a drive's ("C:/")
std::string ResolvePath(const char *path)
{
    std::string text = PortPcVfsMap(path ? path : ""), clean;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i] == '\\' ? '/' : text[i];
        // the first two may be a network path's
        if (c == '/' && i > 1 && !clean.empty() && clean[clean.size() - 1] == '/')
            continue;
        clean += c;
    }
    while (clean.size() > 1 && clean[clean.size() - 1] == '/' && clean[clean.size() - 2] != ':')
        clean.erase(clean.size() - 1);
    return PortPcVfsCheck(clean) ? clean : std::string();
}

// a file about to be read: the modloader folder's in its place, if a mod has it
static std::string Modded(const std::string &resolved)
{
    const std::string mod = resolved.empty() ? resolved : PortPcModsFile(resolved);
    return mod.empty() ? resolved : mod;
}

extern "C" {

// The C runtime's text mode (a mode with no 'b') drops the CR of each CR LF, as the game's parsers need
FILE *gtasa_fopen(const char *name, const char *mode)
{
    std::string resolved = ResolvePath(name);
    const bool writes = mode && strpbrk(mode, "wa+");
    const bool refused = writes && !resolved.empty() && !PortPcVfsWritable(resolved);
    if (!writes)
        resolved = Modded(resolved);
    FILE *file = resolved.empty() || refused ? NULL : fopen(resolved.c_str(), mode);
    if (!file) {
        const int error = refused ? EACCES : resolved.empty() ? ENOENT : errno;
        if (writes)
            PortSwitchLogError("[FS] fopen write failed (%s): %s -> %s (errno=%d: %s)", mode, name ? name : "(null)",
                               resolved.c_str(), error, strerror(error));
        else
            PortSwitchLogMissingFile(resolved.c_str(), error);
        errno = error;
    }
    return file;
}

int gtasa_chdir(const char *path) { return chdir(ResolvePath(path).c_str()); }
int gtasa_mkdir(const char *path, mode_t)
{
    const std::string resolved = ResolvePath(path);
    if (_access(resolved.c_str(), 0) != 0 && !resolved.empty() && !PortPcVfsWritable(resolved)) {
        errno = EACCES;
        return -1;
    }
    return mkdir(resolved.c_str());
}

// ---- the Win32 calls that take a path. A refused one is a file that isn't there ----

static bool Resolved(const char *path, std::string *resolved)
{
    *resolved = ResolvePath(path);
    if (!resolved->empty())
        return true;
    SetLastError(2);  // ERROR_FILE_NOT_FOUND
    return false;
}

static bool Writable(const std::string &resolved)
{
    if (PortPcVfsWritable(resolved))
        return true;
    SetLastError(5);  // ERROR_ACCESS_DENIED
    return false;
}

HANDLE WINAPI gtasa_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                DWORD disposition, DWORD flags, HANDLE templateFile)
{
    std::string path;
    HANDLE file = INVALID_HANDLE_VALUE;
    const bool writes = access != GENERIC_READ || disposition != OPEN_EXISTING;
    if (Resolved(name, &path) && !writes)
        path = Modded(path);
    if (!path.empty() && (!writes || Writable(path)))
        file = CreateFileA(path.c_str(), access, share, security, disposition, flags, templateFile);
    if (file == INVALID_HANDLE_VALUE && !(access & GENERIC_WRITE)) {
        const DWORD error = GetLastError();
        PortSwitchLogMissingFile(path.empty() ? name : path.c_str(), error == 2 || error == 3 ? ENOENT : EACCES);
        SetLastError(error);
    }
    return file;
}

BOOL WINAPI gtasa_DeleteFileA(LPCSTR name)
{
    std::string path;
    return Resolved(name, &path) && (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES || Writable(path)) &&
           DeleteFileA(path.c_str());
}

BOOL WINAPI gtasa_MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags)
{
    std::string source, target;
    return Resolved(from, &source) && Resolved(to, &target) && Writable(source) && Writable(target) &&
           MoveFileExA(source.c_str(), target.c_str(), flags);
}

// the pattern (*.*) is left out of the check: the entries it finds have the disk's names
HANDLE WINAPI gtasa_FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA data)
{
    std::string text = pattern ? pattern : "", folder;
    const size_t slash = text.find_last_of("\\/");
    if (slash == std::string::npos)
        return FindFirstFileA(text.c_str(), data);
    if (!Resolved(text.substr(0, slash ? slash : 1).c_str(), &folder))
        return INVALID_HANDLE_VALUE;
    return FindFirstFileA((folder + "/" + text.substr(slash + 1)).c_str(), data);
}

DWORD WINAPI gtasa_GetFileAttributesA(LPCSTR name)
{
    std::string path;
    return Resolved(name, &path) ? GetFileAttributesA(path.c_str()) : INVALID_FILE_ATTRIBUTES;
}

}  // extern "C"
