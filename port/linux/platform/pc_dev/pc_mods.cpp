// CarlNX PC Developer: the modloader folder (pc_mods.h). Everything is found once, before the game opens a file, so the
// lookups need no lock: the CD stream's thread only reads.
#include "../platform.h"

#include "pc_mods.h"
#include "pc_vfs.h"

#include <errno.h>
#include <io.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#undef fopen  // this file works on real paths

namespace {

const unsigned SECTOR = 2048;
const unsigned MOST_SECTORS = 0xffff;  // an archive's directory has 16 bits for it
const unsigned IMAGE_SHIFT = 24;
const unsigned HEAVY = 8 << 20;  // the clean game's largest is 2.5 MB
const unsigned MOST_NAMED = 5;
const double MB = 1024.0 * 1024.0;

const char *const kTypes[] = {"txd", "dff", "dat", "gxt", "ifp", "cfg", "ide", "ipl"};
// the archives the streaming list is made from, then the clothes'
const char *const kStreamed[] = {"models/gta3.img", "models/gta_int.img", "models/cutscene.img"};
const char kClothes[] = "models/player.img";
// not the game's, if the game's folder is the card's own
const char *const kNotGame[] = {"modloader", "cleo", "user"};

struct File
{
    std::string path;   // to open it
    std::string shown;  // below modloader/, as the disk has it
    std::string name;   // in small letters
    std::string image;  // the archive's name if it's in a folder called that, in small letters
    unsigned size;
    unsigned sector, sectors;
};

struct Archived
{
    std::string name;
    int kind;
    int file;
};

typedef std::map<std::string, int> Targets;

std::vector<File> gFiles;
std::vector<Archived> gArchived;
Targets gLoose;  // the path below the game's folder, in small letters
unsigned gModFolders, gOtherFiles;
int gImage = -1;
std::vector<std::pair<unsigned, const File *> > gInPool;  // by size, while PortPcModsInPool collects them

std::string Lower(std::string text)
{
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] += 'a' - 'A';
    return text;
}

