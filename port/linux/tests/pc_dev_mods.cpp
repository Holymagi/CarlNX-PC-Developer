// CarlNX PC Developer: the modloader folder (platform/pc_dev/pc_mods.cpp) through the file layer, on a game and a card
// made here; and the game's folder, which nothing may write in (pc_vfs.cpp).
#include <windows.h>

#include "../platform/platform.h"
#include "../platform/pc_dev/pc_mods.h"
#include "../platform/pc_dev/pc_vfs.h"
#include "pc_dev_img.h"

#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <vector>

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

static bool Has(const char *text) { return logged.find(text) != std::string::npos; }
static bool Logged(const char *text)
{
    if (!Has(text))
        fprintf(stderr, "not logged: %s\nbut:\n%s", text, logged.c_str());
    return Has(text);
}

static std::vector<std::string> made;  // files and folders, to remove
static std::string top;

static void Folder(const char *path)
{
    CHECK(mkdir((top + path).c_str(), 0777) == 0);
    made.push_back(top + path);
}

static void Write(const char *path, const std::string &text)
{
    FILE *file = fopen((top + path).c_str(), "wb");
    CHECK(file != NULL);
    if (!file)
        return;
    CHECK(fwrite(text.data(), 1, text.size(), file) == text.size());
    fclose(file);
    made.push_back(top + path);
}

static std::string Read(const char *path)
{
    char text[64] = "";
    FILE *file = fopen(path, "rb");
    if (!file)
        return "(none)";
    const size_t size = fread(text, 1, sizeof(text), file);
    fclose(file);
    return std::string(text, size);
}

static std::string ReadWin32(const char *path)
{
    char text[64];
    DWORD done = 0;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return "(none)";
    ReadFile(file, text, sizeof(text), &done, NULL);
    CloseHandle(file);
    return std::string(text, done);
}

static std::string Archive(const char *const *names, int count)
{
    std::string text = std::string("VER2") + (char)count + std::string(3, '\0');
    for (int i = 0; i < count; i++)
        text += std::string(8, '\1') + (std::string(names[i]) + std::string(24, '\0')).substr(0, 24);
    return text;
}

// "kind:sectors" of an archived file, "" if it isn't one of the mods'
static std::string Archived(const char *wanted, unsigned *at = NULL)
{
    for (int i = 0; i < PortPcModsArchiveCount(); i++) {
        const char *name;
        unsigned sector, sectors;
        const int kind = PortPcModsArchiveFile(i, &name, &sector, &sectors);
        char text[32];
        snprintf(text, sizeof(text), "%d:%u", kind, sectors);
        if (at)
            *at = sector;
        if (!strcmp(name, wanted))
            return text;
    }
    return "";
}

