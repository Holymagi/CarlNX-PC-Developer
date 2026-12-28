// CarlNX PC Developer: the .cs scripts' runner (platform/pc_dev/pc_cleo.cpp) on scripts put together here. The game is
// a stand-in: its script class with a few of its commands, and CLEO's texts, keys and vehicles kept for the checks.
#include "Control/script.h"
#include "Control/commands.h"
#include "Core/Timer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

#include "../platform/platform.h"
#include "../platform/pc_dev/pc_cleo.h"
#include "../platform/pc_dev/pc_cli.h"
#include "../platform/pc_dev/pc_vfs.h"

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

unsigned long long PortNanoseconds() { return (unsigned long long)clock() * 1000000ull; }

static std::string logged;
extern "C" void PortSwitchDiagPush(int, const char *line, unsigned size) { logged.append(line, size); }
extern "C" void PortSwitchDiagFlush(void) {}
extern "C" void PortSwitchDiagClose(void) {}
extern "C" bool PortSwitchDiagOpen(const char *, const char *) { return true; }

// ---- the game ----

UInt8 CTheScripts::ScriptSpace[SIZE_SCRIPT_SPACE];
uint32 CTimer::m_snTimeInMilliseconds;
static int switches, commands, key;
static std::string shown;

void CTheScripts::ReinitialiseSwitchStatementData() { switches++; }

void CRunningScript::Init() { memset((void *)this, 0, sizeof(*this)); }

void CRunningScript::UpdatePC(Int32 label)
{
    PCPointer = label < 0 ? BaseAddressOfThisScript - label : &CTheScripts::ScriptSpace[label];
}

void CRunningScript::UpdateCompareFlag(Bool8 result)  // script5.cpp's
{
    if (NotForLatestExpression)
        result = !result;
    if (AndOrState == 0)
        CmpFlag = result;
    else if (AndOrState <= ANDOR_ALL_MAX) {
        CmpFlag &= result;
        AndOrState--;
    } else {
        CmpFlag |= result;
        AndOrState = AndOrState == ANDOR_ANY_MIN ? 0 : AndOrState - 1;
    }
}

static Int32 Take(CRunningScript *s)
{
    const int type = *s->PCPointer++;
    Int32 value = 0;
    if (type == ARGLIST_VALUE8)
        return (signed char)*s->PCPointer++;
    memcpy(&value, s->PCPointer, type == ARGLIST_LOCAL ? 2 : 4);
    s->PCPointer += type == ARGLIST_LOCAL ? 2 : 4;
    return type == ARGLIST_LOCAL ? s->Locals[value] : value;
}

Int8 CRunningScript::ProcessOneCommand()
{
    const int word = PCPointer[0] | PCPointer[1] << 8;
    commands++;
    PCPointer += 2;
    NotForLatestExpression = (word & COMMAND_NOT_FLAG) ? TRUE : FALSE;
    switch (word & COMMAND_ID_MASK) {
    case COMMAND_NOP: return 0;
    case COMMAND_WAIT: ActivateTime = CTimer::m_snTimeInMilliseconds + Take(this); return 1;
    case COMMAND_GOTO: UpdatePC(Take(this)); return 0;
    case COMMAND_GOTO_IF_FALSE: {
        const Int32 label = Take(this);
        if (!CmpFlag)
            UpdatePC(label);
        return 0;
    }
    case COMMAND_START_NEW_SCRIPT: Take(this); shown += "[main thread]"; return 0;
    case COMMAND_AND_OR:
        AndOrState = Take(this);
        CmpFlag = AndOrState >= ANDOR_ALL_MIN && AndOrState <= ANDOR_ALL_MAX;
        if (AndOrState)
            AndOrState++;
        return 0;
    }
    return -1;
}

extern "C" int PortPcCleoKey(int wanted) { return wanted == key; }
extern "C" void PortPcCleoTextBox(const char *text) { shown += std::string("[box ") + text + "]"; }
extern "C" void PortPcCleoText(char *text, unsigned time, int now)
{
    char line[600];
    snprintf(line, sizeof(line), "[%s %u %s]", now ? "now" : "text", time, text);
    shown += line;
}
extern "C" void PortPcCleoBigText(char *text, unsigned time, int style)
{
    char line[600];
    snprintf(line, sizeof(line), "[big %u %d %s]", time, style, text);
    shown += line;
}
extern "C" int PortPcCleoVehicle(int what, int handle, int value, int *result)
{
    static int engine;
    if (handle != 77)
        return 0;
    if (what == PC_CLEO_SET_ENGINE)
        engine = value;
    *result = what == PC_CLEO_ENGINE ? engine : 5;
    return 1;
}
extern "C" int PortPcCleoVehicleName(int model, char name[8])
{
    memcpy(name, "INFERNUS", 8);
    return model == 411;
}