std::string LastPart(const std::string &path)
{
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string Type(const std::string &name)
{
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? "" : Lower(name.substr(dot + 1));
}

bool Among(const std::string &text, const char *const *list, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        if (text == list[i])
            return true;
    return false;
}
#define AMONG(text, list) Among(text, list, sizeof(list) / sizeof(list[0]))

struct Entry
{
    std::string name;
    bool folder;
    unsigned long long size;
};

bool InOrder(const Entry &a, const Entry &b)
{
    const std::string x = Lower(a.name), y = Lower(b.name);
    return x != y ? x < y : a.name < b.name;
}

std::vector<Entry> List(const std::string &folder)
{
    std::vector<Entry> entries;
    struct __finddata64_t found;
    const intptr_t search = _findfirst64((folder + "/*").c_str(), &found);
    if (search == -1)
        return entries;
    do {
        Entry entry;
        entry.name = found.name;
        entry.folder = (found.attrib & _A_SUBDIR) != 0;
        entry.size = (unsigned long long)found.size;
        if (entry.name != "." && entry.name != "..")
            entries.push_back(entry);
    } while (_findnext64(search, &found) == 0);
    _findclose(search);
    std::sort(entries.begin(), entries.end(), InOrder);
    return entries;
}

void FindMods(const std::string &folder, const std::string &shown, const std::string &image)
{
    const std::vector<Entry> entries = List(folder);
    for (size_t i = 0; i < entries.size(); i++) {
        const Entry &entry = entries[i];
        const std::string path = folder + "/" + entry.name, below = shown + entry.name;
        if (entry.name[0] == '.') {
            if (entry.folder)
                PortSwitchLogInfo("[Mods] %s is off (its name starts with a dot)", below.c_str());
            continue;
        }
        if (entry.folder) {
            if (shown.empty())
                gModFolders++;
            FindMods(path, below + "/", Type(entry.name) == "img" ? Lower(entry.name) : image);
            continue;
        }
        if (!AMONG(Type(entry.name), kTypes)) {
            if (Type(entry.name) == "asi")
                PortSwitchLogWarn("[Mods] %s is skipped: x86 code for the 32-bit PC game", below.c_str());
            else if (Type(entry.name) == "cs")
                PortSwitchLogWarn("[Mods] %s is skipped: a script goes in the cleo folder", below.c_str());
            gOtherFiles++;
            continue;
        }
        if (entry.size == 0 || entry.size > (unsigned long long)MOST_SECTORS * SECTOR) {
            PortSwitchLogWarn("[Mods] %s isn't used: it's %s", below.c_str(), entry.size ? "over 127 MB" : "empty");
            continue;
        }
        File file;
        file.path = path;
        file.shown = below;
        file.name = Lower(entry.name);
        file.image = image;
        file.size = (unsigned)entry.size;
        file.sector = file.sectors = 0;
        gFiles.push_back(file);
    }
}

// the game's own files: by path and by name, "" for a name that is there twice
struct GameIndex
{
    std::map<std::string, std::string> paths, names;
    std::map<std::string, std::string> streamed, clothes;

    void Add(const std::string &folder, const std::string &shown)
    {
        const std::vector<Entry> entries = List(folder);
        for (size_t i = 0; i < entries.size(); i++) {
            const std::string below = shown + entries[i].name, name = Lower(entries[i].name);
            if (entries[i].folder) {
                if (!shown.empty() || !AMONG(name, kNotGame))
                    Add(folder + "/" + entries[i].name, below + "/");
                continue;
            }
            if (!AMONG(Type(name), kTypes))
                continue;
            paths[Lower(below)] = below;
            names[name] = names.count(name) ? "" : below;
        }
    }

    static void AddArchive(const std::string &path, std::map<std::string, std::string> *to)
    {
        FILE *file = fopen(path.c_str(), "rb");
        if (!file)
            return;
        unsigned char head[8], entry[32];
        if (fread(head, 1, 8, file) == 8 && !memcmp(head, "VER2", 4)) {
            const unsigned count = head[4] | head[5] << 8 | head[6] << 16 | (unsigned)head[7] << 24;
            for (unsigned i = 0; i < count && fread(entry, 1, 32, file) == 32; i++) {
                entry[31] = 0;
                const std::string name = (const char *)entry + 8;
                (*to)[Lower(name)] = name;
            }
        }
        fclose(file);
    }
};

// `file` in place of `target`; a mod before it that has the same one loses it
void Use(Targets *targets, const std::string &target, int file)
{
    const Targets::const_iterator before = targets->find(target);
    if (before != targets->end())
        PortSwitchLogWarn("[Mods] %s is in two mods: %s is used, not %s", target.c_str(), gFiles[file].shown.c_str(),
                          gFiles[before->second].shown.c_str());
    (*targets)[target] = file;
}

// the audit's check of a mod's name against the game's: false if --case-strict refuses it
bool SameCase(const std::string &games, const File &file)
{
    const std::string own = file.shown.substr(file.shown.size() - games.size());
    return own == games || PortPcVfsNote(games, "modloader/" + file.shown);
}

void Match(const GameIndex &game, Targets *streamed, Targets *clothes, Targets *added)
{
    for (int i = 0; i < (int)gFiles.size(); i++) {
        const File &file = gFiles[i];
        const std::string type = Type(file.name);
        std::map<std::string, std::string>::const_iterator found;
        bool used = false, refused = false;

        if (file.image.empty()) {
            // the longest end of its path that is one of the game's
            bool byPath = false;
            for (size_t at = 0; !byPath && file.shown.find('/', at) != std::string::npos;
                 at = file.shown.find('/', at) + 1) {
                found = game.paths.find(Lower(file.shown.substr(at)));
                if (found == game.paths.end())
                    continue;
                byPath = true;
                if (SameCase(found->second, file))
                    Use(&gLoose, found->first, i);
            }
            if (byPath)
                continue;
            found = game.names.find(file.name);
            if (found != game.names.end() && !found->second.empty()) {
                if (SameCase(LastPart(found->second), file)) {
                    Use(&gLoose, Lower(found->second), i);
                    used = true;
                } else
                    refused = true;
            }
        }

        const bool onlyClothes = file.image == "player.img";
        found = game.streamed.find(file.name);
        const bool isStreamed = !onlyClothes && found != game.streamed.end();
        if (!isStreamed)
            found = game.clothes.find(file.name);
        if (isStreamed || found != game.clothes.end()) {
            if (SameCase(found->second, file))
                Use(isStreamed ? streamed : clothes, file.name, i);
            continue;
        }
        if (used || refused)
            continue;
        if (!onlyClothes && (type == "dff" || type == "txd"))
            Use(added, file.name, i);
        else
            PortSwitchLogWarn("[Mods] %s isn't used: the game has no %s%s", file.shown.c_str(), file.name.c_str(),
                              onlyClothes ? " in player.img" : "");
    }
}

void AddArchived(const Targets &targets, int kind, unsigned *sector)
{
    static const char *const how[] = {"in the archives", "in player.img", "new to the game"};
    for (Targets::const_iterator i = targets.begin(); i != targets.end(); ++i) {
        Archived archived;
        archived.name = i->first;
        archived.kind = kind;
        archived.file = i->second;
        File &file = gFiles[i->second];
        file.sector = *sector;
        file.sectors = (file.size + SECTOR - 1) / SECTOR;
        *sector += file.sectors;
        gArchived.push_back(archived);
        PortSwitchLogInfo("[Mods] %s (%s) <- %s", i->first.c_str(), how[kind], file.shown.c_str());
        if (file.size > HEAVY)
            PortSwitchLogWarn("[Mods] %s is %.1f MB: heavy for the streaming pool (the clean game's largest file is "
                              "2.5 MB)", file.shown.c_str(), file.size / MB);
    }
}

// the archived file that has this sector
const File *FileAt(unsigned sector)
{
    size_t low = 0, high = gArchived.size();
    while (low < high) {
        const size_t middle = (low + high) / 2;
        const File &file = gFiles[gArchived[middle].file];
        if (sector < file.sector)
            high = middle;
        else if (sector >= file.sector + file.sectors)
            low = middle + 1;
        else
            return &file;
    }
    return NULL;
}

// the same by its place in the streaming list, whose image number is the CD stream's
const File *ModAt(unsigned place)
{
    if (gImage < 0 || place >> IMAGE_SHIFT != (unsigned)gImage)
        return NULL;
    return FileAt(place & ((1u << IMAGE_SHIFT) - 1));
}

const File *LooseFile(const std::string &path)
{
    std::string rest;
    if (gLoose.empty() || !PortPcVfsGamePath(path, &rest))
        return NULL;
    const Targets::const_iterator found = gLoose.find(Lower(rest));
    return found == gLoose.end() ? NULL : &gFiles[found->second];
}

}  // namespace

