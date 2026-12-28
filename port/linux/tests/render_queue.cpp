// CarlNX: the render queue with commands larger than all of it (renderer/RWMBR/SDK/rq/RenderQueue.cpp and RQBuffer.cpp,
// as they are). A modded skin's vertices, 1143760 bytes, were copied past the end of the 1 MB queue. The queue's
// thread, the mutex and the semaphores are real; the backend is the one below, which checks each command's bytes.
// Linked with --wrap=malloc and --wrap=abort, for the memory running out. Run by ctest.
#include "RWMBR/SDK/rq/RenderQueue.h"
#include "RWMBR/SDK/rq/RQBackend.h"
#include "RWMBR/SDK/rq/RQBuffer.h"
#include "OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "OSWrapper/OS_BASE/OS/OSThread.h"

#include <pthread.h>
#include <semaphore.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static int failures;

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

// ---- the log, the model's name, and the memory

static std::string logged;
static void Log(const char *level, const char *format, va_list args)
{
    char line[512];
    vsnprintf(line, sizeof(line), format, args);
    logged += std::string(level) + line + "\n";
}
#define LOG(name, level)                                                                                               \
    extern "C" void name(const char *format, ...)                                                                      \
    {                                                                                                                  \
        va_list args;                                                                                                  \
        va_start(args, format);                                                                                        \
        Log(level, format, args);                                                                                      \
        va_end(args);                                                                                                  \
    }
LOG(PortSwitchLogWarn, "W ")
LOG(PortSwitchLogError, "E ")
LOG(PortSwitchLogFatal, "F ")
static bool Has(const char *text) { return logged.find(text) != std::string::npos; }

static const char *model = "";
extern "C" const char *PortPcRenderedModel(void) { return model; }

static bool noMemory;
static jmp_buf aborted;
extern "C" void *__real_malloc(size_t size);
extern "C" void *__wrap_malloc(size_t size) { return noMemory && size > 0x100000 ? NULL : __real_malloc(size); }
extern "C" void __wrap_abort(void) { longjmp(aborted, 1); }

// ---- the OS layer, as glue/rwmbr_os.cpp's

OSMutex OS_MutexCreate(const char *)
{
    pthread_mutex_t *mutex = new pthread_mutex_t;
    pthread_mutex_init(mutex, NULL);
    return (OSMutex)mutex;
}
void OS_MutexObtain(OSMutex mutex) { pthread_mutex_lock((pthread_mutex_t *)mutex); }
void OS_MutexRelease(OSMutex mutex) { pthread_mutex_unlock((pthread_mutex_t *)mutex); }
OSSemaphore OS_SemaphoreCreate()
{
    sem_t *semaphore = new sem_t;
    sem_init(semaphore, 0, 0);
    return (OSSemaphore)semaphore;
}
void OS_SemaphorePost(OSSemaphore semaphore) { sem_post((sem_t *)semaphore); }
void OS_SemaphoreWait(OSSemaphore semaphore) { sem_wait((sem_t *)semaphore); }

static OSThreadFunction threadFunction;
static void *RunThread(void *data)
{
    threadFunction(data);
    return NULL;
}
OSThreadHandle OS_ThreadLaunch(OSThreadFunction function, void *data, unsigned int, const char *, int, OSThreadPriority)
{
    pthread_t *thread = new pthread_t;
    threadFunction = function;
    pthread_create(thread, NULL, RunThread, data);
    return (OSThreadHandle)thread;
}
void OS_ThreadWait(OSThreadHandle thread) { pthread_join(*(pthread_t *)thread, NULL); }
void OS_ThreadClose(OSThreadHandle thread) { delete (pthread_t *)thread; }
void OS_ThreadMakeCurrent() {}
void OS_ThreadUnmakeCurrent() {}
void OS_ThreadSetValue(void *) {}
void OS_ThreadSleep(int) {}

static pthread_mutex_t sleepMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sleepCondition = PTHREAD_COND_INITIALIZER;
void PortRenderQueueSleep(bool (*hasWork)())
{
    pthread_mutex_lock(&sleepMutex);
    while (!hasWork())
        pthread_cond_wait(&sleepCondition, &sleepMutex);
    pthread_mutex_unlock(&sleepMutex);
}
void PortRenderQueueWake()
{
    pthread_mutex_lock(&sleepMutex);
    pthread_cond_signal(&sleepCondition);
    pthread_mutex_unlock(&sleepMutex);
}

bool IsLowSpecDevice() { return false; }
extern "C" int IsAndroidPaused;
int IsAndroidPaused;
unsigned long long portRateQueueWait;
unsigned portRateQueueFlushes, portRateQueueFinishes;

// ---- the backend: the bytes of each vertex and index command

RQBackend rqBackend;
static std::vector<unsigned> received;  // sizes, in order
static unsigned wrongBytes;

static unsigned char Byte(unsigned at, unsigned size) { return (unsigned char)(at * 7 + (at >> 8) + size); }

static void Receive(const char *data, unsigned size)
{
    for (unsigned i = 0; i < size; i++)
        wrongBytes += (unsigned char)data[i] != Byte(i, size);
    received.push_back(size);
}
static void Select(char *&data) { RQ_PopFromQueue<void *>(data); }
static void Update(char *&data)
{
    RQ_PopFromQueue<void *>(data);
    const unsigned size = RQ_PopFromQueue<unsigned>(data);
    if (size)
        Receive(RQ_GetDataQueue(data, size), size);
    else
        received.push_back(0);
}
static void Cpu(char *&data)
{
    const unsigned size = RQ_PopFromQueue<unsigned>(data);
    Receive(RQ_GetDataQueue(data, size), size);
}
static void Wrong(char *&) { failures++; }
void RQ_Command_rqFree(char *&);
void RQ_Command_rqCopy(char *&);

