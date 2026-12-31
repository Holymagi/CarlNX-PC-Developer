// CarlNX Dev Studio: studio_process.h on Windows. The only file that has <windows.h>.
#include "studio_process.h"
#include "studio_command.h"
#include "studio_files.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>

#include <atomic>
#include <thread>

namespace studio {
namespace {

const size_t kGamePathLimit = 80;  // pc_paths.cpp's

std::wstring Wide(const std::string &text)
{
    std::wstring wide((size_t)MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), NULL, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), &wide[0], (int)wide.size());
    return wide;
}

std::string Utf8(const std::wstring &wide)
{
    std::string text((size_t)WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), NULL, 0, NULL, NULL), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), &text[0], (int)text.size(), NULL, NULL);
    return text;
}

std::string SystemError(const std::string &what)
{
    const DWORD error = GetLastError();
    wchar_t text[512];
    DWORD length = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error, 0, text, 512,
                                  NULL);
    while (length && (text[length - 1] == L'\n' || text[length - 1] == L'\r' || text[length - 1] == L' '))
        length--;
    return what + ": " + (length ? Utf8(std::wstring(text, length)) : "error " + std::to_string(error));
}

struct Handle
{
    HANDLE h = NULL;
    ~Handle() { Close(); }
    void Close()
    {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        h = NULL;
    }
};

// the length in the system's code page, which the game's buffers count; 0 if it has no such form
size_t GameLength(const std::wstring &path)
{
    BOOL lost = FALSE;
    const int bytes = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path.data(), (int)path.size(), NULL, 0, NULL,
                                          GetACP() == CP_UTF8 ? NULL : &lost);
    return lost || bytes <= 0 ? 0 : (size_t)bytes;
}

}  // namespace

struct GameProcess::State
{
    Handle process, output;
    DWORD id = 0;
    std::atomic<bool> running{false};
    Events events;
};

GameProcess::GameProcess() {}
GameProcess::~GameProcess() {}

bool GameProcess::Start(const std::string &exe, const std::vector<std::string> &args, const std::string &folder,
                        Events events, std::string *error)
{
    if (IsRunning()) {
        *error = "The game is running already";
        return false;
    }
    auto state = std::make_shared<State>();
    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), NULL, TRUE};
    Handle write, nul;
    if (!CreatePipe(&state->output.h, &write.h, &inherit, 1 << 20) ||
        !SetHandleInformation(state->output.h, HANDLE_FLAG_INHERIT, 0)) {
        *error = SystemError("Can't make a pipe");
        return false;
    }
    nul.h = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, NULL);

    // these two handles and no other of the launcher's
    HANDLE list[2] = {write.h, nul.h};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    std::vector<unsigned char> room(size);
    STARTUPINFOEXW start = {};
    start.StartupInfo.cb = sizeof(start);
    start.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    start.StartupInfo.hStdInput = nul.h;
    start.StartupInfo.hStdOutput = start.StartupInfo.hStdError = write.h;
    start.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)room.data();
    if (!InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size) ||
        !UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, list, sizeof(list), NULL,
                                   NULL)) {
        *error = SystemError("Can't start the game");
        return false;
    }

    std::vector<std::string> parts(1, exe);
    parts.insert(parts.end(), args.begin(), args.end());
    std::wstring line = Wide(QuoteForWindows(parts));
    line.push_back(L'\0');
    PROCESS_INFORMATION info = {};
    const BOOL started = CreateProcessW(Wide(exe).c_str(), &line[0], NULL, NULL, TRUE,
                                        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, NULL, Wide(folder).c_str(),
                                        &start.StartupInfo, &info);
    if (!started)
        *error = SystemError("Can't start " + exe);
    DeleteProcThreadAttributeList(start.lpAttributeList);
    if (!started)
        return false;
    CloseHandle(info.hThread);
    state->process.h = info.hProcess;
    state->id = info.dwProcessId;
    state->events = std::move(events);
    state->running = true;
    m_state = state;
    // the launcher's end of it, or the pipe never ends
    write.Close();
    std::thread([state] {
        std::vector<char> buffer(1 << 16);
        DWORD read;
        while (ReadFile(state->output.h, buffer.data(), (DWORD)buffer.size(), &read, NULL) && read)
            state->events.output(buffer.data(), read);
        WaitForSingleObject(state->process.h, INFINITE);
        DWORD code = 0;
        GetExitCodeProcess(state->process.h, &code);
        state->running = false;
        state->events.ended(code);
    }).detach();
    return true;
}

bool GameProcess::IsRunning() const { return m_state && m_state->running; }
unsigned long GameProcess::GetId() const { return m_state ? m_state->id : 0; }

bool GameProcess::AskToClose()
{
    if (!IsRunning())
        return false;
    struct Search
    {
        DWORD id;
        bool found;
    } search = {m_state->id, false};
    EnumWindows(
        [](HWND window, LPARAM to) -> BOOL {
            Search *const search = (Search *)to;
            DWORD id = 0;
            GetWindowThreadProcessId(window, &id);
            if (id == search->id && IsWindowVisible(window) && PostMessageW(window, WM_CLOSE, 0, 0))
                search->found = true;
            return TRUE;
        },
        (LPARAM)&search);
    return search.found;
}

