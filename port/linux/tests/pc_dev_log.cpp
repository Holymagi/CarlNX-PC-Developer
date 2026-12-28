// CarlNX PC Developer's log (platform/pc_dev/pc_log.cpp) with a launcher on the other end of stdout: the test starts
// itself for each case, reads the child's stdout and exit code, and then its carlnx.log.
#include "../platform/platform.h"
#include "../platform/pc_dev/pc_log.h"

#include <direct.h>
#include <fstream>
#include <io.h>
#include <iterator>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <unistd.h>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s: %s:%d: %s\n", current, __FILE__, __LINE__, #condition);                               \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static const char *current = "";

unsigned long long PortNanoseconds()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (unsigned long long)now.tv_sec * 1000000000ull + (unsigned long long)now.tv_nsec;
}

static void Describe(char *text, unsigned size) { snprintf(text, size, "the test's state"); }

static void *Chatter(void *)
{
    for (int i = 0;; i++)
        PortSwitchLogInfo("[Test] another thread's line %d", i);
    return NULL;
}

// ---- the child: a small game ----

static int Child(const char *what)
{
    PortPcLogMirror(strncmp(what, "quiet", 5) != 0);
    PortSwitchLogInit();
    PortSwitchDiagCaptureStderr();
    atexit(PortPcLogClose);
    PortPcInstallCrashHandler(Describe, PortPcLogCrashLine, PortPcLogCrashEnd);

    if (!strcmp(what, "clean") || !strcmp(what, "quiet")) {
        PortSwitchLogWarn("[Test] a warning");
        fprintf(stderr, "a library's message\n");
        printf("the game's own print\n");
        for (int i = 0; i < 12; i++)
            fprintf(stderr, "said again\n");
        return 0;
    }
    if (!strcmp(what, "burst")) {
        // more than the buffers hold, with nobody reading stdout for a while
        for (int i = 0; i < 20000; i++) {
            PortSwitchLogInfo("[Test] line %d of the burst, long enough to fill what the buffers hold in a while", i);
            if (i % 100 == 0)
                usleep(1000);
        }
        return 0;
    }
    if (strstr(what, "crash")) {
        pthread_t other;
        if (strstr(what, "busy"))
            pthread_create(&other, NULL, Chatter, NULL);
        fprintf(stderr, "just before, on stderr\n");
        PortSwitchBreadcrumb("reading a model", 7, 8);
        PortSwitchLogInfo("[Test] loading broken.dff");
        *(volatile int *)16 = 1;
    }
    if (!strcmp(what, "abort"))
        abort();
    if (!strcmp(what, "killed")) {
        PortSwitchLogInfo("[Test] loading worse.dff");
        usleep(100000);
        __asm__ volatile("mov $5, %ecx; int $0x29");  // __fastfail: no handler of the process runs (a broken heap's end)
    }
    return 9;
}

// ---- the launcher ----

struct Result
{
    unsigned code;
    std::string out, log;
    double seconds;
};

static std::string exe;

static Result Run(const char *what, int waitMs)
{
    Result result;
    char bytes[4096];
    size_t got;
    current = what;
    const unsigned long long start = PortNanoseconds();
    FILE *child = _popen(("\"\"" + exe + "\" child " + what + "\" 2>nul").c_str(), "rb");
    if (waitMs)
        usleep(waitMs * 1000);
    while ((got = fread(bytes, 1, sizeof(bytes), child)) > 0)
        result.out.append(bytes, got);
    result.code = (unsigned)_pclose(child);
    result.seconds = (PortNanoseconds() - start) / 1e9;
    std::ifstream log("user\\carlnx.log", std::ios::binary);
    result.log.assign(std::istreambuf_iterator<char>(log), std::istreambuf_iterator<char>());
    return result;
}

static bool Has(const std::string &text, const char *what) { return text.find(what) != std::string::npos; }

static unsigned Count(const std::string &text, const char *what)
{
    unsigned count = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
        count++;
    return count;
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "child"))
        return Child(argv[2]);

    char full[1024];
    exe = _fullpath(full, argv[0], sizeof(full));
    if (exe.find(".exe") == std::string::npos)
        exe += ".exe";
    snprintf(full, sizeof(full), "pc_dev_log_test_%d", (int)getpid());
    const std::string folder = full;
    _mkdir(folder.c_str());
    _chdir(folder.c_str());
    _putenv("GTASA_USER_DIR=user");

    Result r = Run("clean", 0);
    CHECK(r.code == 0 && Has(r.log, "Diagnostic Log ===\n[") && Has(r.log, "[WARN] [Test] a warning\n"));
    CHECK(Has(r.log, "[INFO] [print] the game's own print\n"));
    CHECK(Has(r.log, "[WARN] [stderr] a library's message\n") && Has(r.log, "[stderr] (10 times) said again\n") &&
          Count(r.log, "said again") == 2);
    CHECK(Has(r.log, "Log flushed and closed cleanly.\n") && !Has(r.log, "\r"));
    CHECK(r.out == r.log);  // the launcher has every line the file has, and nothing else

    r = Run("quiet", 0);
    CHECK(r.code == 0 && r.out == "the game's own print\r\n" && Has(r.log, "[WARN] [Test] a warning\n"));
    CHECK(_access("user\\carlnx.prev.log", 0) == 0);

    // a launcher that doesn't read: the game goes on, the file has every line, stdout says what it left out
    r = Run("burst", 1500);
    CHECK(r.code == 0 && Count(r.log, " of the burst") == 20000 && !Has(r.log, "left out"));
    CHECK(Has(r.out, "left out: stdout wasn't read in time") || Count(r.out, " of the burst") == 20000);
    CHECK(r.seconds < 60);

    const char *const crashes[] = {"crash", "quietcrash", "busycrash"};
    for (int i = 0; i < 3; i++) {
        r = Run(crashes[i], 0);
        CHECK(r.code == 0xc0000005);
        CHECK(Has(r.log, "[INFO] [Test] loading broken.dff\n") && Has(r.log, "just before, on stderr\n"));
        CHECK(Has(r.log, "[FATAL] [CRASH] exception 0xc0000005 (writing 0x10)") && Has(r.log, "pc_dev_log_test.exe+0x"));
        CHECK(Has(r.log, "the test's state\n") && Has(r.log, "ago: reading a model 7 8\n"));
        CHECK(i == 1 ? r.out.empty() : Has(r.out, "loading broken.dff\n") && Has(r.out, "ago: reading a model 7 8\n"));
        CHECK(r.seconds < 15);
    }
    r = Run("abort", 0);  // the C runtime ends it by __fastfail, or with 3
    CHECK((r.code == 3 || r.code == 0xc0000409) && Has(r.log, "[CRASH] abort()") && Has(r.out, "[CRASH] abort()"));
    r = Run("killed", 0);
    CHECK(r.code == 0xc0000409 && Has(r.log, "loading worse.dff\n") && Has(r.out, "loading worse.dff\n"));

    _chdir("..");
    if (failures) {
        fprintf(stderr, "pc_dev_log: %d failed (see %s)\n", failures, folder.c_str());
        return 1;
    }
    const char *const logs[] = {"", ".prev", ".prev2", ".prev3", ".prev4"};
    for (int i = 0; i < 5; i++)
        remove((folder + "\\user\\carlnx" + logs[i] + ".log").c_str());
    rmdir((folder + "\\user").c_str());
    rmdir(folder.c_str());
    printf("pc_dev_log: ok\n");
    return 0;
}