static void CheckMods(const std::string &mods)
{
    PortPcVfsStart(top + "\\sd", CASE_AUDIT_OFF, false);
    PortPcVfsSetGameFolder(top + "\\game");
    PortPcVfsSetUserFolder(top + "\\sd\\switch\\CarlNX\\user", top + "\\sd\\switch\\CarlNX\\user");
    CHECK(Read("DATA\\HANDLING.CFG") == "game handling");  // not loaded yet
    logged.clear();
    PortPcModsLoad(mods, ".");

    // the game's folder: by path, by name, from any folder, for reading only
    CHECK(Read("DATA\\HANDLING.CFG") == "pack handling" && ReadWin32("data/handling.cfg") == "pack handling");
    CHECK(chdir("TEXT") == 0 && Read("AMERICAN.GXT") == "named text" && chdir("..") == 0);
    CHECK(Read((top + "\\game\\text\\american.gxt").c_str()) == "named text");
    CHECK(Read("data\\water.dat") == "game water");
    CHECK(Read("data\\peds.ide") == "game peds");                // in two folders by name: only by path
    CHECK(Read("data\\maps\\peds.ide") == "pack maps peds");
    CHECK(!strcmp(PortPcModsFileFor("data\\handling.cfg"), "Pack/deep/Data/handling.cfg"));
    CHECK(PortPcModsFileFor("data\\water.dat") == NULL);
    CHECK(PortPcModsLooseCount() == 4);  // and arrow.dff

    // the archives'
    unsigned at = 0;
    CHECK(Archived("infernus.dff", &at) == "0:2");
    CHECK(Archived("coach.dff") == "0:1");    // in both archives: the world's
    CHECK(Archived("coach.txd") == "1:1");    // in a player.img folder: the clothes'
    CHECK(Archived("torso.txd") == "1:1" && Archived("mynew.dff") == "2:1");
    CHECK(Archived("arrow.dff") == "0:1" && Read("models\\arrow.dff") == "pack arrow");  // in both places
    CHECK(Archived("off.dff").empty() && Archived("handling.cfg").empty() && Archived("empty.txd").empty());
    CHECK(Archived("nothere.ifp").empty() && Archived("nothere.txd").empty());

    // a read, as the CD stream's: to the end of the sectors, and over the edge between two files
    std::vector<char> data(3 * 2048, 'x');
    CHECK(!PortPcModsOpenImage("MODELS\\GTA3.IMG", 0) && PortPcModsFileAt(at) == NULL);
    CHECK(PortPcModsOpenImage(PC_MODS_IMAGE, 6));
    CHECK(PortPcModsRead(&data[0], 2 * 2048, at * 2048ll) == 2 * 2048);
    CHECK(data[0] == 'i' && data[2999] == 'i' && data[3000] == 0 && data[4095] == 0 && data[4096] == 'x');
    CHECK(PortPcModsRead(&data[0], 3 * 2048, at * 2048ll + 2048) == 2048 && data[951] == 'i' && data[952] == 0);
    CHECK(PortPcModsRead(&data[0], 2048, 0x7fffff00000ll) == 0);
    CHECK(!strcmp(PortPcModsFileAt(6u << 24 | (at + 1)), "Pack/infernus.dff") && PortPcModsFileAt(at + 1) == NULL);
    CHECK(PortPcModsFileAt(6u << 24 | 0xffffff) == NULL);

    CHECK(Logged("[WARN] [Mods] infernus.dff is in two mods: Pack/infernus.dff is used, not another/infernus.dff"));
    CHECK(Logged("[Mods] data/handling.cfg <- Pack/deep/Data/handling.cfg"));
    CHECK(Logged("[Mods] torso.txd (in player.img) <- Pack/Torso.TXD"));
    CHECK(Logged("[Mods] mynew.dff (new to the game) <- Pack/mynew.dff"));
    CHECK(Logged("[Mods] .Off is off") && Logged("Pack/empty.txd isn't used: it's empty"));
    CHECK(Logged("Pack/nothere.ifp isn't used: the game has no nothere.ifp"));
    CHECK(Logged("Pack/player.img/nothere.txd isn't used: the game has no nothere.txd in player.img"));
    CHECK(Logged("1 file(s) of other types ignored"));
    CHECK(!Has("Case mismatch"));

    CHECK(Archived("infernus.txd", &at) == "0:4609" && Logged("Pack/infernus.txd is 9.0 MB: heavy for the streaming pool"));
    CHECK(logged.find("heavy") == logged.rfind("heavy"));
    PortPcModsInPool(6u << 24 | at);
    Archived("infernus.dff", &at);
    PortPcModsInPool(6u << 24 | at);
    PortPcModsInPool(at);  // the game's own
    PortPcModsLogPool();
    CHECK(Logged("[WARN] [Streaming] Mods are 9.0 MB of the pool, 2 file(s): Pack/infernus.txd 9.0 MB, "
                 "Pack/infernus.dff 0.0 MB\n"));
    logged.clear();
    PortPcModsLogPool();
    CHECK(logged.empty());  // none left from the last time

    // a file deleted since: an error, not a crash
    CHECK(remove((mods + "\\Pack\\mynew.dff").c_str()) == 0);
    CHECK(Archived("mynew.dff", &at) == "2:1" && PortPcModsRead(&data[0], 2048, at * 2048ll) == -1);
    Write("\\sd\\switch\\CarlNX\\modloader\\Pack\\mynew.dff", "new");

    // the audit: a mod's name in another case than the game's, by path and in an archive
    for (int strict = 0; strict < 2; strict++) {
        PortPcVfsStart(top + "\\sd", CASE_AUDIT_ON, strict != 0);
        PortPcVfsSetGameFolder(top + "\\game");
        logged.clear();
        PortPcModsLoad(mods, ".");
        CHECK(Logged("[WARN] [VirtualFS] Case mismatch: requested 'data/handling.cfg', disk has "
                     "'modloader/Pack/deep/Data/handling.cfg'"));
        CHECK(Logged("requested 'torso.txd', disk has 'modloader/Pack/Torso.TXD'") == true);
        CHECK(Has("--case-strict: not used") == (strict != 0));
        CHECK(Read("data\\handling.cfg") == (strict ? "game handling" : "pack handling"));
        CHECK(Archived("torso.txd") == (strict ? "" : "1:1") && Archived("infernus.dff") == "0:2");
    }

    logged.clear();
    PortPcModsLoad(top + "\\nofolder", ".");
    CHECK(Logged("No mods") && PortPcModsArchiveCount() == 0 && Read("DATA\\HANDLING.CFG") == "game handling");
}