void PortPcModsLoad(const std::string &modFolder, const std::string &gameFolder)
{
    gFiles.clear();
    gArchived.clear();
    gLoose.clear();
    gModFolders = gOtherFiles = 0;
    gImage = -1;
    FindMods(modFolder, "", "");
    if (gFiles.empty()) {
        PortSwitchLogInfo("[Mods] No mods in modloader");
        return;
    }

    GameIndex game;
    Targets streamed, clothes, added;
    game.Add(gameFolder, "");
    for (unsigned i = 0; i < sizeof(kStreamed) / sizeof(kStreamed[0]); i++)
        GameIndex::AddArchive(gameFolder + "/" + kStreamed[i], &game.streamed);
    GameIndex::AddArchive(gameFolder + "/" + kClothes, &game.clothes);
    Match(game, &streamed, &clothes, &added);

    for (Targets::const_iterator i = gLoose.begin(); i != gLoose.end(); ++i)
        PortSwitchLogInfo("[Mods] %s <- %s", i->first.c_str(), gFiles[i->second].shown.c_str());
    unsigned sector = 0;
    AddArchived(streamed, PC_MOD_REPLACES, &sector);
    AddArchived(clothes, PC_MOD_CLOTHES, &sector);
    AddArchived(added, PC_MOD_NEW, &sector);
    PortSwitchLogInfo("[Mods] %u folder(s): %u of the game's files and %u of the archives' replaced, %u new, %u file(s) "
                      "of other types ignored", gModFolders, (unsigned)gLoose.size(),
                      (unsigned)(streamed.size() + clothes.size()), (unsigned)added.size(), gOtherFiles);
}

