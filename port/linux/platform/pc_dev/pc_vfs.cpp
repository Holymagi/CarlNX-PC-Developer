// CarlNX PC Developer: CarlNXVirtualFS (pc_vfs.h). Every path the game, the archives, the sounds, the movies and the
// user tracks open comes through ResolvePath (pc_files.cpp), which asks here.
#include "../platform.h"

#include "pc_vfs.h"

#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#undef getcwd

namespace {

const char kSdPrefix[] = "sdmc:";
const char kCarlNXFolder[] = "switch/CarlNX";
// under switch\CarlNX, or the game's folder: whose names are the modder's own
const char *const kModFolders[] = {"user", "modloader", "cleo"};

struct Root
{
    std::string folder;  // absolute, with '/', none at the end
    bool mod;            // all of it is the modder's; else only kModFolders are
    std::string shown;   // what the log puts before the rest
};

pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
std::string gSdFolder;
Root gUser, gUserAlias, gGame, gGameAlias, gCarlNX;
int gAudit;
bool gStrict;
std::map<std::string, bool> gKnown;  // paths looked up before and allowed
std::set<std::string> gSaid;         // mismatches and refused writes logged
unsigned gGameFiles, gModFiles, gRefused, gGameFilesLogged;

char Lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c; }

bool SameText(const std::string &a, const std::string &b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); i++)
        if (Lower(a[i]) != Lower(b[i]))
            return false;
    return true;
}

std::string Slashes(std::string path)
{
    for (size_t i = 0; i < path.size(); i++)
        if (path[i] == '\\')
            path[i] = '/';
    while (path.size() > 1 && path[path.size() - 1] == '/' && path[path.size() - 2] != ':')
        path.erase(path.size() - 1);
    return path;
}

// the path from its drive on, with no "." and ".." and no trailing spaces and dots, which Windows drops
std::string FullPath(const std::string &path)
{
    std::string text = Slashes(path);
    const bool drive = text.size() > 1 && text[1] == ':';
    if (!drive && text.compare(0, 2, "//") != 0) {
        char folder[1024];
        if (!getcwd(folder, sizeof(folder)))
            return "";
        std::string start = Slashes(folder);
        text = !text.empty() && text[0] == '/' ? start.substr(0, 2) + text : start + "/" + text;
    }
    std::vector<std::string> parts;
    for (size_t at = 0; at <= text.size();) {
        size_t end = text.find('/', at);
        if (end == std::string::npos)
            end = text.size();
        std::string part = text.substr(at, end - at);
        if (part == "..") {
            if (parts.size() > 1)
                parts.pop_back();
        } else if (part != ".") {
            while (!part.empty() && (part[part.size() - 1] == ' ' || part[part.size() - 1] == '.'))
                part.erase(part.size() - 1);
            if (!part.empty() || parts.size() < 2)  // a network path begins with two empty ones
                parts.push_back(part);
        }
        at = end + 1;
    }
    std::string full;
    for (size_t i = 0; i < parts.size(); i++)
        full += (i ? "/" : "") + parts[i];
    return full;
}

// `full` below `root`: what comes after it
bool Below(const Root &root, const std::string &full, std::string *rest)
{
    const size_t length = root.folder.size();
    if (length == 0 || full.size() <= length || full[length] != '/' || !SameText(full.substr(0, length), root.folder))
        return false;
    *rest = full.substr(length + 1);
    return true;
}

// `rest` as the disk has it, folder by folder: false if it isn't there
bool OnDisk(const std::string &folder, const std::string &rest, std::string *disk)
{
    std::string path = folder;
    disk->clear();
    for (size_t at = 0; at <= rest.size();) {
        size_t end = rest.find('/', at);
        if (end == std::string::npos)
            end = rest.size();
        const std::string part = rest.substr(at, end - at);
        char name[512];
        if (part.find_first_of("*?") != std::string::npos || !PortPcDiskName((path + "/" + part).c_str(), name, sizeof(name)))
            return false;
        // an 8.3 name is another name of the file, not another case of it
        *disk += (at ? "/" : "") + (SameText(part, name) ? std::string(name) : part);
        path += "/" + part;
        at = end + 1;
    }
    return true;
}