const char *RQSelectedBackend()
{
    for (int i = 0; i < RQC_MAX; i++)
        rqBackend.commands[i] = Wrong;
    rqBackend.commands[rqVertexBufferSelect] = rqBackend.commands[rqIndexBufferSelect] = Select;
    rqBackend.commands[rqVertexBufferUpdate] = rqBackend.commands[rqIndexBufferUpdate] = Update;
    rqBackend.commands[rqVertexBufferCPU] = rqBackend.commands[rqIndexBufferCPU] = Cpu;
    return "test";
}
void RQVertexBuffer::SetSafe() {}
void RQIndexBuffer::SetSafe() {}

struct TestVertexBuffer : RQVertexBuffer
{
};
struct TestIndexBuffer : RQIndexBuffer
{
    TestIndexBuffer() : RQIndexBuffer((RQIndexBufferFormat)0) {}
};

static std::vector<unsigned char> Data(unsigned size)
{
    std::vector<unsigned char> data(size + 1);
    for (unsigned i = 0; i < size; i++)
        data[i] = Byte(i, size);
    return data;
}
static unsigned Capacity() { return (unsigned)(renderQueue->queueEnd - renderQueue->queueStart); }

int main()
{
    const unsigned MB = 0x100000;
    // bmost.dff's first two meshes, as the renderer sends them
    const unsigned FIRST = 1143760, SECOND = 1261640;
    TestVertexBuffer vertices;
    TestIndexBuffer indices;
    std::vector<unsigned> sent;
    RenderQueue::Initialize();
    CHECK(Capacity() == MB);

    // as large as fits: the queue stays as it is. The command's 64 bytes and the alignment's 7 count
    vertices.Update(&Data(MB - 64 - 7)[0], MB - 64 - 7);
    sent.push_back(MB - 64 - 7);
    CHECK(Capacity() == MB && logged.empty());

    // a byte more than fits
    vertices.Update(&Data(MB - 64 - 6)[0], MB - 64 - 6);
    sent.push_back(MB - 64 - 6);
    CHECK(Capacity() > MB && Has("W [RenderQueue] grown from 1048576 to "));

    // the skin's, with its name in the log; the next one of the same size changes nothing
    logged.clear();
    model = " (model bmost, ID 15)";
    vertices.Update(&Data(SECOND)[0], SECOND);
    sent.push_back(SECOND);
    CHECK(Capacity() >= SECOND + 71 && Has(" for a 1261704 byte command (model bmost, ID 15)\n"));
    logged.clear();
    vertices.Update(&Data(FIRST)[0], FIRST);
    vertices.Update(&Data(SECOND)[0], SECOND);
    sent.push_back(FIRST);
    sent.push_back(SECOND);
    CHECK(logged.empty());

    // the other ways in: indices, and both sent with a draw
    indices.Update(&Data(2 * MB)[0], 2 * MB);
    RQVertexBuffer::Set(&Data(3 * MB)[0], 3 * MB, NULL);
    RQIndexBuffer::Set(&Data(4 * MB)[0], 4 * MB);
    sent.push_back(2 * MB);
    sent.push_back(3 * MB);
    sent.push_back(4 * MB);
    // RenderWare's most: 65536 vertices, eight sets of texture coordinates
    vertices.Update(&Data(65536 * 104)[0], 65536 * 104);
    sent.push_back(65536 * 104);
    CHECK(Capacity() >= 65536 * 104 + 71);

    // many of every size, while the thread draws
    logged.clear();
    for (unsigned i = 0; i < 3000; i++)
    {
        const unsigned size = i * 7919 % 9000 * 4;
        vertices.Update(&Data(size)[0], size);
        sent.push_back(size);
    }
    renderQueue->Finish();
    CHECK(received == sent && wrongBytes == 0);
    CHECK(logged.empty());  // no OVERRUN, and it hasn't grown again

    // no memory: it says so and stops, with the queue as it was and nothing written
    const std::vector<unsigned char> huge = Data(12 * MB);
    char *const start = renderQueue->queueStart, *const end = renderQueue->queueEnd;
    noMemory = true;
    volatile bool stopped = false;
    if (setjmp(aborted) == 0)
        vertices.Update(&huge[0], 12 * MB);
    else
        stopped = true;
    noMemory = false;
    CHECK(stopped && Has("F [RenderQueue] no memory for a 12582976 byte command (model bmost, ID 15): stopping"));
    CHECK(renderQueue->queueStart == start && renderQueue->queueEnd == end &&
          renderQueue->mainWorkPointer == renderQueue->mainPointer);
    renderQueue->Finish();
    CHECK(received == sent && wrongBytes == 0);

    // a command longer than what was asked for is named
    logged.clear();
    renderQueue->PrepareFor(Capacity() - 71);
    renderQueue->curQueueingCommand = rqVertexBufferCPU;
    char *const work = renderQueue->mainWorkPointer;
    renderQueue->mainWorkPointer = renderQueue->queueEnd + 8;
    renderQueue->ReportOverrun();
    renderQueue->mainWorkPointer = work;
    CHECK(Has("E [RenderQueue] OVERRUN: rqVertexBufferCPU wrote 8 bytes past the queue's end"));

    RenderQueue::Kill();
    if (failures)
    {
        fprintf(stderr, "render_queue: %d failed\n", failures);
        return 1;
    }
    printf("render_queue: ok\n");
    return 0;
}
