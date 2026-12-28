// CarlNX PC Developer: carlnx.log's back end, in place of the Switch's switch_diag.c. The front end that formats the
// lines is settings.cpp's PortSwitchLog*, the same on both.
//
// A log call copies its finished line into memory and returns. One thread writes the lines to user\carlnx.log as they
// come: a line given to Windows outlives the process, however it ends, so a mod's crash keeps the file it was reading.
// Errors are put on the disk at once too (_commit). Only a fatal line, the shutdown and a crash write on the calling
// thread.
//
// --log-stdout: the same lines on stdout, for CarlNXDevStudio.exe's console, by a thread and a buffer of their own. A
// launcher that stops reading holds up that thread only: neither the game nor the file waits, and the lines that don't
// fit are counted, then left out.
//
// stderr (the port's own messages, SDL's, ANGLE's) and what the game prints go to the log as well, through a pipe each.
// They're still shown where they were, but with --log-stdout, where the launcher has them as the log's lines on stdout,
// which then has nothing else.
#include "../platform.h"

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "pc_log.h"

namespace {

const unsigned kRingSize = 64 * 1024;     // a power of two
const unsigned kRingReserve = 8 * 1024;   // kept for errors when the rest is full
const unsigned kChunkSize = 8 * 1024;
const int kStdoutWaitMs = 2000;           // the shutdown's, for a launcher that's still reading
const int kCrashWaitMs = 500;             // a crash's, for each lock the crashed thread may hold itself

struct LineRing
{
    pthread_mutex_t lock;  // held for a memcpy, never across I/O
    pthread_cond_t wake;
    char bytes[kRingSize];
    unsigned head, tail;  // bytes ever put in and taken out: their difference is what's waiting
    unsigned dropped;
    bool sync;
    bool stop;
    bool broken;  // the crashed thread holds the lock: gone on without it
};

LineRing gFileRing = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, {0}, 0, 0, 0, false, false, false};
LineRing gStdoutRing = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, {0}, 0, 0, 0, false, false, false};

pthread_mutex_t gOrderLock = PTHREAD_MUTEX_INITIALIZER;  // taken before the rings', never across I/O
pthread_mutex_t gFileLock = PTHREAD_MUTEX_INITIALIZER;  // held across the file's writes, taken before the ring's
int gLogFile = -1;
pthread_t gWriter, gMirror;
bool gWriterRunning, gMirrorRunning;
volatile int gMirrorDone;
bool gMirrorWanted;
volatile int gCrashing;
unsigned gWorstWriteMs;

// one of the C runtime's outputs, read through a pipe
struct Capture
{
    int fd;
    const char *tag;
    int level;  // of a line that doesn't say
    FILE *stream;
    int shown;  // where it went before
    int pipe;   // the end that is read
    bool running;
    volatile int done;
    char line[1000];
};
Capture gStderr = {2, "stderr", SWITCH_LOG_WARN, NULL, -1, -1, false, 0, ""};
Capture gPrints = {1, "print", SWITCH_LOG_INFO, NULL, -1, -1, false, 0, ""};

unsigned long long Milliseconds() { return PortNanoseconds() / 1000000ull; }

// In a crash the thread that crashed may hold the lock itself: it's waited for a moment, once, then gone on without
bool Lock(pthread_mutex_t *lock, bool *broken)
{
    if (!gCrashing)
        return pthread_mutex_lock(lock) == 0;
    if (*broken)
        return false;
    for (int i = 0; i < kCrashWaitMs; i++) {
        if (pthread_mutex_trylock(lock) == 0)
            return true;
        usleep(1000);
    }
    *broken = true;
    return false;
}

void Push(LineRing *ring, int level, const char *line, unsigned size)
{
    const unsigned room = level >= SWITCH_LOG_ERROR ? kRingSize : kRingSize - kRingReserve;
    const bool locked = Lock(&ring->lock, &ring->broken);
    if (ring->head - ring->tail + size > room) {
        ring->dropped++;
    } else {
        const unsigned at = ring->head % kRingSize;
        const unsigned first = kRingSize - at < size ? kRingSize - at : size;
        memcpy(ring->bytes + at, line, first);
        memcpy(ring->bytes, line + first, size - first);
        ring->head += size;
    }
    if (level >= SWITCH_LOG_ERROR)
        ring->sync = true;
    pthread_cond_signal(&ring->wake);
    if (locked)
        pthread_mutex_unlock(&ring->lock);
}