// the letter of the archive's files the game would open by this name; '?' if it isn't one of ours
static char Letter(const char *path)
{
    const std::string file = PortPcModsFile(ResolvePath(path));
    FILE *archive = file.empty() ? NULL : fopen(file.c_str(), "rb");
    char letter = '?';
    if (archive) {
        CHECK(fseek(archive, 2048, SEEK_SET) == 0 && fread(&letter, 1, 1, archive) == 1);
        fclose(archive);
    }
    return letter;
}

// whole archives. The game's gta3.img has infernus.dff and .txd, coach.dff and .txd, and arrow.dff, all of 257 sectors
static void CheckWholeArchives()
{
    const std::string whole = "\\whole";
    Folder("\\whole");
    Folder("\\whole\\Alpha");
    Folder("\\whole\\Alpha\\player.img");  // a folder: its files are single ones
    Folder("\\whole\\Beta");
    Folder("\\whole\\Zeta");
    Folder("\\whole\\Zeta\\Models");
    Folder("\\whole\\Zz");
    Folder("\\whole\\.Zzz");
    Write("\\whole\\Alpha\\gta3.img", MakeImg("infernus.dff:1:a"));
    Write("\\whole\\Alpha\\player.img\\torso.txd", "single torso");
    Write("\\whole\\Alpha\\infernus.dff", "single infernus");
    Write("\\whole\\Alpha\\coach.txd", "single coach");
    Write("\\whole\\Alpha\\custom.img", MakeImg("x.dff:1:c"));
    Write("\\whole\\Alpha\\anim.img", MakeImg("x.ifp:1:c"));
    Write("\\whole\\Beta\\player.img", MakeImg("torso.txd:257:p coach.dff:257:p coach.txd:257:p"));
    // over 8 MB with one file that is, and one of the game's files left out
    Write("\\whole\\Zeta\\Models\\gta3.img", MakeImg("INFERNUS.dff:257:z infernus.txd:4097:z "
                                                     "arrow.dff:257:z map.ipl:1:z fresh.dff:2:z"));
    Write("\\whole\\Zz\\gta3.img", MakeImg("infernus.dff:9:b").substr(0, 9000));
    Write("\\whole\\Zz\\player.img", "not an archive");
    Write("\\whole\\.Zzz\\gta3.img", MakeImg("infernus.dff:1:o"));

    PortPcVfsStart(top + "\\sd", CASE_AUDIT_OFF, false);
    PortPcVfsSetGameFolder(top + "\\game");
    logged.clear();
    PortPcModsLoad(top + whole, ".");

    // the last folder's that is whole and on
    CHECK(Letter("MODELS\\GTA3.IMG") == 'z' && Letter("models/player.img") == 'p' && Letter("models\\gta_int.img") == '?');
    CHECK(Logged("[ERROR] [Mods] Zz/gta3.img isn't used: it's cut short or damaged: infernus.dff is past its end. Another mod's "
                 "gta3.img is read if there is one, else the game's own"));
    CHECK(Logged("[ERROR] [Mods] Zz/player.img isn't used: it isn't a San Andreas archive (no VER2 at its start)"));
    CHECK(Logged("[WARN] [Mods] models/gta3.img is in two mods: Zeta/Models/gta3.img is used, not Alpha/gta3.img"));
    CHECK(Logged("[Mods] .Zzz is off") && !Has(".Zzz/"));
    CHECK(Logged("[WARN] [Mods] Alpha/custom.img isn't used: the game has no custom.img"));
    CHECK(Logged("[WARN] [Mods] Alpha/anim.img isn't used: the game never reads anim.img"));

    // how it differs. coach.txd is Alpha's single file, so only coach.dff isn't there
    CHECK(Logged("[Mods] models/gta3.img <- Zeta/Models/gta3.img (whole archive: 5 files, 1 of another size, 2 new, 1 missing)"));
    CHECK(Logged("[Mods] models/player.img <- Beta/player.img (whole archive: 3 files, 0 of another size, 0 new, 0 missing)"));
    CHECK(Logged("[WARN] [Mods] Zeta/Models/gta3.img has 1 of the game's files missing: coach.dff. The game may stop"));
    CHECK(Logged("Zeta/Models/gta3.img doesn't have the game's .ipl files in the game's order"));
    CHECK(!Has("Beta/player.img has") && !Has("Beta/player.img doesn't"));
    CHECK(logged.find("rebuild") == std::string::npos);
    // 8 MB is a file's in it, not the archive's
    CHECK(Logged("Zeta/Models/gta3.img has 1 file(s) heavy for the streaming pool (the clean game's largest is 2.5 MB): "
                 "infernus.txd 8.0 MB\n") && logged.find("heavy") == logged.rfind("heavy"));
    CHECK(Logged("[Mods] 4 folder(s): 2 whole archive(s), 0 of the game's files and 3 of the archives' replaced, 0 new, 0 file(s)"));

    // single files go over the archives'. coach.txd is the world's, as without the archive that leaves it out, not the
    // clothes' of the same name
    CHECK(Archived("infernus.dff") == "0:1" && Archived("torso.txd") == "1:1" && Archived("coach.txd") == "0:1");
    // and each is known by its place
    unsigned at = 0;
    Archived("infernus.dff", &at);
    CHECK(PortPcModsImage(ResolvePath("MODELS\\GTA3.IMG"), 0) == PortPcModsFile(ResolvePath("MODELS\\GTA3.IMG")));
    CHECK(PortPcModsImage(ResolvePath("models\\gta_int.img"), 1).empty() && PortPcModsOpenImage(PC_MODS_IMAGE, 2));
    CHECK(!strcmp(PortPcModsFileAt(5), "Zeta/Models/gta3.img") && PortPcModsFileAt(1u << 24 | 5) == NULL);
    CHECK(!strcmp(PortPcModsFileAt(2u << 24 | at), "Alpha/infernus.dff"));
    // the pool's line is of single files: a whole archive's are mostly the game's
    logged.clear();
    PortPcModsInPool(5);
    PortPcModsLogPool();
    CHECK(logged.empty());

    // the audit goes by the archive's own name. Refused, the mod's before it is used
    CHECK(rename((top + "\\whole\\Zeta\\Models\\gta3.img").c_str(), (top + "\\whole\\Zeta\\Models\\GTA3.img").c_str()) == 0);
    for (int strict = 0; strict < 2; strict++) {
        PortPcVfsStart(top + "\\sd", CASE_AUDIT_ON, strict != 0);
        PortPcVfsSetGameFolder(top + "\\game");
        logged.clear();
        PortPcModsLoad(top + whole, ".");
        CHECK(Logged("[WARN] [VirtualFS] Case mismatch: requested 'models/gta3.img', disk has "
                     "'modloader/Zeta/Models/GTA3.img'"));
        CHECK(Letter("MODELS\\GTA3.IMG") == (strict ? 'a' : 'z') && Letter("models/player.img") == 'p');
    }
    // five names at most
    CHECK(Logged("Alpha/gta3.img has 3 of the game's files missing: infernus.txd, coach.dff, arrow.dff. The game"));
    PortPcModsLoad(top + "\\nofolder", ".");
}