// ---- putting a script together ----

struct Code
{
    std::string bytes;
    Code &Raw(unsigned value, int size)
    {
        for (int i = 0; i < size; i++)
            bytes += (char)(value >> 8 * i);
        return *this;
    }
    Code &Op(int opcode) { return Raw(opcode, 2); }
    Code &Int(int value) { return Raw(ARGLIST_VALUE, 1).Raw(value, 4); }
    Code &Byte(int value) { return Raw(ARGLIST_VALUE8, 1).Raw(value, 1); }
    Code &Float(float value)
    {
        unsigned bits;
        memcpy(&bits, &value, 4);
        return Raw(ARGLIST_FLOAT, 1).Raw(bits, 4);
    }
    Code &Var(int index) { return Raw(ARGLIST_LOCAL, 1).Raw(index, 2); }
    Code &Global(int at) { return Raw(ARGLIST_GLOBAL, 1).Raw(at, 2); }
    Code &TextVar(int index) { return Raw(ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE, 1).Raw(index, 2); }
    Code &ShortTextVar(int index) { return Raw(ARGLIST_LOCAL_TEXT_LABEL_VARIABLE, 1).Raw(index, 2); }
    Code &Array(int start, int index) { return Raw(ARGLIST_LOCAL_ARRAY, 1).Raw(start, 2).Raw(index, 2).Raw(0, 2); }
    Code &Str(const char *text)
    {
        Raw(ARGLIST_LONG_TEXT_LABEL, 1).Raw((unsigned)strlen(text), 1);
        bytes += text;
        return *this;
    }
    Code &End() { return Raw(ARGLIST_END, 1); }
    Code &Wait(int time) { return Op(COMMAND_WAIT).Int(time); }
    int Here() const { return -(int)bytes.size(); }  // a label
    // a jump's place for a label that comes later
    Code &Later(size_t *place)
    {
        Raw(ARGLIST_VALUE, 1);
        *place = bytes.size();
        return Raw(0, 4);
    }
    void Label(size_t place)
    {
        const int here = Here();
        memcpy(&bytes[place], &here, 4);
    }
};

static std::string top;
static std::vector<std::string> made;

static std::string InCleo(const std::string &name) { return top + "\\sd\\switch\\CarlNX\\cleo\\" + name; }

static void Write(const std::string &name, const std::string &text)
{
    FILE *file = fopen(InCleo(name).c_str(), "wb");
    CHECK(file != NULL);
    if (!file)
        return;
    fwrite(text.data(), 1, text.size(), file);
    fclose(file);
    made.push_back(InCleo(name));
}

static std::string ReadBack(const std::string &name)
{
    char text[2000];
    FILE *file = fopen(InCleo(name).c_str(), "rb");
    if (!file)
        return "(none)";
    const size_t size = fread(text, 1, sizeof(text), file);
    fclose(file);
    return std::string(text, size);
}

static void Frames(int count)
{
    for (int i = 0; i < count; i++) {
        CTimer::m_snTimeInMilliseconds += 40;
        PortPcCleoProcess(40);
    }
}

// the only script there is, from a new game: what it shows in some frames
static std::string Play(const Code &code, int frames = 3)
{
    Write("test.cs", code.bytes);
    shown.clear();
    logged.clear();
    PortPcCleoInit();
    Frames(frames);
    return shown;
}

static bool Logged(const char *text)
{
    if (logged.find(text) != std::string::npos)
        return true;
    fprintf(stderr, "not logged: %s\nbut:\n%s", text, logged.c_str());
    return false;
}

static void Stops(int line, const Code &code, const char *why)
{
    Play(code, 3);
    if (!Logged(why) || logged.find("stopped at") != logged.rfind("stopped at")) {
        fprintf(stderr, "%s:%d: that one\n", __FILE__, line);
        failures++;
    }
}
#define STOPS(code, why) Stops(__LINE__, code, why)