// up to a chunk of what's waiting, or 0 with the count of the lines left out before it
unsigned Take(LineRing *ring, char *chunk, unsigned *dropped)
{
    const bool locked = Lock(&ring->lock, &ring->broken);
    const unsigned waiting = ring->head - ring->tail;
    const unsigned count = waiting < kChunkSize ? waiting : kChunkSize;
    const unsigned at = ring->tail % kRingSize;
    const unsigned first = kRingSize - at < count ? kRingSize - at : count;
    memcpy(chunk, ring->bytes + at, first);
    memcpy(chunk + first, ring->bytes, count - first);
    ring->tail += count;
    *dropped = 0;
    if (count == 0) {
        *dropped = ring->dropped;
        ring->dropped = 0;
    }
    if (locked)
        pthread_mutex_unlock(&ring->lock);
    return count;
}

// until there's something to write: false once it's to stop and nothing is left
bool WaitForLines(LineRing *ring, bool *sync)
{
    pthread_mutex_lock(&ring->lock);
    while (!ring->stop && !ring->sync && ring->head == ring->tail && !ring->dropped)
        pthread_cond_wait(&ring->wake, &ring->lock);
    const bool more = ring->sync || ring->head != ring->tail || ring->dropped;
    *sync = ring->sync;
    ring->sync = false;
    pthread_mutex_unlock(&ring->lock);
    return more;
}

int DroppedLine(char *text, unsigned size, unsigned dropped, const char *why)
{
    return snprintf(text, size, "[--:--.---] [WARN] [Log] %u line(s) left out: %s\n", dropped, why);
}

void WriteFileAll(const char *data, unsigned size)
{
    while (size > 0 && gLogFile >= 0) {
        const int wrote = _write(gLogFile, data, size);
        if (wrote <= 0)
            return;  // a full disk: there is nowhere to say it
        data += wrote;
        size -= (unsigned)wrote;
    }
}

// under gFileLock
void DrainFile(bool sync)
{
    static char chunk[kChunkSize];
    const unsigned long long start = Milliseconds();
    unsigned dropped, count;
    while ((count = Take(&gFileRing, chunk, &dropped)) != 0)
        WriteFileAll(chunk, count);
    if (dropped) {
        char text[96];
        WriteFileAll(text, (unsigned)DroppedLine(text, sizeof(text), dropped, "the log buffer was full"));
    }
    if (sync && gLogFile >= 0)
        _commit(gLogFile);
    const unsigned took = (unsigned)(Milliseconds() - start);
    if (took > gWorstWriteMs)
        gWorstWriteMs = took;
}

void *WriterMain(void *)
{
    bool sync;
    while (WaitForLines(&gFileRing, &sync)) {
        pthread_mutex_lock(&gFileLock);
        DrainFile(sync);
        pthread_mutex_unlock(&gFileLock);
    }
    return NULL;
}

void *MirrorMain(void *)
{
    static char chunk[kChunkSize];
    bool sync, open = true;
    while (WaitForLines(&gStdoutRing, &sync)) {
        unsigned dropped, count;
        // a launcher that's gone: the lines are taken and not written
        while ((count = Take(&gStdoutRing, chunk, &dropped)) != 0)
            open = open && PortPcWriteStdout(chunk, count);
        if (dropped && open) {
            char text[96];
            const int length = DroppedLine(text, sizeof(text), dropped, "stdout wasn't read in time (carlnx.log has them)");
            open = PortPcWriteStdout(text, (unsigned)length);
        }
    }
    gMirrorDone = 1;
    return NULL;
}

// ---- stderr and the prints: each line once; one said again is counted, and logged at its 10th, 100th, ... time ----

struct SeenLine
{
    unsigned hash, count;
};

// the start's own report, not a problem (as switch_diag.c's)
bool IsInformational(const char *line)
{
    if (strncmp(line, "[INFO]", 6) == 0 || strncmp(line, "diagnostics: ", 13) == 0 || strncmp(line, "paths: ", 7) == 0 ||
        strncmp(line, "rate: ", 6) == 0)
        return true;
    return strncmp(line, "SDL2: pad ", 10) == 0 && strstr(line, ", type ") != NULL;
}