// nothing in the game's folder can be made, changed, renamed or deleted
static void CheckReadOnly()
{
    PortPcVfsStart(top + "\\sd", CASE_AUDIT_OFF, false);
    PortPcVfsSetGameFolder(top + "\\game");
    PortPcVfsSetUserFolder(top + "\\sd\\switch\\CarlNX\\user", top + "\\sd\\switch\\CarlNX\\user");
    logged.clear();
    const char *const modes[] = {"w", "wb", "a", "r+b", "w+"};
    for (int i = 0; i < 5; i++)
        CHECK(fopen("data\\water.dat", modes[i]) == NULL && errno == EACCES);
    CHECK(fopen("new.txt", "w") == NULL && fopen("..\\game\\DATA\\new.txt", "w") == NULL && _access("new.txt", 0) != 0);
    CHECK(mkdir("newfolder", 0777) == -1 && _access("newfolder", 0) != 0);
    CHECK(!DeleteFileA("data\\water.dat") && GetLastError() == 5);
    CHECK(!DeleteFileA("data\\missing.dat") && GetLastError() == 2);
    CHECK(!MoveFileExA("data\\water.dat", "data\\w.dat", 1) && !MoveFileExA("data\\water.dat", "sdmc:/w.dat", 1));
    CHECK(!MoveFileExA("sdmc:/switch/CarlNX/modloader/Pack/mynew.dff", "data\\water.dat", 1));
    CHECK(CreateFileA("data\\water.dat", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL) ==
          INVALID_HANDLE_VALUE);
    CHECK(CreateFileA("new.txt", GENERIC_WRITE, 0, NULL, 2, 0, NULL) == INVALID_HANDLE_VALUE);  // CREATE_ALWAYS
    CHECK(Read("data\\water.dat") == "game water" && _access("new.txt", 0) != 0);
    CHECK(Logged("[ERROR] [VirtualFS] Refused to write, rename or delete in the game's folder: "));
    // the card is the user's
    FILE *file = fopen("sdmc:/switch/CarlNX/user/x.b", "wb");
    CHECK(file != NULL);
    if (file)
        fclose(file);
    CHECK(MoveFileExA("sdmc:/switch/CarlNX/user/x.b", "sdmc:/switch/CarlNX/user/y.b", 1));
    CHECK(DeleteFileA("sdmc:/switch/CarlNX/user/y.b"));

    // the game on the card itself: the mods' folders are the user's, the rest isn't
    PortPcVfsSetGameFolder(top + "\\sd\\switch\\CarlNX");
    CHECK(PortPcVfsWritable(ResolvePath("sdmc:/switch/CarlNX/user/a")) && PortPcVfsWritable(ResolvePath("sdmc:/switch/CarlNX/cleo/a.txt")));
    CHECK(!PortPcVfsWritable(ResolvePath("sdmc:/switch/CarlNX/data/gta.dat")) && !PortPcVfsWritable(ResolvePath("sdmc:/switch/CarlNX")));
    // the card inside the game's folder
    PortPcVfsSetGameFolder(top);
    CHECK(PortPcVfsWritable(ResolvePath("sdmc:/switch/CarlNX/user/a")) && !PortPcVfsWritable(top + "\\game\\a"));
}

