#include "studio_scan.h"
#include "studio_files.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace fs = std::filesystem;

namespace studio {
namespace {

// pc_mods.cpp's
const char *const kTypes[] = {"txd", "dff", "dat", "gxt", "ifp", "cfg", "ide", "ipl"};
const unsigned long long kHeavy = 8ull << 20;

// the game stops or crashes without these; the clean PC v1.0 has them all
const char *const kNeeded[] = {
    "anim/anim.img", "anim/cuts.img", "anim/ped.ifp", "audio/CONFIG/BankLkup.dat", "audio/CONFIG/TrakLkup.dat",
    "audio/SFX", "audio/streams", "data/default.dat", "data/gta.dat", "data/handling.cfg", "data/script/main.scm",
    "data/script/script.img", "models/gta3.img", "models/gta_int.img", "models/player.img", "text/american.gxt",
};
const unsigned long long kExeSizes[] = {14383616, 14386176};  // v1.0's, as tools/installer has them

struct Entry
{
    fs::path path;
    std::string name;
    bool folder;
};

std::vector<Entry> List(const std::string &folder)
{
    std::vector<Entry> entries;
    std::error_code error;
    for (fs::directory_iterator at(ToPath(folder), error), end; !error && at != end; at.increment(error)) {
        std::error_code kind;
        entries.push_back({at->path(), FromPath(at->path().filename()), at->is_directory(kind)});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        const std::string x = LowerAscii(a.name), y = LowerAscii(b.name);
        return x != y ? x < y : a.name < b.name;
    });
    return entries;
}

bool IsModType(const std::string &type)
{
    return std::find(std::begin(kTypes), std::end(kTypes), type) != std::end(kTypes);
}

void AddFiles(const std::string &folder, const std::string &shown, int depth, Mod *mod)
{
    if (depth > 32)
        return;
    for (const Entry &entry : List(folder)) {
        if (entry.name[0] == '.')
            continue;
        const std::string path = FromPath(entry.path);
        if (entry.folder) {
            AddFiles(path, shown + entry.name + "/", depth + 1, mod);
            continue;
        }
        const std::string type = FileType(entry.name);
        if (!IsModType(type)) {
            (type == "asi" ? mod->asi : type == "cs" ? mod->scripts : mod->others)++;
            continue;
        }
        const unsigned long long size = FileSize(path);
        mod->types[type]++;
        mod->files++;
        mod->bytes += size;
        if (size > kHeavy)
            mod->heavy.push_back(shown + entry.name + " (" + DescribeBytes(size) + ")");
    }
}

}  // namespace

std::string CarlNXFolder(const std::string &virtualSd) { return Join(Join(virtualSd, "switch"), "CarlNX"); }

GameCheck CheckGame(const std::string &gameDir)
{
    GameCheck check;
    check.chosen = !gameDir.empty();
    check.folder = IsFolder(gameDir);
    if (!check.folder)
        return check;
    for (const char *const name : kNeeded) {
        const std::string path = Join(gameDir, name);
        if (!IsFolder(path) && FileSize(path) == 0)
            check.missing.push_back(name);
    }
    check.exeSize = FileSize(Join(gameDir, "gta_sa.exe"));
    if (check.exeSize == 0)
        check.warnings.push_back("There is no gta_sa.exe, so the version can't be told");
    else if (std::find(std::begin(kExeSizes), std::end(kExeSizes), check.exeSize) == std::end(kExeSizes))
        check.warnings.push_back("gta_sa.exe isn't v1.0's (" + std::to_string(check.exeSize) + " bytes)");
    std::string mods;
    for (const Entry &entry : List(gameDir)) {
        const std::string name = LowerAscii(entry.name), type = FileType(name);
        const bool mod = entry.folder ? name == "modloader" || name == "cleo" || name == "scripts" || name == "moonloader" :
                                        type == "asi" || name == "vorbishooked.dll" || name == "cleo.log";
        if (mod)
            mods += (mods.empty() ? "" : ", ") + entry.name;
    }
    if (!mods.empty())
        check.warnings.push_back("Leftovers of PC mods, so it may not be the clean game: " + mods);
    return check;
}

unsigned SdScan::CountOn() const
{
    return (unsigned)std::count_if(mods.begin(), mods.end(), [](const Mod &mod) { return mod.on; });
}

unsigned SdScan::CountScripts() const
{
    return (unsigned)std::count_if(scripts.begin(), scripts.end(), [](const Script &script) { return script.runs; });
}

SdScan ScanSd(const std::string &virtualSd)
{
    SdScan scan;
    if (virtualSd.empty())
        return scan;
    const std::string carlnx = CarlNXFolder(virtualSd);
    for (const Entry &entry : List(Join(carlnx, "modloader"))) {
        if (!entry.folder) {
            if (entry.name[0] != '.' && IsModType(FileType(entry.name)))
                scan.looseFiles++;
            continue;
        }
        Mod mod;
        mod.folder = entry.name;
        mod.on = entry.name[0] != '.';
        mod.name = entry.name.substr(std::min(entry.name.find_first_not_of('.'), entry.name.size()));
        if (mod.name.empty())
            continue;
        AddFiles(FromPath(entry.path), "", 0, &mod);
        scan.mods.push_back(mod);
    }
    for (const Entry &entry : List(Join(carlnx, "cleo"))) {
        const std::string type = FileType(entry.name);
        if (entry.folder || (type != "cs" && type != "asi" && type != "cleo"))
            continue;
        scan.scripts.push_back({entry.name, FileSize(FromPath(entry.path)), type == "cs"});
    }
    for (const Entry &entry : List(Join(carlnx, "user"))) {
        const std::string name = LowerAscii(entry.name);
        if (!entry.folder && name.compare(0, 7, "gtasasf") == 0 && FileType(name) == "b")
            scan.saves.push_back(entry.name);
    }
    return scan;
}

std::string DescribeTypes(const Mod &mod)
{
    std::string text;
    for (const char *const type : kTypes) {
        const auto found = mod.types.find(type);
        if (found != mod.types.end())
            text += (text.empty() ? "" : ", ") + std::to_string(found->second) + " ." + type;
    }
    return text.empty() ? "no files the game reads" : text;
}

std::string DescribeBytes(unsigned long long bytes)
{
    char text[32];
    if (bytes < 1024)
        snprintf(text, sizeof(text), bytes == 1 ? "%u byte" : "%u bytes", (unsigned)bytes);
    else if (bytes < 1024 * 1024)
        snprintf(text, sizeof(text), "%u KB", (unsigned)((bytes + 512) / 1024));
    else if (bytes < 1024ull * 1024 * 1024)
        snprintf(text, sizeof(text), "%.1f MB", bytes / (1024.0 * 1024));
    else
        snprintf(text, sizeof(text), "%.2f GB", bytes / (1024.0 * 1024 * 1024));
    return text;
}

bool SetModOn(const std::string &virtualSd, const Mod &mod, bool on, std::string *folder, std::string *error)
{
    const std::string modloader = Join(CarlNXFolder(virtualSd), "modloader");
    const std::string name = on ? mod.name : "." + mod.name;
    *folder = mod.folder;
    if (name == mod.folder)
        return true;
    std::error_code code;
    if (fs::exists(ToPath(Join(modloader, name)), code)) {
        *error = "There is already a folder called " + name + " in modloader";
        return false;
    }
    fs::rename(ToPath(Join(modloader, mod.folder)), ToPath(Join(modloader, name)), code);
    if (code) {
        *error = "Can't rename " + mod.folder + " to " + name + ": " + code.message();
        return false;
    }
    *folder = name;
    return true;
}

}  // namespace studio