void LogCaptured(Capture *from, unsigned length)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static SeenLine seen[64];
    static unsigned next;
    char *line = from->line;
    while (length > 0 && (line[length - 1] == '\r' || line[length - 1] == ' '))
        length--;
    line[length] = '\0';
    if (length == 0)
        return;
    unsigned hash = 2166136261u, count = 1, i;
    for (i = 0; i < length; i++)
        hash = (hash ^ (unsigned char)line[i]) * 16777619u;
    pthread_mutex_lock(&lock);
    for (i = 0; i < 64; i++)
        if (seen[i].count && seen[i].hash == hash)
            break;
    if (i < 64) {
        count = ++seen[i].count;
    } else {
        seen[next].hash = hash;
        seen[next].count = 1;
        next = (next + 1) % 64;
    }
    pthread_mutex_unlock(&lock);
    if (!PortSwitchLogDue(count))
        return;
    int level = IsInformational(line) ? SWITCH_LOG_INFO : from->level;
    if (strncmp(line, "[ERROR]", 7) == 0 || strncmp(line, "[FATAL]", 7) == 0)
        level = SWITCH_LOG_ERROR;
    if (count == 1)
        PortSwitchLogLevelV(level, "[%s] %s", from->tag, line);
    else
        PortSwitchLogLevelV(level, "[%s] (%u times) %s", from->tag, count, line);
}

void *CaptureMain(void *parameter)
{
    Capture *from = (Capture *)parameter;
    char bytes[4096];
    unsigned length = 0;
    int got;
    while ((got = _read(from->pipe, bytes, sizeof(bytes))) > 0) {
        if (!gMirrorWanted && from->shown >= 0)
            _write(from->shown, bytes, (unsigned)got);
        for (int i = 0; i < got; i++) {
            if (bytes[i] == '\n' || length == sizeof(from->line) - 1) {
                LogCaptured(from, length);
                length = 0;
            }
            if (bytes[i] != '\n')
                from->line[length++] = bytes[i];
        }
    }
    LogCaptured(from, length);
    from->done = 1;
    return NULL;
}

void WaitUntil(volatile int *done, int milliseconds)
{
    for (int i = 0; i < milliseconds && !*done; i += 5)
        usleep(5000);
}

void Release(Capture *from)
{
    if (!from->running)
        return;
    from->running = false;
    fflush(from->stream);
    _dup2(from->shown, from->fd);  // closes the pipe's last writing end: the reader takes what's left and ends
    WaitUntil(&from->done, kStdoutWaitMs);
}

void Start(Capture *from, FILE *stream)
{
    int ends[2];
    pthread_t reader;
    if (from->running)
        return;
    fflush(stream);
    from->stream = stream;
    from->shown = _dup(from->fd);
    if (_pipe(ends, 64 * 1024, _O_BINARY | _O_NOINHERIT) != 0)
        return;
    from->pipe = ends[0];
    if (_dup2(ends[1], from->fd) != 0) {
        _close(ends[0]);
        _close(ends[1]);
        return;
    }
    _close(ends[1]);
    setvbuf(stream, NULL, _IONBF, 0);
    from->running = pthread_create(&reader, NULL, CaptureMain, from) == 0;
    if (!from->running && from->shown >= 0)
        _dup2(from->shown, from->fd);
}

// ---- breadcrumbs: the last things the game began, for the crash report ----

struct Crumb
{
    const char *what;
    unsigned long long ms;
    int a, b;
};
const unsigned kCrumbs = 32;
Crumb gCrumbs[kCrumbs];
unsigned gCrumbNext;

}  // namespace

void PortPcLogMirror(bool wanted) { gMirrorWanted = wanted; }

// one line of the crash report, on the crashed thread: in the file when this returns
void PortPcLogCrashLine(const char *line)
{
    if (!gCrashing) {
        // time for what stderr had just before it. (PeekNamedPipe can't tell: it waits for the reader's own read)
        if (gStderr.running)
            usleep(20000);
        gCrashing = 1;
    }
    PortSwitchLogFatal("%s", line);
    if (!gStderr.running || !gMirrorWanted) {
        const int shown = gStderr.running ? gStderr.shown : 2;
        _write(shown, line, (unsigned)strlen(line));
        _write(shown, "\n", 1);
    }
}