void GameProcess::Kill()
{
    if (IsRunning())
        TerminateProcess(m_state->process.h, 1);
}

std::string GetExeFolder()
{
    std::vector<wchar_t> path(32768);
    const DWORD length = GetModuleFileNameW(NULL, path.data(), (DWORD)path.size());
    return FromPath(std::filesystem::path(std::wstring(path.data(), length)).parent_path());
}

ExeVersions GetExeVersions(const std::string &exe)
{
    ExeVersions versions;
    DWORD ignored;
    const std::wstring name = Wide(exe);
    const DWORD size = GetFileVersionInfoSizeW(name.c_str(), &ignored);
    std::vector<unsigned char> data(size);
    VS_FIXEDFILEINFO *fixed = NULL;
    UINT length = 0;
    if (!size || !GetFileVersionInfoW(name.c_str(), 0, size, data.data()) ||
        !VerQueryValueW(data.data(), L"\\", (void **)&fixed, &length) || length < sizeof(*fixed))
        return versions;
    const std::string product = std::to_string(HIWORD(fixed->dwProductVersionMS)) + "." +
                                std::to_string(LOWORD(fixed->dwProductVersionMS)) + "." +
                                std::to_string(HIWORD(fixed->dwProductVersionLS));
    wchar_t *engine = NULL;
    // version.rc.in's block: US English, UTF-16
    if (VerQueryValueW(data.data(), L"\\StringFileInfo\\040904B0\\EngineVersion", (void **)&engine, &length) && length > 1) {
        versions.pc = product;
        versions.engine = Utf8(engine);
    } else {
        versions.engine = product;
    }
    return versions;
}

bool PathForGame(const std::string &path, const std::string &below, std::string *out, std::string *error)
{
    const std::wstring wide = Wide(path), full = Wide(below.empty() ? path : path + "\\" + below);
    const size_t length = GameLength(full);
    *out = path;
    if (length && length <= kGamePathLimit)
        return true;
    // The game itself takes the 8.3 form of one that is too long, but only once its name has come through
    const auto shorter = [](const std::wstring &from) {
        std::vector<wchar_t> text(32768);
        const DWORD got = GetShortPathNameW(from.c_str(), text.data(), (DWORD)text.size());
        return got && got < text.size() ? std::wstring(text.data(), got) : std::wstring();
    };
    const std::wstring shortFull = shorter(full), shortPath = shorter(wide);
    const size_t shortLength = GameLength(shortFull);
    if (!shortFull.empty() && shortLength && shortLength <= kGamePathLimit) {
        if (!GameLength(wide))
            *out = Utf8(shortPath);
        return true;
    }
    if (!length)
        *error = "The game can't take this path, as it has characters that aren't in Windows' code page: " + path;
    else
        *error = "This path is too long for the game (" + std::to_string(length) + " characters with what it adds, " +
                 std::to_string(kGamePathLimit) + " at most): " + Utf8(full);
    return false;
}

bool OpenFolder(const std::string &folder)
{
    return IsFolder(folder) &&
           (INT_PTR)ShellExecuteW(NULL, L"open", Wide(folder).c_str(), NULL, NULL, SW_SHOWNORMAL) > 32;
}

FILE *OpenToRead(const std::string &path, std::string *error)
{
    const HANDLE handle = CreateFileW(Wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (handle == INVALID_HANDLE_VALUE) {
        *error = GetLastError() == ERROR_SHARING_VIOLATION ? "another program has it open" : SystemError("it can't be opened");
        return NULL;
    }
    const int descriptor = _open_osfhandle((intptr_t)handle, _O_RDONLY | _O_BINARY);
    if (descriptor == -1) {
        CloseHandle(handle);
        *error = "it can't be opened";
        return NULL;
    }
    FILE *const file = _fdopen(descriptor, "rb");
    if (!file) {
        _close(descriptor);
        *error = "it can't be opened";
    }
    return file;
}

std::string GetSystemFont(const char *file)
{
    wchar_t windows[MAX_PATH];
    const UINT length = GetWindowsDirectoryW(windows, MAX_PATH);
    const std::string path = length && length < MAX_PATH ? Join(Join(Utf8(windows), "Fonts"), file) : "";
    return IsFile(path) ? path : "";
}

std::string GetIconPng()
{
    // the compiler of the resources numbers an icon's pictures from 1
    std::string best;
    for (int i = 1; i <= 16; i++) {
        const HRSRC found = FindResourceW(NULL, MAKEINTRESOURCEW(i), MAKEINTRESOURCEW(3));  // RT_ICON
        const HGLOBAL loaded = found ? LoadResource(NULL, found) : NULL;
        const char *const data = loaded ? (const char *)LockResource(loaded) : NULL;
        const DWORD size = data ? SizeofResource(NULL, found) : 0;
        if (size > best.size() && !memcmp(data, "\x89PNG", 4))
            best.assign(data, size);
    }
    return best;
}

}  // namespace studio
