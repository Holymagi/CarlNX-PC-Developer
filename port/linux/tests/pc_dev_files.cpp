// CarlNX PC Developer's file layer (platform/pc_dev/): paths as the game writes them, the C runtime's text mode, the
// POSIX helpers, and the port's stand-in <windows.h> against the real kernel32 (its structures' layouts, threads,
// critical sections). Run by ctest in a CARLNX_PC_DEV build; tests/win32_handles.cpp is the other builds' shim's.
#include <windows.h>

#include "../platform/platform.h"
#include "../platform/pc_dev/pc_vfs.h"

#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

unsigned long long PortNanoseconds() { return (unsigned long long)clock() * 1000000ull; }

// carlnx.log's lines, kept here in place of pc_log.cpp
static std::string logged;
extern "C" void PortSwitchDiagPush(int, const char *line, unsigned size) { logged.append(line, size); }
extern "C" void PortSwitchDiagFlush(void) {}
extern "C" void PortSwitchDiagClose(void) {}
extern "C" bool PortSwitchDiagOpen(const char *, const char *) { return true; }

static bool Logged(const char *text)
{
    const bool found = logged.find(text) != std::string::npos;
    if (!found)
        fprintf(stderr, "not logged: %s\nbut:\n%s", text, logged.c_str());
    return found;
}

static void Write(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (!file)
        return;
    CHECK(fwrite(data, 1, size, file) == size);
    fclose(file);
}

static void CheckPaths()
{
    CHECK(ResolvePath("models\\gta3.img") == "models/gta3.img");
    CHECK(ResolvePath("a\\\\b//c\\") == "a/b/c");
    CHECK(ResolvePath("C:\\") == "C:/");
    CHECK(ResolvePath("\\\\server\\share\\x") == "//server/share/x");
    CHECK(ResolvePath("") == "" && ResolvePath(NULL) == "");
}

static void CheckTextMode()
{
    char line[32];
    CHECK(mkdir("Data", 0777) == 0);
    Write("Data\\Lines.dat", "one\r\ntwo\x1a\r\n", 11);
    FILE *text = fopen("DATA\\lines.DAT ", "r");  // another case, a trailing space
    CHECK(text != NULL);
    if (text) {
        CHECK(fgets(line, sizeof(line), text) && !strcmp(line, "one\n"));
        fclose(text);
    }
    FILE *binary = fopen("data/lines.dat", "rb");
    CHECK(binary != NULL);
    if (binary) {
        CHECK(fread(line, 1, sizeof(line), binary) == 11 && line[3] == '\r' && line[8] == '\x1a');
        fclose(binary);
    }
    CHECK(fopen("data\\missing.dat", "rb") == NULL);
    char before[256], after[256];
    CHECK(getcwd(before, sizeof(before)) != NULL);
    CHECK(chdir("Data\\") == 0 && _access("lines.dat", 0) == 0 && chdir("..") == 0);
    CHECK(getcwd(after, sizeof(after)) != NULL && !strcmp(before, after));
    CHECK(getcwd(after, 4) == NULL);  // too long: refused, not cut
}

static void CheckHelpers()
{
    Write("old", "old", 3);
    Write("new", "newer\n\x1a!", 8);
    CHECK(PortPcRename("new", "old") == 0);  // over a file
    CHECK(_access("new", 0) != 0);
    CHECK(PortPcRename("new", "old") == -1);
    int fd = _open("old", O_RDONLY | O_BINARY);
    char bytes[8] = {0};
    CHECK(PortPcPread(fd, bytes, 8, 0) == 8 && !memcmp(bytes, "newer\n\x1a!", 8));
    CHECK(PortPcPread(fd, bytes, 8, 6) == 2 && bytes[0] == '\x1a');
    CHECK(PortPcPread(fd, bytes, 8, 8) == 0);               // the end
    CHECK(PortPcPread(fd, bytes, 8, 0x100000000LL) == 0);   // an offset past 4 GB isn't cut to 32 bits
    CHECK(_close(fd) == 0);
}

static LONG added;
static CRITICAL_SECTION section;
static int guarded;

static DWORD WINAPI Adder(LPVOID)
{
    for (int i = 0; i < 10000; i++) {
        InterlockedIncrement(&added);
        EnterCriticalSection(&section);
        guarded++;
        LeaveCriticalSection(&section);
    }
    return 7;
}