void SetRoot(Root *root, const std::string &folder, bool mod, const char *shown)
{
    root->folder = folder.empty() ? "" : FullPath(folder);
    root->mod = mod;
    root->shown = shown;
}

bool IsModFolder(const std::string &rest)
{
    const std::string first = rest.substr(0, rest.find('/'));
    for (unsigned i = 0; i < sizeof(kModFolders) / sizeof(kModFolders[0]); i++)
        if (SameText(first, kModFolders[i]))
            return true;
    return false;
}

}  // namespace

void PortPcVfsStart(const std::string &sdFolder, int audit, bool strict)
{
    pthread_mutex_lock(&gLock);
    gSdFolder = FullPath(sdFolder);
    gAudit = strict && audit == CASE_AUDIT_OFF ? CASE_AUDIT_ON : audit;
    gStrict = strict;
    gKnown.clear();
    gSaid.clear();
    gGameFiles = gModFiles = gRefused = gGameFilesLogged = 0;
    SetRoot(&gCarlNX, gSdFolder + "/" + kCarlNXFolder, false, "");
    SetRoot(&gUser, "", true, "user/");
    SetRoot(&gUserAlias, "", true, "user/");
    SetRoot(&gGame, "", false, "");
    SetRoot(&gGameAlias, "", false, "");
    pthread_mutex_unlock(&gLock);
}

void PortPcVfsSetGameFolder(const std::string &folder, const std::string &gamesName)
{
    pthread_mutex_lock(&gLock);
    SetRoot(&gGame, folder, false, "");
    SetRoot(&gGameAlias, gamesName == folder ? std::string() : gamesName, false, "");
    gKnown.clear();
    pthread_mutex_unlock(&gLock);
}

void PortPcVfsSetUserFolder(const std::string &folder, const std::string &gamesName)
{
    pthread_mutex_lock(&gLock);
    SetRoot(&gUser, folder, true, "user/");
    SetRoot(&gUserAlias, gamesName == folder ? std::string() : gamesName, true, "user/");
    gKnown.clear();
    pthread_mutex_unlock(&gLock);
}

std::string PortPcVfsMap(const std::string &path)
{
    const size_t length = sizeof(kSdPrefix) - 1;
    if (gSdFolder.empty() || path.size() < length || !SameText(path.substr(0, length), kSdPrefix))
        return path;
    const std::string rest = path.substr(length);
    return gSdFolder + (rest.empty() || rest[0] == '/' || rest[0] == '\\' ? "" : "/") + rest;
}

bool PortPcVfsCheck(const std::string &path)
{
    if (gAudit == CASE_AUDIT_OFF || path.empty())
        return true;
    const std::string full = FullPath(path);
    pthread_mutex_lock(&gLock);
    const bool known = gKnown.count(full) != 0;
    const Root *const roots[] = {&gUser, &gUserAlias, &gCarlNX, &gGame, &gGameAlias};
    const Root *root = NULL;
    std::string rest, disk;
    for (unsigned i = 0; !known && !root && i < sizeof(roots) / sizeof(roots[0]); i++)
        if (Below(*roots[i], full, &rest))
            root = roots[i];
    // somewhere else (a user track's shortcut), or not there: a file to be made, or the open says it
    if (known || !root || !OnDisk(root->folder, rest, &disk)) {
        pthread_mutex_unlock(&gLock);
        return true;
    }
    const bool mod = root->mod || IsModFolder(rest);
    const bool same = disk == rest;
    const bool refuse = !same && mod && gStrict;
    const bool say = !same && gSaid.insert(root->folder + "/" + rest).second;
    if (!refuse)
        gKnown[full] = true;
    if (say)
        (mod ? gModFiles : gGameFiles)++;
    if (refuse)
        gRefused++;
    const std::string shown = root->shown;
    const int audit = gAudit;
    pthread_mutex_unlock(&gLock);

    if (say && mod)
        PortSwitchLogWarn("[VirtualFS] Case mismatch: requested '%s%s', disk has '%s%s'%s", shown.c_str(), rest.c_str(),
                          shown.c_str(), disk.c_str(), refuse ? " (--case-strict: not opened)" : "");
    else if (say && audit == CASE_AUDIT_FULL)
        PortSwitchLogInfo("[VirtualFS] Case mismatch (game file, matched as on the Switch): requested '%s', disk has '%s'",
                          rest.c_str(), disk.c_str());
    return !refuse;
}