static Code Nop() { return Code().Op(COMMAND_NOP); }

// ---- the checks ----

static void CheckRunning()
{
    // a loop with a wait: once at the start, then each 100 ms at 40 ms a frame; the timer at 32@
    Code loop = Nop();
    const int again = loop.Here();
    loop.Op(0x0a8e).Var(0).Byte(1).Var(0).Op(0x0ad1).Str("%d at %d").Int(50).Var(0).Var(32).End();
    loop.Wait(100).Op(COMMAND_GOTO).Int(again);
    CHECK(Play(loop, 7) == "[now 50 1 at 40][now 50 2 at 160][now 50 3 at 280]");
    CHECK(Logged("[INFO] [CLEO] test.cs started (") && switches == 3);
    // a new game or a load starts it again
    PortPcCleoInit();
    shown.clear();
    Frames(1);
    CHECK(shown == "[now 50 1 at 40]");

    CHECK(Play(Nop().Op(COMMAND_TERMINATE_THIS_SCRIPT)) == "" && Logged("test.cs ended at 0x0002"));
    CHECK(Play(Nop().Op(0x0a93)) == "" && Logged("test.cs ended at 0x0002"));
    CHECK(Play(Nop().Op(COMMAND_START_NEW_SCRIPT).Int(500).Op(0x0a93)) == "[main thread]");

    // gosubs, and CLEO's own on a condition
    size_t sub, no;
    Code gosub = Nop();
    gosub.Op(COMMAND_GOSUB).Later(&sub).Op(0x0ab0).Byte(9).Op(0x0aa0).Later(&no).Op(0x0aca).Str("end").Op(0x0a93);
    gosub.Label(sub);
    gosub.Op(0x0aca).Str("sub").Op(COMMAND_RETURN);
    gosub.Label(no);
    gosub.Op(0x0aca).Str("no key").Op(0x0aa1).Op(0x0aca).Str("not here");
    key = 0;
    CHECK(Play(gosub) == "[box sub][box no key][box end]");
    key = 9;
    CHECK(Play(gosub) == "[box sub][box end]");

    // a function: its own locals, a text, two values back and its condition, in an "if and" with a "not"
    size_t function, isFalse;
    Code call = Nop();
    call.Op(0x0a8e).Byte(1).Byte(2).Var(0).Op(COMMAND_AND_OR).Byte(1).Op(0x0ab0).Byte(9);
    call.Op(0x8ab1).Later(&function).Byte(3).Var(0).Byte(10).Str("hey").Var(5).Var(6).End();
    call.Op(COMMAND_GOTO_IF_FALSE).Later(&isFalse);
    call.Op(0x0ad0).Str("true %d %d %d").Int(1).Var(0).Var(5).Var(6).End().Op(0x0a93);
    call.Label(isFalse);
    call.Op(0x0aca).Str("false").Op(0x0a93);
    call.Label(function);
    call.Op(0x0ad0).Str("%s %d").Int(1).Var(2).Var(3).End();
    call.Op(0x0a90).Var(0).Var(1).Var(0).Op(0x0ab0).Byte(8);
    call.Op(0x0ab2).Byte(2).Var(0).Byte(-4).End();
    CHECK(Play(call) == "[text 1 hey 0][text 1 true 3 30 -4]");
    key = 8;
    CHECK(Play(call) == "[text 1 hey 0][box false]");

    // one starts another, with an argument, and ends it by its name
    Write("other.cs", Nop().Op(0x0ace).Str("other %d").Var(0).End().Wait(0).Op(0x0aca).Str("again").Op(0x0a93).bytes);
    CHECK(remove(InCleo("other.cs").c_str()) == 0);
    Write("other.s", Nop().Op(0x0ace).Str("other %d").Var(0).End().Wait(0).Op(0x0aca).Str("again").Op(0x0a93).bytes);
    CHECK(Play(Nop().Op(0x0a92).Str("other.s").Byte(7).End().Op(0x0a93)) == "[box other 7][box again]");
    CHECK(Play(Nop().Op(0x0a92).Str("other.s").Byte(7).End().Wait(0).Op(0x0aba).Str("other.s").Op(0x0a93)) ==
          "[box other 7]");
    CHECK(Play(Nop().Op(0x0a92).Str("none.s").Byte(7).End().Op(0x0aca).Str("on").Op(0x0a93)) == "[box on]");
    CHECK(Logged("test.cs couldn't start none.s"));
}