std::string PortPcModsFile(const std::string &path)
{
    const File *file = LooseFile(path);
    return file ? file->path : std::string();
}

std::vector<std::string> PortPcFilesIn(const std::string &folder)
{
    const std::vector<Entry> entries = List(folder);
    std::vector<std::string> names;
    for (size_t i = 0; i < entries.size(); i++)
        if (!entries[i].folder)
            names.push_back(entries[i].name);
    return names;
}

unsigned PortPcModsLooseCount() { return (unsigned)gLoose.size(); }

extern "C" int PortPcModsArchiveCount(void) { return (int)gArchived.size(); }

extern "C" int PortPcModsArchiveFile(int i, const char **name, unsigned *sector, unsigned *sectors)
{
    const File &file = gFiles[gArchived[i].file];
    *name = gArchived[i].name.c_str();
    *sector = file.sector;
    *sectors = file.sectors;
    return gArchived[i].kind;
}

extern "C" void PortPcModsNotUsed(int i, const char *why)
{
    PortSwitchLogWarn("[Mods] %s isn't used: %s", gFiles[gArchived[i].file].shown.c_str(), why);
}

extern "C" int PortPcModsOpenImage(const char *name, int image)
{
    if (!name || strcmp(name, PC_MODS_IMAGE) != 0)
        return 0;
    gImage = image;
    return 1;
}

extern "C" long long PortPcModsRead(void *buffer, unsigned long long size, long long offset)
{
    const File *file = FileAt((unsigned)(offset / SECTOR));
    if (!file)
        return 0;  // the end
    const long long start = offset - (long long)file->sector * SECTOR;
    const unsigned long long room = (unsigned long long)file->sectors * SECTOR - start;
    if (size > room)
        size = room;
    const int fd = _open(file->path.c_str(), _O_RDONLY | _O_BINARY);
    if (fd < 0)
        return -1;
    unsigned long long total = 0;
    while (total < size) {
        const ssize_t got = PortPcPread(fd, (char *)buffer + total, (size_t)(size - total), start + (long long)total);
        if (got < 0) {
            const int error = errno;
            _close(fd);
            errno = error;
            return -1;
        }
        if (got == 0)
            break;
        total += (unsigned long long)got;
    }
    _close(fd);
    // to the end of its last sector, as an archive has it
    memset((char *)buffer + total, 0, (size_t)(size - total));
    return (long long)size;
}

extern "C" const char *PortPcModsFileAt(unsigned place)
{
    const File *file = ModAt(place);
    return file ? file->shown.c_str() : NULL;
}

extern "C" void PortPcModsInPool(unsigned place)
{
    const File *file = ModAt(place);
    if (file)
        gInPool.push_back(std::make_pair(file->sectors * SECTOR, file));
}

extern "C" void PortPcModsLogPool(void)
{
    double all = 0;
    std::string names;
    std::sort(gInPool.rbegin(), gInPool.rend());
    for (size_t i = 0; i < gInPool.size(); i++) {
        char size[40];
        all += gInPool[i].first;
        if (i >= MOST_NAMED)
            continue;
        snprintf(size, sizeof(size), " %.1f MB", gInPool[i].first / MB);
        names += (i ? ", " : "") + gInPool[i].second->shown + size;
    }
    if (!gInPool.empty())
        PortSwitchLogWarn("[Streaming] Mods are %.1f MB of the pool, %u file(s): %s%s", all / MB,
                          (unsigned)gInPool.size(), names.c_str(), gInPool.size() > MOST_NAMED ? "..." : "");
    gInPool.clear();
}

extern "C" const char *PortPcModsFileFor(const char *path)
{
    const File *file = path ? LooseFile(ResolvePath(path)) : NULL;
    return file ? file->shown.c_str() : NULL;
}