void PortPcLogCrashEnd()
{
    const unsigned from = gCrumbNext > 12 ? gCrumbNext - 12 : 0;
    if (gCrumbNext > from)
        PortPcLogCrashLine("the last things the game began:");
    for (unsigned i = from; i < gCrumbNext; i++) {
        const Crumb &crumb = gCrumbs[i % kCrumbs];
        char text[160];
        snprintf(text, sizeof(text), "  %llu ms ago: %s %d %d", Milliseconds() - crumb.ms, crumb.what ? crumb.what : "?",
                 crumb.a, crumb.b);
        PortPcLogCrashLine(text);
    }
    // the launcher's copy, while it reads
    for (int i = 0; gMirrorRunning && i < kStdoutWaitMs && gStdoutRing.head != gStdoutRing.tail; i++)
        usleep(1000);
    usleep(20000);
}

extern "C" {

void PortSwitchDiagPush(int level, const char *line, unsigned size)
{
    // both in one go, so that two threads' lines are in the same order in the file and on stdout
    static bool broken;
    const bool locked = gMirrorWanted && Lock(&gOrderLock, &broken);
    Push(&gFileRing, level, line, size);
    if (gMirrorWanted)
        Push(&gStdoutRing, level, line, size);
    if (locked)
        pthread_mutex_unlock(&gOrderLock);
}

void PortSwitchDiagFlush(void)
{
    static bool broken;
    const bool locked = Lock(&gFileLock, &broken);
    DrainFile(true);
    if (locked)
        pthread_mutex_unlock(&gFileLock);
}

bool PortSwitchDiagOpen(const char *path, const char *header)
{
    if (gMirrorWanted && !gMirrorRunning) {
        PortPcWriteStdout(header, (unsigned)strlen(header));
        gMirrorRunning = pthread_create(&gMirror, NULL, MirrorMain, NULL) == 0;
    }
    gLogFile = _open(path, _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY | _O_NOINHERIT, 0666);
    if (gLogFile < 0)
        fprintf(stderr, "[ERROR] carlnx_dev: can't write %s: %s\n", path, strerror(errno));
    pthread_mutex_lock(&gFileLock);
    WriteFileAll(header, (unsigned)strlen(header));
    pthread_mutex_unlock(&gFileLock);
    gWriterRunning = pthread_create(&gWriter, NULL, WriterMain, NULL) == 0;
    return gLogFile >= 0;
}

void PortSwitchDiagLogSummary(void)
{
    PortSwitchLogInfo("[Log] slowest write this session: %u ms (on the writer thread)", gWorstWriteMs);
}

void PortSwitchDiagClose(void)
{
    if (gWriterRunning) {
        pthread_mutex_lock(&gFileRing.lock);
        gFileRing.stop = true;
        pthread_cond_signal(&gFileRing.wake);
        pthread_mutex_unlock(&gFileRing.lock);
        pthread_join(gWriter, NULL);
        gWriterRunning = false;
    }
    pthread_mutex_lock(&gFileLock);
    DrainFile(true);
    if (gLogFile >= 0)
        _close(gLogFile);
    gLogFile = -1;
    pthread_mutex_unlock(&gFileLock);
    if (gMirrorRunning) {
        pthread_mutex_lock(&gStdoutRing.lock);
        gStdoutRing.stop = true;
        pthread_cond_signal(&gStdoutRing.wake);
        pthread_mutex_unlock(&gStdoutRing.lock);
        // not joined: it may be waiting on a launcher that doesn't read, and ends with the process
        WaitUntil(&gMirrorDone, kStdoutWaitMs);
        gMirrorRunning = false;
    }
}

void PortSwitchDiagCaptureStderr(void)
{
    Start(&gStderr, stderr);
    Start(&gPrints, stdout);
}

void PortSwitchBreadcrumb(const char *what, int a, int b)
{
    Crumb &crumb = gCrumbs[__sync_fetch_and_add(&gCrumbNext, 1) % kCrumbs];
    crumb.ms = Milliseconds();
    crumb.a = a;
    crumb.b = b;
    crumb.what = what;
}

}  // extern "C"

void PortPcLogClose()
{
    Release(&gPrints);
    Release(&gStderr);
    PortSwitchLogShutdown();
}
