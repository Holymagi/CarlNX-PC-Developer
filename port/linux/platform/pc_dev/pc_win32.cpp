// CarlNX PC Developer: the Windows-only helpers (pc_compat.h). Compiled without the port's stand-in headers and flags
// (CMakeLists.txt's carlnx_pc_win32), so this is the one unit that sees the real <windows.h>.
#include <windows.h>
#include <psapi.h>

#include <errno.h>
#include <io.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc_compat.h"

extern "C" ssize_t PortPcPread(int fd, void *buffer, size_t size, long long offset)
{
    HANDLE file = (HANDLE)_get_osfhandle(fd);
    if (file == INVALID_HANDLE_VALUE) {
        errno = EBADF;
        return -1;
    }
    OVERLAPPED at;
    memset(&at, 0, sizeof(at));
    at.Offset = (DWORD)offset;
    at.OffsetHigh = (DWORD)(offset >> 32);
    DWORD done = 0;
    if (!ReadFile(file, buffer, size > 0x40000000 ? 0x40000000 : (DWORD)size, &done, &at)) {
        if (GetLastError() == ERROR_HANDLE_EOF)
            return 0;
        errno = EIO;
        return -1;
    }
    return (ssize_t)done;
}

extern "C" int PortPcRename(const char *from, const char *to)
{
    if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING))
        return 0;
    errno = GetLastError() == ERROR_FILE_NOT_FOUND ? ENOENT : EACCES;
    return -1;
}

extern "C" bool PortPcShortPath(const char *path, char *out, unsigned size)
{
    DWORD length = GetShortPathNameA(path, out, size);
    if (length > 0 && length < size && length < strlen(path))
        return true;
    // no 8.3 names on the volume, or none shorter
    if (strlen(path) >= size)
        return false;
    strcpy(out, path);
    return true;
}

extern "C" bool PortPcExeFolder(char *out, unsigned size)
{
    DWORD length = GetModuleFileNameA(NULL, out, size);
    if (length == 0 || length >= size)
        return false;
    char *slash = strrchr(out, '\\');
    if (!slash)
        return false;
    *slash = '\0';
    return true;
}

extern "C" bool PortPcDiskName(const char *path, char *out, unsigned size)
{
    wchar_t wide[1024];
    WIN32_FIND_DATAW found;
    if (!MultiByteToWideChar(CP_ACP, 0, path, -1, wide, 1024))
        return false;
    HANDLE search = FindFirstFileW(wide, &found);
    if (search == INVALID_HANDLE_VALUE)
        return false;
    FindClose(search);
    return WideCharToMultiByte(CP_ACP, 0, found.cFileName, -1, out, (int)size, NULL, NULL) != 0;
}

extern "C" bool PortPcWriteStdout(const char *text, unsigned size)
{
    // a handle of its own, from the first call: pc_log.cpp then takes the C runtime's stdout for the game's prints
    static HANDLE out = (HANDLE)_get_osfhandle(_dup(1));
    while (size > 0) {
        DWORD wrote = 0;
        if (!WriteFile(out, text, size, &wrote, NULL) || wrote == 0)
            return false;
        text += wrote;
        size -= wrote;
    }
    return true;
}

// ---- crashes ----

static void (*describeGame)(char *text, unsigned size);
static void (*sayLine)(const char *line);
static void (*sayEnd)();

// a line of a crash report
static void Say(const char *format, ...)
{
    char line[600];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (sayLine)
        sayLine(line);
    else
        fprintf(stderr, "%s\n", line);
}

static void EndReport()
{
    if (sayEnd)
        sayEnd();
    fflush(stderr);
    fflush(stdout);
}

static void DescribeAddress(DWORD64 address, char *text, size_t size)
{
    HMODULE module = NULL;
    char path[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)address, &module))
        GetModuleFileNameA(module, path, sizeof(path));
    const char *slash = strrchr(path, '\\');
    const char *name = slash ? slash + 1 : path;
    if (module && module == GetModuleHandleA(NULL)) {
        // the address the link gave it, as addr2line and nm have it: the headers in memory have the base it was moved
        // to, so the link's is taken as the x86-64 default
        snprintf(text, size, "  %s+0x%llx (image 0x%llx)", name, address - (DWORD64)module,
                address - (DWORD64)module + 0x140000000ull);
    } else {
        snprintf(text, size, "  %s+0x%llx", name, module ? address - (DWORD64)module : address);
    }
}

static void SayAddress(DWORD64 address)
{
    char text[400];
    DescribeAddress(address, text, sizeof(text));
    Say("%s", text);
}

static void SayGameState()
{
    char text[256] = "";
    if (describeGame)
        describeGame(text, sizeof(text));
    Say("  %s", text);
}

static LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS *exception)
{
    static LONG entered;
    if (InterlockedExchange(&entered, 1))
        return EXCEPTION_EXECUTE_HANDLER;
    const EXCEPTION_RECORD *record = exception->ExceptionRecord;
    char access[64] = "";
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        snprintf(access, sizeof(access), " (%s 0x%llx)", record->ExceptionInformation[0] == 1 ? "writing" :
                 record->ExceptionInformation[0] == 8 ? "executing" : "reading",
                 (unsigned long long)record->ExceptionInformation[1]);
    Say("[CRASH] exception 0x%08lx%s on thread %lu, callers first to last:", record->ExceptionCode, access,
        GetCurrentThreadId());
    CONTEXT context = *exception->ContextRecord;
    for (int i = 0; i < 48 && context.Rip; i++) {
        SayAddress(context.Rip);
        DWORD64 base, frame;
        PVOID handlerData;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(context.Rip, &base, NULL);
        if (function) {
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &handlerData, &frame, NULL);
        } else {
            // a leaf function (or a call through a bad pointer): its return address is on top of the stack
            DWORD64 caller = 0;
            SIZE_T read = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)context.Rsp, &caller, sizeof(caller), &read))
                break;
            context.Rip = caller;
            context.Rsp += 8;
        }
    }
    SayGameState();
    EndReport();
    return EXCEPTION_EXECUTE_HANDLER;  // the process ends, its exit code the exception's
}

static HMODULE ModuleOf(DWORD64 address)
{
    HMODULE module = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)address, &module);
    return module;
}

// a jump to an address with no code (a broken stack, a bad function pointer): Windows can't unwind from there to the
// unhandled exception filter, and ends the process saying nothing. Reported as it's raised; the callers are guessed
// from the exe's addresses on the stack
static LONG CALLBACK OnException(EXCEPTION_POINTERS *exception)
{
    if (exception->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION ||
        ModuleOf(exception->ContextRecord->Rip))
        return EXCEPTION_CONTINUE_SEARCH;
    static LONG entered;
    if (InterlockedExchange(&entered, 1))
        return EXCEPTION_CONTINUE_SEARCH;
    DWORD64 slots[256];
    SIZE_T read = 0;
    Say("[CRASH] thread %lu jumped to 0x%llx, which isn't code; the exe's addresses on its stack:",
        GetCurrentThreadId(), exception->ContextRecord->Rip);
    for (SIZE_T size = sizeof(slots); size && !read; size /= 2)
        ReadProcessMemory(GetCurrentProcess(), (LPCVOID)exception->ContextRecord->Rsp, slots, size, &read);
    int shown = 0;
    for (SIZE_T i = 0; i < read / sizeof(slots[0]) && shown < 24; i++)
        if (ModuleOf(slots[i]) == GetModuleHandleA(NULL)) {
            SayAddress(slots[i]);
            shown++;
        }
    SayGameState();
    EndReport();
    return EXCEPTION_CONTINUE_SEARCH;
}

static void OnAbort(int)
{
    Say("[CRASH] abort()");
    SayGameState();
    EndReport();
}

// the C runtime ends the process, saying nothing, when it's given a bad parameter (fclose of a NULL file), where
// PC v1.0's went on: said, and the call fails
static void OnInvalidParameter(const wchar_t *, const wchar_t *, const wchar_t *, unsigned, uintptr_t)
{
    static LONG said;
    if (InterlockedIncrement(&said) > 10)
        return;
    fprintf(stderr, "[WARN] a C runtime call was given an invalid parameter, from:\n");
    void *frames[12];
    USHORT count = CaptureStackBackTrace(1, 12, frames, NULL);
    for (USHORT i = 0; i < count; i++) {
        char text[400];
        DescribeAddress((DWORD64)frames[i], text, sizeof(text));
        fprintf(stderr, "%s\n", text);
    }
}

extern "C" void PortPcInstallCrashHandler(void (*describe)(char *text, unsigned size),
                                          void (*say)(const char *line), void (*end)())
{
    describeGame = describe;
    sayLine = say;
    sayEnd = end;
    // room to report a stack overflow
    ULONG guarantee = 65536;
    SetThreadStackGuarantee(&guarantee);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(OnUnhandledException);
    AddVectoredExceptionHandler(1, OnException);
    _set_invalid_parameter_handler(OnInvalidParameter);
    signal(SIGABRT, OnAbort);
}

extern "C" bool PortPcMemory(double *processMB, double *freeMB, double *totalMB)
{
    const double MB = 1024.0 * 1024.0;
    PROCESS_MEMORY_COUNTERS_EX process;
    MEMORYSTATUSEX pc;
    memset(&process, 0, sizeof(process));
    process.cb = sizeof(process);
    pc.dwLength = sizeof(pc);
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&process, sizeof(process)) ||
        !GlobalMemoryStatusEx(&pc))
        return false;
    *processMB = process.PrivateUsage / MB;
    *freeMB = pc.ullAvailPhys / MB;
    *totalMB = pc.ullTotalPhys / MB;
    return true;
}