int main()
{
    char start[512], name[64];
    CHECK(getcwd(start, sizeof(start)) != NULL);
    snprintf(name, sizeof(name), "\\pc_dev_mods_test_%d", (int)getpid());
    top = std::string(start) + name;
    Folder("");
    Folder("\\game");
    Folder("\\game\\data");
    Folder("\\game\\data\\maps");
    Folder("\\game\\models");
    Folder("\\game\\text");
    Folder("\\sd");
    Folder("\\sd\\switch");
    Folder("\\sd\\switch\\CarlNX");
    Folder("\\sd\\switch\\CarlNX\\user");
    Folder("\\sd\\switch\\CarlNX\\modloader");
    Folder("\\sd\\switch\\CarlNX\\modloader\\Pack");
    Folder("\\sd\\switch\\CarlNX\\modloader\\Pack\\deep");
    Folder("\\sd\\switch\\CarlNX\\modloader\\Pack\\deep\\Data");
    Folder("\\sd\\switch\\CarlNX\\modloader\\Pack\\data");
    Folder("\\sd\\switch\\CarlNX\\modloader\\Pack\\data\\maps");
    Folder("\\sd\\switch\\CarlNX\\modloader\\Pack\\player.img");
    Folder("\\sd\\switch\\CarlNX\\modloader\\another");
    Folder("\\sd\\switch\\CarlNX\\modloader\\.Off");

    const char *const gta3[] = {"infernus.dff", "infernus.txd", "coach.dff", "coach.txd", "arrow.dff"};
    const char *const player[] = {"torso.txd", "coach.dff", "coach.txd"};
    Write("\\game\\models\\gta3.img", Archive(gta3, 5));
    Write("\\game\\models\\player.img", Archive(player, 3));
    Write("\\game\\models\\arrow.dff", "game arrow");
    Write("\\game\\data\\handling.cfg", "game handling");
    Write("\\game\\data\\water.dat", "game water");
    Write("\\game\\data\\peds.ide", "game peds");
    Write("\\game\\data\\maps\\peds.ide", "game maps peds");
    Write("\\game\\text\\american.gxt", "game text");
    const std::string pack = "\\sd\\switch\\CarlNX\\modloader\\Pack\\";
    Write((pack + "deep\\Data\\handling.cfg").c_str(), "pack handling");
    Write((pack + "data\\maps\\peds.ide").c_str(), "pack maps peds");
    Write((pack + "american.gxt").c_str(), "named text");
    Write((pack + "infernus.dff").c_str(), std::string(3000, 'i'));
    Write((pack + "infernus.txd").c_str(), std::string((9 << 20) + 1, 't'));
    Write((pack + "coach.dff").c_str(), "pack coach");
    Write((pack + "player.img\\coach.txd").c_str(), "pack coach");
    Write((pack + "player.img\\nothere.txd").c_str(), "x");
    Write((pack + "Torso.TXD").c_str(), "pack torso");
    Write((pack + "mynew.dff").c_str(), "new");
    Write((pack + "arrow.dff").c_str(), "pack arrow");
    Write((pack + "nothere.ifp").c_str(), "x");
    Write((pack + "empty.txd").c_str(), "");
    Write((pack + "readme.txt").c_str(), "x");
    Write("\\sd\\switch\\CarlNX\\modloader\\another\\infernus.dff", "other");
    Write("\\sd\\switch\\CarlNX\\modloader\\.Off\\off.dff", "off");

    CHECK(chdir((top + "\\game").c_str()) == 0);
    CheckMods(top + "\\sd\\switch\\CarlNX\\modloader");
    CheckWholeArchives();
    CheckReadOnly();
    PortPcVfsStart(top + "\\sd", CASE_AUDIT_OFF, false);
    CHECK(chdir(start) == 0);
    for (size_t i = made.size(); i-- > 0;)
        if (remove(made[i].c_str()) != 0)
            rmdir(made[i].c_str());
    CHECK(_access(top.c_str(), 0) != 0);
    if (failures) {
        fprintf(stderr, "pc_dev_mods: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_mods: ok\n");
    return 0;
}