bool PortPcVfsNote(const std::string &requested, const std::string &disk)
{
    pthread_mutex_lock(&gLock);
    const bool on = gAudit != CASE_AUDIT_OFF, refuse = on && gStrict;
    const bool say = on && gSaid.insert(requested + "|" + disk).second;
    if (say)
        gModFiles++;
    if (refuse)
        gRefused++;
    pthread_mutex_unlock(&gLock);
    if (say)
        PortSwitchLogWarn("[VirtualFS] Case mismatch: requested '%s', disk has '%s'%s", requested.c_str(), disk.c_str(),
                          refuse ? " (--case-strict: not used)" : "");
    return !refuse;
}

bool PortPcVfsGamePath(const std::string &path, std::string *rest)
{
    const std::string full = FullPath(path);
    pthread_mutex_lock(&gLock);
    const bool below = Below(gGame, full, rest) || Below(gGameAlias, full, rest);
    pthread_mutex_unlock(&gLock);
    return below;
}

bool PortPcVfsWritable(const std::string &path)
{
    const std::string full = FullPath(path);
    std::string rest;
    pthread_mutex_lock(&gLock);
    bool game = Below(gGame, full, &rest) || Below(gGameAlias, full, &rest);
    if (!game && !gGame.folder.empty())
        game = SameText(full, gGame.folder) || SameText(full, gGameAlias.folder);
    // the card in the game's folder, or the game on the card, as the Switch has it: then only the mods' folders
    const bool onCard = SameText(gGame.folder, gCarlNX.folder);
    const bool allowed = !game || Below(gUser, full, &rest) || Below(gUserAlias, full, &rest) ||
                         (Below(gCarlNX, full, &rest) && (!onCard || IsModFolder(rest)));
    const bool say = !allowed && gSaid.insert("write " + full).second;
    pthread_mutex_unlock(&gLock);
    if (say)
        PortSwitchLogError("[VirtualFS] Refused to write, rename or delete in the game's folder: %s", full.c_str());
    return allowed;
}

void PortPcVfsCheckLayout()
{
    const char *const names[] = {"switch/CarlNX/user/settings.ini", "switch/CarlNX/user", "switch/CarlNX/modloader",
                                 "switch/CarlNX/cleo"};
    if (gAudit == CASE_AUDIT_OFF)
        return;
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        std::string disk;
        if (OnDisk(gSdFolder, names[i], &disk) && disk != names[i])
            PortSwitchLogWarn("[VirtualFS] Case mismatch: requested 'sdmc:/%s', disk has 'sdmc:/%s'", names[i],
                              disk.c_str());
    }
}

void PortPcVfsLogSummary()
{
    pthread_mutex_lock(&gLock);
    const unsigned files = gGameFiles, mods = gModFiles, refused = gRefused;
    const int audit = gAudit;
    const bool news = audit != CASE_AUDIT_OFF && (files + mods != gGameFilesLogged || gGameFilesLogged == 0);
    gGameFilesLogged = files + mods;
    pthread_mutex_unlock(&gLock);
    if (news)
        PortSwitchLogInfo("[VirtualFS] Case audit so far: %u mod or user name(s) in another case than the disk's (%u "
                          "open(s) refused); %u of the game's own file and folder names, which the Switch matches too%s", mods, refused, files,
                          audit == CASE_AUDIT_FULL ? "" : " (--case-audit=full names them)");
}

void PortPcVfsCounts(unsigned *gameFiles, unsigned *modFiles, unsigned *refused)
{
    pthread_mutex_lock(&gLock);
    *gameFiles = gGameFiles;
    *modFiles = gModFiles;
    *refused = gRefused;
    pthread_mutex_unlock(&gLock);
}