static void CheckKernel32()
{
    // guard bytes after each structure: the real functions write no more than the stand-in's size
    struct { WIN32_FIND_DATAA data; unsigned char guard[16]; } find;
    memset(&find, 0xcd, sizeof(find));
    HANDLE search = FindFirstFileA("data\\*.dat", &find.data);
    CHECK(search != INVALID_HANDLE_VALUE);
    CHECK(!strcmp(find.data.cFileName, "Lines.dat") && find.data.nFileSizeLow == 11 && find.data.nFileSizeHigh == 0);
    CHECK(find.guard[0] == 0xcd && find.guard[15] == 0xcd);
    CHECK(!FindNextFileA(search, &find.data) && FindClose(search));

    HANDLE file = CreateFileA("data\\lines.dat", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD done = 0;
    char bytes[4];
    CHECK(file != INVALID_HANDLE_VALUE && GetFileSize(file, NULL) == 11);
    CHECK(SetFilePointer(file, 5, NULL, FILE_BEGIN) == 5);
    CHECK(ReadFile(file, bytes, 3, &done, NULL) && done == 3 && !memcmp(bytes, "two", 3));
    CHECK(CloseHandle(file));
    CHECK(CreateFileA("nofile", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE);

    InitializeCriticalSection(&section);
    HANDLE threads[4];
    for (int i = 0; i < 4; i++)
        CHECK((threads[i] = CreateThread(NULL, 0, Adder, NULL, 0, NULL)) != NULL);
    for (int i = 0; i < 4; i++) {
        CHECK(WaitForSingleObject(threads[i], INFINITE) == WAIT_OBJECT_0);
        CHECK(CloseHandle(threads[i]));
    }
    DeleteCriticalSection(&section);
    CHECK(added == 40000 && guarded == 40000);
}

static bool Opens(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(file);
    FILE *again = fopen(path, "rb");
    CHECK(again != NULL && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES && !ResolvePath(path).empty());
    if (again)
        fclose(again);
    return true;
}

static bool Refused(const char *path)
{
    WIN32_FIND_DATAA data;
    const std::string pattern = std::string(path) + "\\*.*";
    return !Opens(path) && GetLastError() == 2 && fopen(path, "rb") == NULL && ResolvePath(path).empty() &&
           GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES && !DeleteFileA(path) &&
           FindFirstFileA(pattern.c_str(), &data) == INVALID_HANDLE_VALUE;
}

// the folders as they are in use: the game in one, the card in another
static void CheckVirtualFS()
{
    char start[256];
    unsigned game, mods, refused;
    CHECK(getcwd(start, sizeof(start)) != NULL);
    const std::string sd = std::string(start) + "\\sd", folder = sd + "\\switch\\CarlNX";
    const char *const folders[] = {"game", "game\\models", "game\\modloader", "sd", "sd\\switch", "sd\\switch\\CarlNX",
                                   "sd\\switch\\CarlNX\\user", "sd\\switch\\CarlNX\\modloader",
                                   "sd\\switch\\CarlNX\\modloader\\Skin", "sd\\switch\\CarlNX\\cleo", "alone"};
    for (unsigned i = 0; i < sizeof(folders) / sizeof(folders[0]); i++)
        CHECK(mkdir(folders[i], 0777) == 0);

    CHECK(ResolvePath("sdmc:/x") == "sdmc:/x");  // no card yet
    PortPcVfsStart(sd, CASE_AUDIT_OFF, false);
    CHECK(ResolvePath("sdmc:/switch//CarlNX\\user/").find("/sd/switch/CarlNX/user") != std::string::npos);
    CHECK(ResolvePath("SDMC:/a") == ResolvePath((sd + "\\a").c_str()) && ResolvePath("sdmc:") == ResolvePath(sd.c_str()));
    Write("sdmc:/switch/CarlNX/user/GTASAsf8.b", "save", 4);
    CHECK(_access((folder + "\\user\\GTASAsf8.b").c_str(), 0) == 0);
    Write("sdmc:/switch/CarlNX/modloader/Skin/player.txd", "txd", 3);
    Write("sdmc:/switch/CarlNX/cleo/menu.cs", "cs", 2);
    Write("game\\modloader\\a.dff", "dff", 3);
    Write("game\\models\\player.txd", "txd", 3);
    Write("alone\\Song.mp3", "mp3", 3);
    CHECK(chdir("game") == 0);

    // off: nothing is said or refused
    logged.clear();
    CHECK(Opens("sdmc:/switch/CarlNX/user/gtasaSF8.B") && Opens("MODELS\\PLAYER.TXD") && logged.empty());

    // on: the game's own are counted, a mod's are said, once each
    for (int strict = 0; strict < 2; strict++) {
        PortPcVfsStart(sd, strict ? CASE_AUDIT_OFF : CASE_AUDIT_ON, strict != 0);
        PortPcVfsSetGameFolder(std::string(start) + "\\game");
        PortPcVfsSetUserFolder(folder + "\\user", folder + "\\user");
        logged.clear();
        CHECK(Opens("MODELS\\Player.txd") && Opens("MODELS\\Player.txd") && Opens("models\\player.txd "));
        CHECK(chdir("MODELS\\") == 0 && Opens("PLAYER.TXD") && chdir("..") == 0);
        CHECK(Opens("..\\alone\\SONG.MP3"));  // not the card's or the game's: a user track's shortcut
        CHECK(Opens("sdmc:/switch/CarlNX/modloader/Skin/player.txd") && Opens("sdmc:/switch/CarlNX/cleo/menu.cs"));
        CHECK(logged.empty());
        const char *const wrong[] = {"sdmc:/switch/CarlNX/modloader/skin/Player.txd", "sdmc:/switch/CarlNX/cleo/Menu.cs",
                                     "sdmc:/switch/CarlNX/user/gtasasf8.b", "ModLoader\\a.dff"};
        for (int i = 0; i < 4; i++)
            CHECK(strict ? Refused(wrong[i]) : Opens(wrong[i]));
        CHECK(Logged("[WARN] [VirtualFS] Case mismatch: requested 'modloader/skin/Player.txd', disk has "
                     "'modloader/Skin/player.txd'"));
        CHECK(Logged("requested 'cleo/Menu.cs', disk has 'cleo/menu.cs'"));
        CHECK(Logged("requested 'user/gtasasf8.b', disk has 'user/GTASAsf8.b'"));
        CHECK(Logged("requested 'ModLoader/a.dff', disk has 'modloader/a.dff'"));
        size_t lines = 0;
        for (size_t at = logged.find("Case mismatch"); at != std::string::npos; at = logged.find("Case mismatch", at + 1))
            lines++;
        CHECK(lines == 4 && (logged.find("not opened") != std::string::npos) == (strict != 0));
        PortPcVfsCounts(&game, &mods, &refused);
        CHECK(game == 3 && mods == 4 && (refused != 0) == (strict != 0));  // MODELS, MODELS/Player.txd, MODELS/PLAYER.TXD
        CHECK(_access((folder + "\\user\\GTASAsf8.b").c_str(), 0) == 0);
        // a new file has no other case yet; then its own is right
        Write("sdmc:/switch/CarlNX/user/New.b", "new", 3);
        CHECK(Opens("sdmc:/switch/CarlNX/user/New.b"));
        CHECK(MoveFileExA("sdmc:/switch/CarlNX/user/New.b", "sdmc:/switch/CarlNX/user/Moved.b", 1));
        CHECK(DeleteFileA("sdmc:/switch/CarlNX/user/Moved.b"));
        PortPcVfsLogSummary();
        CHECK(Logged("4 mod or user name(s)") && Logged("3 of the game's own"));
        logged.clear();
        PortPcVfsLogSummary();
        CHECK(logged.empty());
    }
    // full: the game's own named, not as a warning
    PortPcVfsStart(sd, CASE_AUDIT_FULL, true);
    PortPcVfsSetGameFolder(std::string(start) + "\\game");
    CHECK(Opens("Models\\player.TXD"));
    CHECK(Logged("[INFO] [VirtualFS] Case mismatch (game file, matched as on the Switch): requested 'Models/player.TXD', "
                 "disk has 'models/player.txd'"));
    // the game on the card itself, as the Switch has it: only the mods' folders are strict
    PortPcVfsStart(sd, CASE_AUDIT_ON, true);
    CHECK(mkdir("sdmc:/switch/CarlNX/data", 0777) == 0);
    Write("sdmc:/switch/CarlNX/data/gta.dat", "dat", 3);
    CHECK(Opens("sdmc:/switch/CarlNX/DATA/GTA.DAT") && Refused("sdmc:/switch/CarlNX/CLEO/menu.cs"));
    // the card's own folders in another case
    CHECK(chdir("..") == 0);
    CHECK(rename("sd\\switch\\CarlNX", "sd\\switch\\x") == 0 && rename("sd\\switch\\x", "sd\\switch\\carlnx") == 0);
    logged.clear();
    PortPcVfsCheckLayout();
    CHECK(Logged("requested 'sdmc:/switch/CarlNX/user', disk has 'sdmc:/switch/carlnx/user'"));
    PortPcVfsStart(sd, CASE_AUDIT_OFF, false);
    CHECK(rename("sd\\switch\\carlnx", "sd\\switch\\x") == 0 && rename("sd\\switch\\x", "sd\\switch\\CarlNX") == 0);

    const char *const files[] = {"sd\\switch\\CarlNX\\user\\GTASAsf8.b", "sd\\switch\\CarlNX\\modloader\\Skin\\player.txd",
                                 "sd\\switch\\CarlNX\\cleo\\menu.cs", "sd\\switch\\CarlNX\\data\\gta.dat",
                                 "game\\modloader\\a.dff", "game\\models\\player.txd", "alone\\Song.mp3"};
    for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); i++)
        CHECK(remove(files[i]) == 0);
    rmdir("sd\\switch\\CarlNX\\data");
    for (int i = sizeof(folders) / sizeof(folders[0]) - 1; i >= 0; i--)
        CHECK(rmdir(folders[i]) == 0);
}

int main()
{
    char folder[256];
    snprintf(folder, sizeof(folder), "pc_dev_files_test_%d", (int)getpid());
    if (mkdir(folder, 0777) != 0 || chdir(folder) != 0) {
        perror("pc_dev_files: a scratch folder");
        return 1;
    }
    CheckPaths();
    CheckTextMode();
    CheckHelpers();
    CheckKernel32();
    CheckVirtualFS();
    remove("old");
    remove("Data\\Lines.dat");
    rmdir("Data");
    chdir("..");
    rmdir(folder);
    if (failures) {
        fprintf(stderr, "pc_dev_files: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_files: ok\n");
    return 0;
}
