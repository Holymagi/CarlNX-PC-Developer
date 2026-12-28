// CarlNX PC Developer: the cleo folder's scripts (pc_cleo.h). The game's own commands are run by its
// CRunningScript::ProcessOneCommand; CLEO's, from 0A8C, and the few that would touch the game's list of scripts are
// here, with every argument, variable and jump checked. The opcodes are as CLEO 4 numbers them.
#include "Control/script.h"
#include "Control/commands.h"
#include "Core/Timer.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <map>
#include <string>
#include <vector>

#include "../platform.h"
#include "pc_cleo.h"
#include "pc_cli.h"
#include "pc_mods.h"

namespace {

const char kFolder[] = "sdmc:/switch/CarlNX/cleo/";
const unsigned MOST_BYTES = 4 << 20;     // of a script
const unsigned SPARE_BYTES = 512;        // zeros after it, for a command cut off by its end
const unsigned MOST_COMMANDS = 1000000;  // in a frame: a loop with no wait
const unsigned MOST_SCRIPTS = 128;
const unsigned MOST_CALLS = 64;
const int KEPT_LOCALS = 32;  // what 0AB1 saves and 0AB2 brings back: all but the timers
const int MOST_SHARED = 0x400;
const int FIRST_CLEO = 0x0a8c;
// what 0AC8 gives in place of a pointer: a number of its own for each byte, 64 KB for each block
const unsigned BLOCKS_AT = 0x60000000, BLOCK_SIZE = 0x10000, MOST_BLOCKS = 0x400;
const int FILES_AT = 0x50000001, MOST_FILES = 32;
const unsigned TEXTS = 32, TEXT_SIZE = 400, BIG_TEXT_SIZE = 128;  // messages.h's and hud.h's

struct Call
{
    UInt8 *back;  // after 0AB1's arguments: the variables for what the function gives
    Int32 locals[KEPT_LOCALS];
    UInt8 *stack[MAX_STACK_DEPTH];
    UInt16 depth, andOr;
    Bool8 flag, negated;
    std::vector<unsigned> texts;  // blocks made for its text arguments
};

struct Script
{
    CRunningScript run;
    std::string file;
    std::vector<UInt8> code;
    unsigned size;
    std::vector<Call> calls;
    bool ended;
};

struct Place
{
    UInt8 *at;
    unsigned room;
    unsigned text;  // 8 or 16 for a text variable, 0 for a number
};

std::vector<Script *> gScripts;
std::map<unsigned, std::vector<char> > gBlocks;
unsigned gNextBlock;
FILE *gFiles[MOST_FILES];
Int32 gShared[MOST_SHARED];
bool gRestart = true;
bool gSaidSaving, gSaidOutside;

Script *gNow;  // running, and where, for a crash's report
unsigned gNowAt;
int gNowOpcode;

std::string gFault;  // why the command can't go on: its script stops

void Fault(const char *why)
{
    if (gFault.empty())
        gFault = why;
}

// ---- a script's bytes ----

unsigned Offset(const Script &s, const UInt8 *at) { return (unsigned)(at - &s.code[0]); }
bool Inside(const Script &s, const UInt8 *at) { return at >= &s.code[0] && at < &s.code[0] + s.size; }

UInt8 Next8(Script &s) { return *s.run.PCPointer++; }
unsigned Next16(Script &s)
{
    const unsigned low = Next8(s);
    return low | Next8(s) << 8;
}
Int32 Next32(Script &s)
{
    const unsigned low = Next16(s);
    return (Int32)(low | Next16(s) << 16);
}

Place GlobalAt(long long at, unsigned text)
{
    Place place = {NULL, 0, text};
    if (at < 0 || at + 4 > SIZE_SCRIPT_SPACE)
        Fault("a global variable outside the game's");
    else {
        place.at = &CTheScripts::ScriptSpace[at];
        place.room = (unsigned)(SIZE_SCRIPT_SPACE - at);
    }
    return place;
}

Place LocalAt(Script &s, long long index, unsigned text)
{
    Place place = {NULL, 0, text};
    if (index < 0 || index >= NUM_LOCAL_VARIABLES)
        Fault("a local variable past the last one (33@)");
    else {
        place.at = (UInt8 *)&s.run.Locals[index];
        place.room = (unsigned)(NUM_LOCAL_VARIABLES - index) * 4;
    }
    return place;
}

// the variable the next argument is; Fault if it isn't one
Place Variable(Script &s)
{
    const Place none = {NULL, 0, 0};
    const int type = Next8(s);
    switch (type) {
    case ARGLIST_GLOBAL: return GlobalAt(Next16(s), 0);
    case ARGLIST_LOCAL: return LocalAt(s, Next16(s), 0);
    case ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE: return GlobalAt(Next16(s), 8);
    case ARGLIST_LOCAL_TEXT_LABEL_VARIABLE: return LocalAt(s, Next16(s), 8);
    case ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE: return GlobalAt(Next16(s), 16);
    case ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE: return LocalAt(s, Next16(s), 16);
    }
    const bool global = type == ARGLIST_GLOBAL_ARRAY || type == ARGLIST_GLOBAL_TEXT_LABEL_ARRAY ||
                        type == ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY;
    const bool local = type == ARGLIST_LOCAL_ARRAY || type == ARGLIST_LOCAL_TEXT_LABEL_ARRAY ||
                       type == ARGLIST_LOCAL_TEXT_LABEL16_ARRAY;
    if (!global && !local) {
        Fault("something else where a variable belongs");
        return none;
    }
    const unsigned text = type == ARGLIST_GLOBAL_ARRAY || type == ARGLIST_LOCAL_ARRAY                       ? 0
                          : type == ARGLIST_GLOBAL_TEXT_LABEL_ARRAY || type == ARGLIST_LOCAL_TEXT_LABEL_ARRAY ? 8
                                                                                                             : 16;
    const unsigned start = Next16(s), index = Next16(s), info = Next16(s);
    const Place by = info & ARRAY_INDEX_IS_GLOBAL ? GlobalAt(index, 0) : LocalAt(s, index, 0);
    if (!by.at)
        return none;
    Int32 element;
    memcpy(&element, by.at, 4);
    const long long size = text ? text : 4;
    return global ? GlobalAt(start + size * element, text) : LocalAt(s, start + size / 4 * element, text);
}

bool IsNumber(int type) { return type >= ARGLIST_VALUE && type <= ARGLIST_LOCAL_ARRAY; }

Int32 Number(Script &s)
{
    const int type = *s.run.PCPointer;
    Int32 value = 0;
    switch (type) {
    case ARGLIST_VALUE:
    case ARGLIST_FLOAT: s.run.PCPointer++; return Next32(s);
    case ARGLIST_VALUE8: s.run.PCPointer++; return (signed char)Next8(s);
    case ARGLIST_VALUE16: s.run.PCPointer++; return (short)Next16(s);
    }
    if (!IsNumber(type)) {
        Fault(type == ARGLIST_END ? "too few arguments" : "text where a number belongs");
        return 0;
    }
    const Place place = Variable(s);
    if (place.at)
        memcpy(&value, place.at, 4);
    return value;
}

float Real(Script &s)
{
    const Int32 bits = Number(s);
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

void Give(Script &s, Int32 value)
{
    const Place place = Variable(s);
    if (place.at)
        memcpy(place.at, &value, 4);
}

void GiveReal(Script &s, float value)
{
    Int32 bits;
    memcpy(&bits, &value, 4);
    Give(s, bits);
}

// ---- 0AC8's memory ----

unsigned MakeBlock(unsigned size)
{
    if (size == 0 || size > BLOCK_SIZE || gBlocks.size() >= MOST_BLOCKS)
        return 0;
    while (gBlocks.count(BLOCKS_AT + gNextBlock * BLOCK_SIZE))
        gNextBlock = (gNextBlock + 1) % MOST_BLOCKS;
    const unsigned at = BLOCKS_AT + gNextBlock * BLOCK_SIZE;
    gBlocks[at].assign(size, 0);
    gNextBlock = (gNextBlock + 1) % MOST_BLOCKS;
    return at;
}

Place InBlock(Int32 pointer)
{
    Place place = {NULL, 0, 0};
    const unsigned at = (unsigned)pointer;
    const std::map<unsigned, std::vector<char> >::iterator block = gBlocks.find(at & ~(BLOCK_SIZE - 1));
    const unsigned inside = at & (BLOCK_SIZE - 1);
    if (block == gBlocks.end() || inside >= block->second.size())
        Fault("a pointer that isn't to memory of its own (0AC8)");
    else {
        place.at = (UInt8 *)&block->second[inside];
        place.room = (unsigned)block->second.size() - inside;
    }
    return place;
}

std::string TextIn(const Place &place, unsigned most)
{
    std::string text;
    if (place.at)
        for (unsigned i = 0; i < most && i < place.room && place.at[i]; i++)
            text += (char)place.at[i];
    return text;
}

std::string Text(Script &s)
{
    const int type = *s.run.PCPointer;
    if (type == ARGLIST_TEXT_LABEL || type == ARGLIST_TEXT_LABEL16 || type == ARGLIST_LONG_TEXT_LABEL) {
        s.run.PCPointer++;
        const unsigned size = type == ARGLIST_TEXT_LABEL ? 8 : type == ARGLIST_TEXT_LABEL16 ? 16 : Next8(s);
        const char *start = (const char *)s.run.PCPointer;
        s.run.PCPointer += size;
        return std::string(start, strnlen(start, size));
    }
    if (IsNumber(type)) {
        const Int32 pointer = Number(s);
        return gFault.empty() ? TextIn(InBlock(pointer), BLOCK_SIZE) : std::string();
    }
    if (type == ARGLIST_END) {
        Fault("too few arguments");
        return "";
    }
    const Place place = Variable(s);
    return TextIn(place, place.text);
}

// where text goes: a text variable, or memory for a number, which is a pointer
Place TextPlace(Script &s)
{
    if (IsNumber(*s.run.PCPointer)) {
        const Int32 pointer = Number(s);
        const Place none = {NULL, 0, 0};
        return gFault.empty() ? InBlock(pointer) : none;
    }
    Place place = Variable(s);
    if (place.text && place.room > place.text)
        place.room = place.text;
    return place;
}

// cut to its place, with the end that a full text variable goes without
void PutText(const Place &place, const std::string &text)
{
    if (!place.at)
        return;
    const unsigned size = text.size() < place.room ? (unsigned)text.size() : place.room;
    memcpy(place.at, text.data(), size);
    if (size < place.room)
        place.at[size] = 0;
    else if (!place.text)
        place.at[size - 1] = 0;
}

void SkipArgument(Script &s)
{
    const int type = *s.run.PCPointer;
    if (IsNumber(type))
        switch (type) {
        case ARGLIST_VALUE:
        case ARGLIST_FLOAT: s.run.PCPointer += 5; return;
        case ARGLIST_VALUE8: s.run.PCPointer += 2; return;
        case ARGLIST_VALUE16:
        case ARGLIST_GLOBAL:
        case ARGLIST_LOCAL: s.run.PCPointer += 3; return;
        default: s.run.PCPointer += 7; return;
        }
    if (type == ARGLIST_TEXT_LABEL)
        s.run.PCPointer += 9;
    else if (type == ARGLIST_TEXT_LABEL16)
        s.run.PCPointer += 17;
    else if (type == ARGLIST_LONG_TEXT_LABEL)
        s.run.PCPointer += 2 + s.run.PCPointer[1];
    else if (type >= ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE && type <= ARGLIST_LOCAL_TEXT_LABEL16_ARRAY)
        s.run.PCPointer += type == ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE || type == ARGLIST_LOCAL_TEXT_LABEL_VARIABLE ||
                                   type == ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE ||
                                   type == ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE
                               ? 3
                               : 7;
    else
        Fault("an argument of an unknown type");
}

// the end of a command that takes any number of them
void SkipRest(Script &s)
{
    while (gFault.empty() && Inside(s, s.run.PCPointer) && *s.run.PCPointer != ARGLIST_END)
        SkipArgument(s);
    s.run.PCPointer++;
}

// printf's, with each argument read as its letter asks
std::string Format(Script &s, const std::string &format)
{
    std::string text;
    for (size_t i = 0; i < format.size() && gFault.empty(); i++) {
        if (format[i] != '%') {
            text += format[i];
            continue;
        }
        if (i + 1 < format.size() && format[i + 1] == '%') {
            text += format[++i];
            continue;
        }
        std::string one = "%";
        unsigned digits = 0;
        while (++i < format.size() && strchr("-+ #0123456789.", format[i])) {
            one += format[i];
            digits += isdigit((unsigned char)format[i]) != 0;
        }
        while (i < format.size() && strchr("hlL", format[i]))
            i++;
        if (i >= format.size() || digits > 4) {
            Fault("a broken text format");
            break;
        }
        char part[1200];
        part[0] = 0;
        if (strchr("diuxXoc", format[i]))
            snprintf(part, sizeof(part), (one + format[i]).c_str(), Number(s));
        else if (strchr("fFeEgGaA", format[i]))
            snprintf(part, sizeof(part), (one + format[i]).c_str(), (double)Real(s));
        else if (format[i] == 's')
            snprintf(part, sizeof(part), (one + "s").c_str(), Text(s).c_str());
        else
            Fault("a letter in a text format that isn't known");
        text += part;
    }
    return text;
}

// a message's text where the game can keep it, with every ~token~ closed
char *Message(std::string text, unsigned size)
{
    static char texts[TEXTS][TEXT_SIZE];
    static unsigned next;
    unsigned marks = 0;
    if (text.size() >= size)
        text.resize(size - 1);
    for (size_t i = 0; i < text.size(); i++)
        marks += text[i] == '~';
    if (marks % 2)
        text.resize(text.rfind('~'));
    char *kept = texts[next++ % TEXTS];
    snprintf(kept, TEXT_SIZE, "%s", text.c_str());
    return kept;
}

// ---- files, in the cleo folder only ----

// "" for one outside it
std::string FileIn(std::string name)
{
    const std::string asked = name;
    for (size_t i = 0; i < name.size(); i++)
        if (name[i] == '\\')
            name[i] = '/';
    while (name.compare(0, 2, "./") == 0)
        name.erase(0, 2);
    const bool cleo = strncasecmp(name.c_str(), "cleo/", 5) == 0;
    if (cleo && name.find("..") == std::string::npos && name.find(':') == std::string::npos)
        return kFolder + name.substr(5);
    if (!gSaidOutside && gNow)
        PortSwitchLogWarn("[CLEO] %s: no access to %s: a script's files are the cleo folder's (CLEO\\...)",
                          gNow->file.c_str(), asked.c_str());
    gSaidOutside = true;
    return "";
}

FILE *OpenIn(const std::string &name, const char *mode)
{
    const std::string path = FileIn(name);
    return path.empty() ? NULL : fopen(path.c_str(), mode);
}

FILE *OpenFile(Int32 handle)
{
    const unsigned i = (unsigned)(handle - FILES_AT);
    return i < (unsigned)MOST_FILES ? gFiles[i] : NULL;
}

Int32 Open(const std::string &name, const std::string &mode)
{
    if (mode.empty() || mode.size() > 3 || !strchr("rwa", mode[0]) ||
        mode.find_first_not_of("bt+", 1) != std::string::npos) {
        Fault("a file mode that isn't known");
        return 0;
    }
    for (int i = 0; i < MOST_FILES; i++)
        if (!gFiles[i]) {
            gFiles[i] = OpenIn(name, mode.c_str());
            return gFiles[i] ? FILES_AT + i : 0;
        }
    Fault("more than 32 files open");
    return 0;
}

// a folder (or, if not asked for one, a file) that is there
bool IsThere(const std::string &name, bool folder)
{
    struct stat found;
    const std::string path = FileIn(name);
    const std::string real = path.empty() ? path : ResolvePath(path.c_str());
    return !real.empty() && stat(real.c_str(), &found) == 0 && (S_ISDIR(found.st_mode) != 0) == folder;
}

// ---- .ini files ----

std::string Trim(const std::string &text)
{
    const size_t start = text.find_first_not_of(" \t\r\n"), end = text.find_last_not_of(" \t\r\n");
    return start == std::string::npos ? "" : text.substr(start, end - start + 1);
}

std::string ReadAll(FILE *file)
{
    std::string text;
    char part[1024];
    size_t got;
    while ((got = fread(part, 1, sizeof(part), file)) > 0)
        text.append(part, got);
    return text;
}

// a key's line [*start, *end) and its value; without the key, false and where its line would go (npos: no section)
bool FindKey(const std::string &ini, const std::string &section, const std::string &key, size_t *start, size_t *end,
             std::string *value)
{
    bool in = false;
    *start = std::string::npos;
    for (size_t at = 0; at < ini.size();) {
        size_t next = ini.find('\n', at);
        next = next == std::string::npos ? ini.size() : next + 1;
        const std::string line = Trim(ini.substr(at, next - at));
        if (line.size() > 1 && line[0] == '[') {
            in = !strcasecmp(Trim(line.substr(1, line.find(']') - 1)).c_str(), section.c_str());
        } else if (in && !line.empty() && line[0] != ';') {
            const size_t equals = line.find('=');
            if (equals != std::string::npos && !strcasecmp(Trim(line.substr(0, equals)).c_str(), key.c_str())) {
                *start = at;
                *end = next;
                *value = Trim(line.substr(equals + 1));
                if (value->size() > 1 && ((*value)[0] == '"' || (*value)[0] == '\'') &&
                    (*value)[value->size() - 1] == (*value)[0])
                    *value = value->substr(1, value->size() - 2);
                return true;
            }
        }
        if (in && !line.empty())
            *start = next;
        at = next;
    }
    return false;
}

bool ReadIni(const std::string &name, const std::string &section, const std::string &key, std::string *value)
{
    size_t start, end;
    FILE *file = OpenIn(name, "rb");
    if (!file)
        return false;
    const std::string ini = ReadAll(file);
    fclose(file);
    return FindKey(ini, section, key, &start, &end, value) && !value->empty();
}

bool WriteIni(const std::string &name, const std::string &section, const std::string &key, const std::string &value)
{
    size_t start, end;
    std::string ini, old;
    if (FILE *file = OpenIn(name, "rb")) {
        ini = ReadAll(file);
        fclose(file);
    }
    std::string line = key + "=" + value + "\r\n";
    if (FindKey(ini, section, key, &start, &end, &old)) {
        ini.replace(start, end - start, line);
    } else {
        if (start == std::string::npos) {
            line = "[" + section + "]\r\n" + line;
            start = ini.size();
        }
        if (start == ini.size() && start && ini[start - 1] != '\n')
            line = "\r\n" + line;
        ini.insert(start, line);
    }
    FILE *file = OpenIn(name, "wb");
    if (!file)
        return false;
    const bool written = fwrite(ini.data(), 1, ini.size(), file) == ini.size();
    return fclose(file) == 0 && written;
}

// ---- the commands ----

const char *WhyNot(int opcode)
{
    switch (opcode) {
    case 0x0a8c: return "write_memory: the 32-bit PC game's memory, which no other build has";
    case 0x0a8d: return "read_memory: the 32-bit PC game's memory, which no other build has";
    case 0x0a96:
    case 0x0a97:
    case 0x0a98:
    case 0x0a9f:
    case 0x0aaa:
    case 0x0ac6:
    case 0x0ac7:
    case 0x0aea:
    case 0x0aeb:
    case 0x0aec: return "a pointer into the 32-bit PC game's memory";
    case 0x0aa2:
    case 0x0aa3:
    case 0x0aa4: return "a Windows DLL";
    case 0x0aa5: return "call_function: x86 code of the 32-bit PC game";
    case 0x0aa6: return "call_method: x86 code of the 32-bit PC game";
    case 0x0aa7: return "call_function_return: x86 code of the 32-bit PC game";
    case 0x0aa8: return "call_method_return: x86 code of the 32-bit PC game";
    case 0x0ae9: return "the x87 stack of an x86 call";
    }
    if ((opcode >= 0x0aac && opcode <= 0x0aaf) || opcode == 0x0ab9 || (opcode >= 0x0abb && opcode <= 0x0abc) ||
        (opcode >= 0x0ac0 && opcode <= 0x0ac5))
        return "CLEO's audio streams, which this build doesn't have";
    if (opcode <= 0x0aef)
        return "a CLEO command this build doesn't have";
    return "no command of the game's or of CLEO's that is known here";
}

Script *Load(const std::string &name)
{
    if (gScripts.size() >= MOST_SCRIPTS)
        return NULL;
    FILE *file = fopen((kFolder + name).c_str(), "rb");
    if (!file)
        return NULL;
    Script *s = new Script;
    s->code.resize(MOST_BYTES + 1);
    s->size = (unsigned)fread(&s->code[0], 1, MOST_BYTES + 1, file);
    fclose(file);
    if (s->size < 2 || s->size > MOST_BYTES) {
        PortSwitchLogWarn("[CLEO] %s isn't run: it's %s", name.c_str(), s->size < 2 ? "empty" : "over 4 MB");
        delete s;
        return NULL;
    }
    std::vector<UInt8>(s->code.begin(), s->code.begin() + s->size).swap(s->code);
    s->code.resize(s->size + SPARE_BYTES);
    s->file = name;
    s->ended = false;
    s->run.Init();
    s->run.BaseAddressOfThisScript = s->run.PCPointer = &s->code[0];
    s->run.bActive = TRUE;
    snprintf(s->run.ScriptName, sizeof(s->run.ScriptName), "%.7s", name.c_str());
    PortSwitchLogInfo("[CLEO] %s started (%u bytes)", name.c_str(), s->size);
    return s;
}

void Jump(Script &s, Int32 label) { s.run.UpdatePC(label); }

void Gosub(Script &s, Int32 label)
{
    if (s.run.StackDepth >= MAX_STACK_DEPTH) {
        Fault("a gosub inside eight others");
        return;
    }
    s.run.PCStack[s.run.StackDepth++] = s.run.PCPointer;
    Jump(s, label);
}

void Return(Script &s)
{
    if (s.run.StackDepth == 0)
        Fault("a return with no gosub");
    else
        s.run.PCPointer = s.run.PCStack[--s.run.StackDepth];
}

// 0AB1: a function of the script's own, with the locals to itself
void CallFunction(Script &s)
{
    Int32 given[KEPT_LOCALS] = {0};
    const Int32 label = Number(s), count = Number(s);
    Call call;
    if (count < 0 || count > KEPT_LOCALS || s.calls.size() >= MOST_CALLS) {
        Fault(count < 0 || count > KEPT_LOCALS ? "more than 32 arguments to a function" : "64 functions deep");
        return;
    }
    for (int i = 0; i < count && gFault.empty(); i++) {
        if (IsNumber(*s.run.PCPointer)) {
            given[i] = Number(s);
            continue;
        }
        const std::string text = Text(s);
        const unsigned block = MakeBlock((unsigned)text.size() + 1);
        if (!block) {
            Fault("no memory left for a text argument");
            break;
        }
        memcpy(&gBlocks[block][0], text.c_str(), text.size() + 1);
        call.texts.push_back(block);
        given[i] = (Int32)block;
    }
    call.back = s.run.PCPointer;
    memcpy(call.locals, s.run.Locals, sizeof(call.locals));
    memcpy(call.stack, s.run.PCStack, sizeof(call.stack));
    call.depth = s.run.StackDepth;
    call.andOr = s.run.AndOrState;
    call.flag = s.run.CmpFlag;
    call.negated = s.run.NotForLatestExpression;
    s.calls.push_back(call);
    memcpy(s.run.Locals, given, sizeof(given));
    s.run.StackDepth = 0;
    s.run.AndOrState = 0;
    s.run.CmpFlag = FALSE;
    Jump(s, label);
}

// 0AB2: back from it, with what it gives and its last condition
void ReturnValues(Script &s)
{
    Int32 given[KEPT_LOCALS];
    const Int32 count = Number(s);
    if (s.calls.empty() || count < 0 || count > KEPT_LOCALS) {
        Fault(s.calls.empty() ? "a function's return outside one" : "more than 32 values from a function");
        return;
    }
    for (int i = 0; i < count; i++)
        given[i] = Number(s);
    const Bool8 flag = s.run.CmpFlag;
    const Call call = s.calls.back();
    s.calls.pop_back();
    for (size_t i = 0; i < call.texts.size(); i++)
        gBlocks.erase(call.texts[i]);
    memcpy(s.run.Locals, call.locals, sizeof(call.locals));
    memcpy(s.run.PCStack, call.stack, sizeof(call.stack));
    s.run.StackDepth = call.depth;
    s.run.AndOrState = call.andOr;
    s.run.CmpFlag = call.flag;
    s.run.NotForLatestExpression = call.negated;
    s.run.UpdateCompareFlag(flag);
    s.run.PCPointer = call.back;
    for (int i = 0; i < count && gFault.empty() && *s.run.PCPointer != ARGLIST_END; i++)
        Give(s, given[i]);
    SkipRest(s);
}

void StartAnother(Script &s)
{
    const std::string name = Text(s);
    Script *other = name.find_first_of("/\\:") == std::string::npos ? Load(name) : NULL;
    if (!other)
        PortSwitchLogWarn("[CLEO] %s couldn't start %s", s.file.c_str(), name.c_str());
    for (int i = 0; other && i < KEPT_LOCALS && gFault.empty() && *s.run.PCPointer != ARGLIST_END; i++)
        other->run.Locals[i] = Number(s);
    SkipRest(s);
    if (other)
        gScripts.push_back(other);
    s.run.UpdateCompareFlag(other != NULL);
}

// 0B10 to 0B16, and the same on a variable from 0B17
Int32 Bits(int which, Int32 a, Int32 b)
{
    switch (which) {
    case 0: return a & b;
    case 1: return a | b;
    case 2: return a ^ b;
    case 3: return ~a;
    case 4:
        if (b == 0)
            Fault("a division by zero");
        return b == 0 || b == -1 ? 0 : a % b;
    case 5: return a >> (b & 31);
    default: return (Int32)((unsigned)a << (b & 31));
    }
}

// CLEO's own. False if it isn't one that is here
bool RunCleo(Script &s, int opcode)
{
    CRunningScript &run = s.run;
    if (opcode >= 0x0a8e && opcode <= 0x0a91) {
        const Int32 a = Number(s), b = Number(s);
        Int32 result = 0;
        if (opcode == 0x0a8e)
            result = (Int32)((unsigned)a + (unsigned)b);
        else if (opcode == 0x0a8f)
            result = (Int32)((unsigned)a - (unsigned)b);
        else if (opcode == 0x0a90)
            result = (Int32)((unsigned)a * (unsigned)b);
        else if (b == 0)
            Fault("a division by zero");
        else
            result = b == -1 ? (Int32)(0u - (unsigned)a) : a / b;
        if (gFault.empty())
            Give(s, result);
        return true;
    }
    if (opcode >= 0x0b10 && opcode <= 0x0b16) {
        const Int32 a = Number(s), b = opcode == 0x0b13 ? 0 : Number(s);
        const Int32 result = Bits(opcode - 0x0b10, a, b);
        if (gFault.empty())
            Give(s, result);
        return true;
    }
    if (opcode >= 0x0b17 && opcode <= 0x0b1d) {
        const Place place = Variable(s);
        const Int32 b = opcode == 0x0b1a ? 0 : Number(s);
        Int32 a = 0;
        if (place.at)
            memcpy(&a, place.at, 4);
        a = Bits(opcode - 0x0b17, a, b);
        if (gFault.empty())
            memcpy(place.at, &a, 4);
        return true;
    }

    switch (opcode) {
    case 0x0a92: StartAnother(s); return true;
    case 0x0a93: s.ended = true; return true;
    case 0x0a95:
        if (!gSaidSaving)
            PortSwitchLogWarn("[CLEO] %s asks to be in the saves (0A95): here it starts again after a load",
                              s.file.c_str());
        gSaidSaving = true;
        return true;
    case 0x0aa0: {
        const Int32 label = Number(s);
        if (!run.CmpFlag && gFault.empty())
            Gosub(s, label);
        return true;
    }
    case 0x0aa1:
        if (!run.CmpFlag)
            Return(s);
        return true;
    case 0x0aa9: run.UpdateCompareFlag(FALSE); return true;  // no address of that game's is good here
    case 0x0ab0: run.UpdateCompareFlag(PortPcCleoKey(Number(s)) != 0); return true;
    case 0x0ab1: CallFunction(s); return true;
    case 0x0ab2: ReturnValues(s); return true;
    case 0x0ab3:
    case 0x0ab4: {
        const Int32 i = Number(s);
        if (i < 0 || i >= MOST_SHARED)
            Fault("a shared variable past the last one (1023)");
        else if (opcode == 0x0ab3)
            gShared[i] = Number(s);
        else
            Give(s, gShared[i]);
        return true;
    }
    case 0x0aba: {
        const std::string name = Text(s);
        for (size_t i = 0; i < gScripts.size(); i++)
            if (!strncasecmp(gScripts[i]->run.ScriptName, name.c_str(), SCRIPT_TEXT_LABEL_LENGTH))
                gScripts[i]->ended = true;
        return true;
    }

    // vehicles
    case 0x0ab7:
    case 0x0ab8:
    case 0x0abd:
    case 0x0abe:
    case 0x0abf: {
        const Int32 handle = Number(s), value = opcode == 0x0abf ? Number(s) : 0;
        const int what = opcode == 0x0ab7   ? PC_CLEO_GEARS
                         : opcode == 0x0ab8 ? PC_CLEO_GEAR
                         : opcode == 0x0abd ? PC_CLEO_SIREN
                         : opcode == 0x0abe ? PC_CLEO_ENGINE
                                            : PC_CLEO_SET_ENGINE;
        int result = 0;
        if (!gFault.empty())
            return true;
        if (!PortPcCleoVehicle(what, handle, value, &result))
            Fault("a vehicle that doesn't exist");
        else if (opcode <= 0x0ab8)
            Give(s, result);
        else if (opcode != 0x0abf)
            run.UpdateCompareFlag(result != 0);
        return true;
    }
    case 0x0adb: {
        char name[9] = "";
        const Int32 model = Number(s);
        const Place place = TextPlace(s);
        if (gFault.empty() && !PortPcCleoVehicleName(model, name))
            Fault("a model that isn't a vehicle's");
        else
            PutText(place, name);
        return true;
    }

    // memory
    case 0x0ac8: {
        const Int32 size = Number(s);
        const unsigned block = size > 0 ? MakeBlock((unsigned)size) : 0;
        Give(s, (Int32)block);
        run.UpdateCompareFlag(block != 0);
        return true;
    }
    case 0x0ac9: gBlocks.erase((unsigned)Number(s)); return true;

    // text on the screen
    case 0x0aca:
    case 0x0ace: {
        std::string text = Text(s);
        if (opcode == 0x0ace) {
            text = Format(s, text);
            SkipRest(s);
        }
        if (gFault.empty())
            PortPcCleoTextBox(Message(text, TEXT_SIZE));
        return true;
    }
    case 0x0acb:
    case 0x0acf: {
        std::string text = Text(s);
        const Int32 time = Number(s), style = Number(s);
        if (opcode == 0x0acf) {
            text = Format(s, text);
            SkipRest(s);
        }
        if (style < 1 || style > 7)
            Fault("a text style that isn't 1 to 7");
        if (gFault.empty())
            PortPcCleoBigText(Message(text, BIG_TEXT_SIZE), (unsigned)time, style);
        return true;
    }
    case 0x0acc:
    case 0x0acd:
    case 0x0ad0:
    case 0x0ad1: {
        std::string text = Text(s);
        const Int32 time = Number(s);
        if (opcode >= 0x0ad0) {
            text = Format(s, text);
            SkipRest(s);
        }
        if (gFault.empty())
            PortPcCleoText(Message(text, TEXT_SIZE), (unsigned)time, opcode == 0x0acd || opcode == 0x0ad1);
        return true;
    }
    case 0x0ad3: {
        const Place place = TextPlace(s);
        const std::string text = Format(s, Text(s));
        SkipRest(s);
        if (gFault.empty())
            PutText(place, text);
        return true;
    }

    // numbers
    case 0x0aee: {
        const float a = Real(s), b = Real(s);
        GiveReal(s, powf(a, b));
        return true;
    }
    case 0x0aef: {
        const float a = Real(s), b = Real(s);
        GiveReal(s, logf(a) / logf(b));
        return true;
    }

    // files
    case 0x0a9a: {
        const std::string name = Text(s);
        std::string mode;
        if (IsNumber(*run.PCPointer)) {  // four letters in a number, in old scripts
            const Int32 letters = Number(s);
            char four[5] = "";
            memcpy(four, &letters, 4);
            mode = four;
        } else
            mode = Text(s);
        const Int32 handle = gFault.empty() ? Open(name, mode) : 0;
        if (gFault.empty())
            Give(s, handle);
        run.UpdateCompareFlag(handle != 0);
        return true;
    }
    case 0x0a9b: {
        const Int32 handle = Number(s);
        if (FILE *file = OpenFile(handle)) {
            fclose(file);
            gFiles[handle - FILES_AT] = NULL;
        }
        return true;
    }
    case 0x0a9c: {
        FILE *file = OpenFile(Number(s));
        long size = 0;
        if (file) {
            const long at = ftell(file);
            fseek(file, 0, SEEK_END);
            size = ftell(file);
            fseek(file, at, SEEK_SET);
        }
        Give(s, (Int32)size);
        return true;
    }
    case 0x0a9d:
    case 0x0a9e: {
        FILE *file = OpenFile(Number(s));
        const Int32 size = Number(s);
        const Place place = Variable(s);
        if (size < 0 || (place.at && (unsigned)size > place.room))
            Fault("more bytes than the variables hold");
        if (!gFault.empty() || !file)
            return true;
        if (opcode == 0x0a9d) {
            if (fread(place.at, 1, (size_t)size, file) != (size_t)size) {
                // the end of the file: 0AD6 says so
            }
        } else if (fwrite(place.at, 1, (size_t)size, file) != (size_t)size || fflush(file) != 0)
            PortSwitchLogWarn("[CLEO] %s: a file couldn't be written", s.file.c_str());
        return true;
    }
    case 0x0aab: run.UpdateCompareFlag(IsThere(Text(s), false)); return true;
    case 0x0ae4: run.UpdateCompareFlag(IsThere(Text(s), true)); return true;
    case 0x0ae5: {
        const std::string path = FileIn(Text(s));
        run.UpdateCompareFlag(!path.empty() && mkdir(path.c_str(), 0777) == 0);
        return true;
    }
    case 0x0ad5: {
        FILE *file = OpenFile(Number(s));
        const Int32 to = Number(s), from = Number(s);
        run.UpdateCompareFlag(file && from >= 0 && from <= 2 && fseek(file, to, from) == 0);
        return true;
    }
    case 0x0ad6: {
        FILE *file = OpenFile(Number(s));
        run.UpdateCompareFlag(!file || ferror(file) || feof(file));
        return true;
    }
    case 0x0ad7: {
        FILE *file = OpenFile(Number(s));
        const Place place = TextPlace(s);
        const Int32 size = Number(s);
        if (size < 1 || (place.at && (unsigned)size > place.room))
            Fault("more letters than the text holds");
        run.UpdateCompareFlag(gFault.empty() && file && fgets((char *)place.at, size, file) != NULL);
        return true;
    }
    case 0x0ad8:
    case 0x0ad9: {
        FILE *file = OpenFile(Number(s));
        std::string text = Text(s);
        if (opcode == 0x0ad9) {
            text = Format(s, text);
            SkipRest(s);
        }
        const bool written = gFault.empty() && file && fputs(text.c_str(), file) >= 0 && fflush(file) == 0;
        if (opcode == 0x0ad8)
            run.UpdateCompareFlag(written);
        return true;
    }

    // .ini files
    case 0x0af0:
    case 0x0af2:
    case 0x0af4: {
        const std::string file = Text(s), section = Text(s), key = Text(s);
        std::string value;
        const bool found = gFault.empty() && ReadIni(file, section, key, &value);
        if (opcode == 0x0af0)
            Give(s, found ? (Int32)strtol(value.c_str(), NULL, 10) : (Int32)0x80000000);
        else if (!found)
            SkipArgument(s);
        else if (opcode == 0x0af2)
            GiveReal(s, (float)atof(value.c_str()));
        else
            PutText(TextPlace(s), value);
        run.UpdateCompareFlag(found);
        return true;
    }
    case 0x0af1:
    case 0x0af3:
    case 0x0af5: {
        char number[40];
        std::string value;
        if (opcode == 0x0af5)
            value = Text(s);
        else {
            if (opcode == 0x0af1)
                snprintf(number, sizeof(number), "%d", Number(s));
            else
                snprintf(number, sizeof(number), "%g", Real(s));
            value = number;
        }
        const std::string file = Text(s), section = Text(s), key = Text(s);
        run.UpdateCompareFlag(gFault.empty() && WriteIni(file, section, key, value));
        return true;
    }
    }
    return false;
}

// one command: true to go on with the next
bool RunOne(Script &s)
{
    CRunningScript &run = s.run;
    UInt8 *const start = run.PCPointer;
    const int word = start[0] | start[1] << 8, opcode = word & COMMAND_ID_MASK;
    bool goOn = true;
    gNowAt = Offset(s, start);
    gNowOpcode = opcode;

    if (opcode >= FIRST_CLEO) {
        run.PCPointer += 2;
        run.NotForLatestExpression = (word & COMMAND_NOT_FLAG) ? TRUE : FALSE;
        if (!RunCleo(s, opcode))
            Fault(WhyNot(opcode));
    } else if (opcode == COMMAND_TERMINATE_THIS_SCRIPT) {
        s.ended = true;
    } else if (opcode == COMMAND_GOSUB || opcode == COMMAND_RETURN) {
        run.PCPointer += 2;
        if (opcode == COMMAND_GOSUB)
            Gosub(s, Number(s));
        else
            Return(s);
    } else {
        if (opcode == COMMAND_START_NEW_SCRIPT || opcode == COMMAND_LAUNCH_MISSION) {
            // the game starts them in main.scm only
            run.PCPointer += 2;
            const Int32 label = Number(s);
            run.PCPointer = start;
            if (label < 0 || label >= SIZE_SCRIPT_SPACE)
                Fault("a thread of this script's own: only another .cs can be started (0A92)");
        }
        if (gFault.empty()) {
            const Int8 result = run.ProcessOneCommand();
            if (result < 0)
                Fault("no command that this game has");
            goOn = result == 0;
        }
    }
    if (gFault.empty() && !s.ended && !Inside(s, run.PCPointer))
        Fault("a jump out of the script, or no end to it");
    if (!gFault.empty()) {
        PortSwitchLogError("[CLEO] %s stopped at 0x%04X, opcode %04X: %s", s.file.c_str(), gNowAt, opcode,
                           gFault.c_str());
        gFault.clear();
        s.ended = true;
    } else if (s.ended)
        PortSwitchLogInfo("[CLEO] %s ended at 0x%04X", s.file.c_str(), gNowAt);
    return goOn && !s.ended;
}

void Run(Script &s, unsigned milliseconds)
{
    CRunningScript &run = s.run;
    run.Locals[SCRIPT_TIMERA] += milliseconds;
    run.Locals[SCRIPT_TIMERB] += milliseconds;
    // CRunningScript::Process' own test
    if (run.ActivateTime != 0 && (Int32)(CTimer::GetTimeInMilliseconds() - run.ActivateTime) < 0)
        return;
    CTheScripts::ReinitialiseSwitchStatementData();
    gNow = &s;
    unsigned count = 0;
    while (RunOne(s))
        if (++count == MOST_COMMANDS) {
            PortSwitchLogError("[CLEO] %s stopped at 0x%04X, opcode %04X: a loop without a wait", s.file.c_str(),
                               gNowAt, gNowOpcode);
            s.ended = true;
            break;
        }
    gNow = NULL;
}

void Clear()
{
    for (size_t i = 0; i < gScripts.size(); i++)
        delete gScripts[i];
    gScripts.clear();
    gBlocks.clear();
    for (int i = 0; i < MOST_FILES; i++)
        if (gFiles[i]) {
            fclose(gFiles[i]);
            gFiles[i] = NULL;
        }
    memset(gShared, 0, sizeof(gShared));
}

void StartAll()
{
    static bool saidSkipped;
    unsigned found = 0;
    const std::vector<std::string> files =
        PortPcFilesIn(std::string(PortPcVirtualSd()) + "/switch/CarlNX/cleo");
    for (size_t i = 0; i < files.size(); i++) {
        const size_t dot = files[i].find_last_of('.');
        const char *type = dot == std::string::npos ? "" : files[i].c_str() + dot + 1;
        if (files[i][0] == '.')
            continue;
        if (!strcasecmp(type, "asi") || !strcasecmp(type, "cleo")) {
            if (!saidSkipped)
                PortSwitchLogWarn("[CLEO] %s is skipped: x86 code for the 32-bit PC game", files[i].c_str());
        } else if (!strcasecmp(type, "cs")) {
            found++;
            if (Script *s = Load(files[i]))
                gScripts.push_back(s);
        }
    }
    saidSkipped = true;
    if (!found)
        PortSwitchLogInfo("[CLEO] No scripts in cleo");
}

}  // namespace

extern "C" void PortPcCleoInit(void) { gRestart = true; }

extern "C" void PortPcCleoProcess(unsigned milliseconds)
{
    if (gPcOptions.noMods)
        return;
    if (gRestart) {
        gRestart = false;
        Clear();
        StartAll();
    }
    // the ones that these start run too
    for (size_t i = 0; i < gScripts.size(); i++)
        if (!gScripts[i]->ended)
            Run(*gScripts[i], milliseconds);
    for (size_t i = gScripts.size(); i-- > 0;)
        if (gScripts[i]->ended) {
            delete gScripts[i];
            gScripts.erase(gScripts.begin() + i);
        }
}

extern "C" void PortPcCleoState(char *text, unsigned size)
{
    text[0] = 0;
    if (gNow)
        snprintf(text, size, ", in cleo/%s at 0x%04X, opcode %04X", gNow->file.c_str(), gNowAt, gNowOpcode);
}