static void CheckValues()
{
    Code numbers = Nop();
    numbers.Op(0x0a8f).Byte(5).Byte(7).Var(0).Op(0x0a91).Byte(-9).Byte(2).Var(1).Op(0x0b14).Byte(9).Byte(4).Var(2);
    numbers.Op(0x0b10).Byte(6).Byte(3).Var(3).Op(0x0b16).Byte(1).Byte(4).Var(4).Op(0x0b18).Var(4).Byte(1);
    numbers.Op(0x0b1a).Var(3).Op(0x0aee).Float(2.0f).Float(3.0f).Var(5).Op(0x0aef).Float(8.0f).Float(2.0f).Var(6);
    numbers.Op(0x0ad0).Str("%d %d %d %d %d %.1f %.2f 100%%").Int(1);
    numbers.Var(0).Var(1).Var(2).Var(3).Var(4).Var(5).Var(6).End().Op(0x0a93);
    CHECK(Play(numbers) == "[text 1 -2 -4 1 -3 17 8.0 3.00 100%]");

    // an array, a global, shared variables and text variables, cut to their size
    Code places = Nop();
    places.Op(0x0a8e).Byte(2).Byte(0).Var(9).Op(0x0a8e).Byte(40).Byte(2).Array(10, 9);
    places.Op(0x0a8e).Var(12).Byte(0).Global(400).Op(0x0ab3).Byte(5).Global(400).Op(0x0ab4).Byte(5).Var(0);
    places.Op(0x0ad3).ShortTextVar(1).Str("%s-%03d").Str("abcdef").Byte(7).End().Op(0x0adb).Int(411).TextVar(3);
    places.Op(0x0acf).Str("%d %s %s").Int(1000).Byte(2).Var(0).ShortTextVar(1).TextVar(3).End().Op(0x0a93);
    CHECK(Play(places) == "[big 1000 2 42 abcdef-0 INFERNUS]");

    // memory of its own, by a pointer to its middle too
    Code memory = Nop();
    memory.Op(0x0ac8).Int(20).Var(0).Op(0x0ad3).Var(0).Str("%s").Str("0123456789012345678901234567890").End();
    memory.Op(0x0a8e).Var(0).Byte(15).Var(1).Op(0x0aca).Var(0).Op(0x0aca).Var(1).Op(0x0ac9).Var(0).Op(0x0aca).Var(1);
    CHECK(Play(memory) == "[box 0123456789012345678][box 5678]");
    CHECK(Logged("opcode 0ACA: a pointer that isn't to memory of its own"));

    // vehicles; a message with a broken ~token~, and one that is too long
    Code vehicle = Nop();
    vehicle.Op(0x0abf).Byte(77).Byte(1).Op(0x0ab7).Byte(77).Var(0).Op(0x0ace).Str("%d ~r~red ~x").Var(0).End();
    vehicle.Op(0x0ad1).Str("%500d").Byte(1).Byte(1).End().Op(0x0a93);
    CHECK(Play(vehicle) == "[box 5 ~r~red ][now 1 " + std::string(399, ' ') + "]");
}

static void CheckFiles()
{
    Code write = Nop();
    write.Op(0x0ae5).Str("CLEO\\saved").Op(0x0a9a).Str("CLEO\\saved\\a.txt").Str("wb").Var(0);
    write.Op(0x0ad8).Var(0).Str("one\n").Op(0x0ad9).Var(0).Str("%d\n").Byte(2).End().Op(0x0a9b).Var(0);
    write.Op(0x0a9a).Str("cleo/saved/a.txt").Int('r' | 'b' << 8).Var(0).Op(0x0a9c).Var(0).Var(1);
    write.Op(0x0ad7).Var(0).TextVar(2).Byte(16).Op(0x0a9d).Var(0).Byte(1).Var(6);
    write.Op(0x0ad5).Var(0).Byte(0).Byte(0).Op(0x0ad6).Var(0);
    write.Op(0x0ad0).Str("%d %s%c").Byte(1).Var(1).TextVar(2).Var(6).End().Op(0x0a9b).Var(0).Op(0x0a93);
    CHECK(Play(write) == "[text 1 6 one\n2]" && ReadBack("saved\\a.txt") == "one\n2\n");
    made.push_back(InCleo("saved"));
    made.push_back(InCleo("saved\\a.txt"));

    Write("t.ini", "; mine\r\n[Other]\r\nspeed=1\r\n[Main]\r\nSpeed = 25\r\nname=\"CJ\"\r\n\r\n[Last]\r\n");
    Code ini = Nop();
    ini.Op(0x0af0).Str("cleo\\t.ini").Str("main").Str("speed").Var(0);
    ini.Op(0x0af4).Str("CLEO\\t.ini").Str("Main").Str("name").TextVar(1);
    ini.Op(0x0af0).Str("cleo\\t.ini").Str("main").Str("none").Var(5);
    ini.Op(0x0af1).Byte(30).Str("cleo\\t.ini").Str("Main").Str("speed");
    ini.Op(0x0af3).Float(1.5f).Str("cleo\\t.ini").Str("Main").Str("size");
    ini.Op(0x0af5).Str("x y").Str("cleo\\t.ini").Str("New").Str("key");
    ini.Op(0x0ad0).Str("%d %s %x").Byte(1).Var(0).TextVar(1).Var(5).End().Op(0x0a93);
    CHECK(Play(ini) == "[text 1 25 CJ 80000000]");
    CHECK(ReadBack("t.ini") == "; mine\r\n[Other]\r\nspeed=1\r\n[Main]\r\nspeed=30\r\nname=\"CJ\"\r\nsize=1.5\r\n\r\n"
                               "[Last]\r\n[New]\r\nkey=x y\r\n");

    // nothing outside the cleo folder, for reading or writing
    const char *const outside[] = {"data\\gta.dat", "..\\x.txt", "cleo\\..\\..\\x.txt", "C:\\x.txt", "\\x.txt",
                                   "cleo\\x:y", "cleo"};
    for (int i = 0; i < 7; i++) {
        Code file = Nop();
        size_t isFalse;
        file.Op(0x0a9a).Str(outside[i]).Str("wb").Var(0).Op(COMMAND_GOTO_IF_FALSE).Later(&isFalse);
        file.Op(0x0aca).Str("opened");
        file.Label(isFalse);
        file.Op(0x0ad6).Var(0).Op(0x0a93);
        CHECK(Play(file) == "");
    }
}

static void CheckStops()
{
    // what only the 32-bit PC game has: the opcode, its place and why, and the others go on
    Write("zz.cs", Nop().Wait(0).Wait(0).Op(0x0aca).Str("still here").Op(0x0a93).bytes);
    CHECK(Play(Nop().Op(0x0a8c).Int(0x969161).Byte(1).Byte(1).Byte(0), 4) == "[box still here]");
    CHECK(Logged("[ERROR] [CLEO] test.cs stopped at 0x0002, opcode 0A8C: write_memory: the 32-bit PC game's memory"));
    CHECK(remove(InCleo("zz.cs").c_str()) == 0);
    STOPS(Nop().Op(0x0a8d).Int(0x969161).Byte(1).Byte(0).Var(0), "at 0x0002, opcode 0A8D: read_memory");
    STOPS(Nop().Op(0x0aa5).Int(0x400000).Byte(0).Byte(0).End(), "opcode 0AA5: call_function: x86 code");
    STOPS(Nop().Op(0x0aa6), "opcode 0AA6: call_method: x86 code");
    STOPS(Nop().Op(0x0aa7), "opcode 0AA7: call_function_return: x86 code");
    STOPS(Nop().Op(0x0aa8), "opcode 0AA8: call_method_return: x86 code");
    STOPS(Nop().Op(0x0aac).Str("a.mp3").Var(0), "opcode 0AAC: CLEO's audio streams");
    STOPS(Nop().Op(0x7123), "opcode 7123: no command of the game's or of CLEO's");
    STOPS(Nop().Op(0x0999), "opcode 0999: no command that this game has");

    // broken ones
    STOPS(Nop(), "a jump out of the script, or no end to it");
    STOPS(Nop().Op(COMMAND_GOTO).Int(-5000), "at 0x0002, opcode 0002: a jump out of the script");
    STOPS(Nop().Op(COMMAND_GOTO).Int(0), "a jump out of the script");
    STOPS(Nop().Op(COMMAND_RETURN), "a return with no gosub");
    STOPS(Nop().Op(COMMAND_GOSUB).Int(-2), "a gosub inside eight others");
    STOPS(Nop().Op(COMMAND_START_NEW_SCRIPT).Int(-2).End(), "opcode 004F: a thread of this script's own");
    STOPS(Nop().Op(0x0ab1).Int(-2).Byte(0).End(), "64 functions deep");
    STOPS(Nop().Op(0x0ab1).Int(-2).Byte(33).End(), "more than 32 arguments");
    STOPS(Nop().Op(0x0ab2).Byte(0).End(), "a function's return outside one");
    STOPS(Nop().Op(0x0a91).Byte(1).Byte(0).Var(0), "a division by zero");
    STOPS(Nop().Op(0x0a8e).Byte(1).Byte(0).Var(34), "a local variable past the last one");
    STOPS(Nop().Op(0x0a8e).Byte(1).Byte(0).Byte(3), "something else where a variable belongs");
    STOPS(Nop().Op(0x0a8e).Byte(1).Str("a").Var(0), "text where a number belongs");
    STOPS(Nop().Op(0x0aca).Int(0x969161), "a pointer that isn't to memory of its own");
    STOPS(Nop().Op(0x0ad0).Str("%d %d").Byte(1).Byte(1).End(), "too few arguments");
    STOPS(Nop().Op(0x0ad0).Str("%n").Byte(1).Byte(1).End(), "a letter in a text format");
    STOPS(Nop().Op(0x0ad0).Str("%99999d").Byte(1).Byte(1).End(), "a broken text format");
    STOPS(Nop().Op(0x0abe).Byte(1), "a vehicle that doesn't exist");
    STOPS(Nop().Op(0x0acb).Str("a").Byte(1).Byte(8), "a text style");
    STOPS(Nop().Op(0x0a9d).Byte(1).Int(500).Var(0), "more bytes than the variables hold");
    // no wait: a million commands, then the others' turn
    commands = 0;
    STOPS(Nop().Op(COMMAND_GOTO).Int(-2), "at 0x0002, opcode 0002: a loop without a wait");
    CHECK(commands == 1000000);

    char state[200];
    PortPcCleoState(state, sizeof(state));
    CHECK(state[0] == 0);
}

int main()
{
    char start[512], name[64];
    CHECK(getcwd(start, sizeof(start)) != NULL);
    snprintf(name, sizeof(name), "\\pc_dev_cleo_test_%d", (int)getpid());
    top = std::string(start) + name;
    const char *const folders[] = {"", "\\game", "\\sd", "\\sd\\switch", "\\sd\\switch\\CarlNX",
                                   "\\sd\\switch\\CarlNX\\cleo"};
    for (int i = 0; i < 6; i++) {
        CHECK(mkdir((top + folders[i]).c_str(), 0777) == 0);
        made.push_back(top + folders[i]);
    }
    gPcOptions.virtualSd = top + "\\sd";
    PortPcVfsStart(top + "\\sd", CASE_AUDIT_OFF, false);
    PortPcVfsSetGameFolder(top + "\\game");
    CHECK(chdir((top + "\\game").c_str()) == 0);

    Write("plugin.asi", "x");
    CHECK(Play(Nop().Op(0x0a93)) == "" && Logged("[WARN] [CLEO] plugin.asi is skipped: x86 code"));
    switches = 0;
    CheckRunning();
    CheckValues();
    CheckFiles();
    CheckStops();

    // the kinds of file, and --no-mods
    Write("empty.cs", "");
    Write(".off.cs", Nop().Op(0x0aca).Str("off").Op(0x0a93).bytes);
    CHECK(Play(Nop().Op(0x0aca).Str("on").Op(0x0a93)) == "[box on]");
    CHECK(Logged("empty.cs isn't run: it's empty"));
    gPcOptions.noMods = true;
    CHECK(Play(Nop().Op(0x0aca).Str("on").Op(0x0a93)) == "" && logged.empty());

    CHECK(chdir(start) == 0);
    for (size_t i = made.size(); i-- > 0;)
        if (remove(made[i].c_str()) != 0)
            rmdir(made[i].c_str());
    rmdir(InCleo("saved").c_str());
    for (size_t i = made.size(); i-- > 0;)
        rmdir(made[i].c_str());
    CHECK(access(top.c_str(), 0) != 0);
    if (failures) {
        fprintf(stderr, "pc_dev_cleo: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_cleo: ok\n");
    return 0;
}
