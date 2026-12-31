// CarlNX PC Developer: a mod's whole .img archive, as the game reads it: its list of files (platform/pc_dev/pc_img.cpp),
// and its files by the CD stream itself (platform/cdstream_linux.cpp), with one of over 4 GB, which is a sparse file here.
#include <windows.h>

#include "../platform/platform.h"
#include "../platform/pc_dev/pc_img.h"
#include "../platform/pc_dev/pc_mods.h"
#include "../platform/pc_dev/pc_vfs.h"
#include "IOP/cdstream/CdStream.h"
#include "pc_dev_img.h"

#include <io.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

// the stand-in <windows.h> doesn't have it
extern "C" __declspec(dllimport) int __stdcall DeviceIoControl(void *, unsigned, void *, unsigned, void *, unsigned,
                                                               unsigned *, void *);
#define SET_SPARSE 0x900c4  // FSCTL_SET_SPARSE

// what the CD stream has from osw_linux.cpp
unsigned long long PortNanoseconds() { return (unsigned long long)clock() * 1000000ull; }
void PortWaitNote(const char *, const void *) {}
bool portRateTrace;
unsigned long long portRateCdWait, portRateCdBytes;
unsigned portRateCdReads;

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

static std::string top;
static std::vector<std::string> made;

static void Folder(const char *path)
{
    CHECK(mkdir((top + path).c_str(), 0777) == 0);
    made.push_back(top + path);
}

static void Write(const std::string &path, const std::string &text)
{
    FILE *file = fopen((top + path).c_str(), "wb");
    CHECK(file != NULL);
    if (!file)
        return;
    CHECK(fwrite(text.data(), 1, text.size(), file) == text.size());
    fclose(file);
    made.push_back(top + path);
}

static void WriteAt(int file, unsigned sector, const std::string &text)
{
    const long long at = (long long)sector * PC_IMG_SECTOR;
    CHECK(_lseeki64(file, at, SEEK_SET) == at && _write(file, text.data(), (unsigned)text.size()) == (int)text.size());
}

// the fault of an archive with this in it, "" for none
static std::string Fault(const std::string &text, size_t files)
{
    std::vector<PortPcImgFile> found;
    std::string error;
    Write("\\one.img", text);
    FILE *file = fopen((top + "\\one.img").c_str(), "rb");
    CHECK(file != NULL);
    if (!file)
        return "";
    CHECK(PortPcImgRead(file, &found, &error) == error.empty() && found.size() == files);
    fclose(file);
    made.pop_back();
    CHECK(remove((top + "\\one.img").c_str()) == 0);
    return error;
}

static bool Says(const std::string &error, const char *text)
{
    if (error.find(text) == std::string::npos)
        fprintf(stderr, "said: %s\n", error.c_str());
    return error.find(text) != std::string::npos;
}

static void CheckList()
{
    const std::string good = MakeImg("a.dff:1:a B.txd:2:b");
    CHECK(Fault(good, 2).empty());
    CHECK(Fault(good.substr(0, good.size() - 2047), 2).empty());  // its last sector isn't full, as some tools leave it
    CHECK(Says(Fault(good.substr(0, good.size() - 2048), 2), "cut short or damaged: B.txd is past its end"));
    CHECK(Says(Fault(good.substr(0, 40), 0), "its list of 2 files isn't all there"));
    CHECK(Says(Fault(good.substr(0, 6), 0), "too short") && Says(Fault("", 0), "too short"));
    CHECK(Says(Fault("VER3" + good.substr(4), 0), "no VER2") && Says(Fault(std::string(4096, '\0'), 0), "no VER2"));
    CHECK(Says(Fault("VER2" + Number(0, 4), 0), "no files in it"));
    CHECK(Says(Fault("VER2" + Number(0xffffffff, 4) + good.substr(8), 0), "its list of 4294967295 files"));
    std::string bad = good;
    bad.replace(8 + 8, 24, std::string(24, 'n'));  // no end
    CHECK(Says(Fault(bad, 1), "the name of file 1 of 2"));
    bad = good;
    bad[8 + 32 + 8] = 0;
    CHECK(Says(Fault(bad, 1), "the name of file 2 of 2"));
    bad = good;
    bad.replace(8, 4, Number(0xfffffff0, 4));  // sector + size, and the bytes of both, are over 32 bits
    CHECK(Says(Fault(bad, 2), "a.dff is past its end"));

    // the second size goes before the first
    std::vector<PortPcImgFile> found;
    std::string error, both = good;
    both.replace(8 + 32 + 4, 4, Number(1, 2) + Number(2, 2));
    Write("\\two.img", both);
    FILE *file = fopen((top + "\\two.img").c_str(), "rb");
    CHECK(file && PortPcImgRead(file, &found, &error) && found[1].sectors == 2 && found[1].sector == 2 &&
          found[1].name == "B.txd" && found[1].Bytes() == 4096);
    if (file)
        fclose(file);
}

// the letter all of these sectors have, by the CD stream; '?' if they don't have one
static char Stream(int image, unsigned sector, unsigned sectors)
{
    static char data[8 * 2048];
    memset(data, '?', sizeof(data));
    CHECK(CdStreamRead(0, data, (unsigned)image | sector, sectors) == 1 && CdStreamSync(0) == 0);
    for (unsigned i = 1; i < sectors * 2048; i++)
        if (data[i] != data[0])
            return '?';
    return data[0];
}

static void CheckStream()
{
    // over 2 GB, over the edge of 4 GB, and after it; and 'x' where an offset cut to 32 bits would read
    const unsigned GB4 = 1u << 21, GB2 = 1u << 20;  // in sectors
    char places[160];
    snprintf(places, sizeof(places), "infernus.dff:1:i wrong.dff:8:x infernus.txd:2:t:%u coach.dff:4:e:%u coach.txd:2:h:%u",
             GB2 + 3, GB4 - 2, GB4 + 5);
    const std::vector<MadeFile> files = MakeFiles(places);
    const std::string head = MakeImgHead(files), big = "\\sd\\switch\\CarlNX\\modloader\\Zeta\\gta3.img";
    Write(big, head);
    const int file = _open((top + big).c_str(), _O_RDWR | _O_BINARY);
    unsigned done = 0;
    CHECK(file >= 0 && DeviceIoControl((void *)_get_osfhandle(file), SET_SPARSE, NULL, 0, NULL, 0, &done, NULL));
    for (size_t i = 0; i < files.size(); i++)
        WriteAt(file, files[i].sector, std::string(files[i].sectors * 2048, files[i].letter));
    CHECK(_filelengthi64(file) == (GB4 + 7) * 2048ll);
    _close(file);

    logged.clear();
    PortPcModsLoad(top + "\\sd\\switch\\CarlNX\\modloader", ".");
    CHECK(Logged("[Mods] models/gta3.img <- Zeta/gta3.img (whole archive: 5 files, 4 of another size, 1 new, 0 missing)"));
    CHECK(logged.find("isn't used") == std::string::npos && logged.find("heavy") == std::string::npos);
    CHECK(Logged("[WARN] [Mods] Zeta/gta3.img was changed without a rebuild: 3 file(s) aren't where"));

    CdStreamInit(2);
    const int first = CdStreamOpen("MODELS\\PLAYER.IMG", false), image = CdStreamOpen("MODELS\\GTA3.IMG", false);
    CHECK(first == 0 && image == 1 << 24);
    CHECK(Logged("[CdStream] archive[1] is a mod's: modloader/Zeta/gta3.img"));
    CHECK(!strcmp(gCdImageNames[1], "MODELS\\GTA3.IMG"));  // the game's name: 64 bytes, and the streaming list has 40
    CHECK(Stream(first, 1, 1) == 'p');
    for (size_t i = 0; i < files.size(); i++)
        CHECK(Stream(image, files[i].sector, files[i].sectors) == files[i].letter);
    // the game reads the list by the same name, from the same file
    char list[8 + 32] = "";
    FILE *directory = fopen("MODELS\\GTA3.IMG", "rb");
    CHECK(directory && fread(list, 1, sizeof(list), directory) == sizeof(list) && !memcmp(list, head.data(), sizeof(list)));
    if (directory)
        fclose(directory);
    // the inspector's: whose a file is, by its place
    CHECK(PortPcModsFileAt(image | files[4].sector) && !strcmp(PortPcModsFileAt(image | files[4].sector), "Zeta/gta3.img"));
    CHECK(PortPcModsFileAt(first | 1) == NULL);

    // a new game opens them again, in another order
    CdStreamRemoveImages();
    CHECK(CdStreamOpen("MODELS\\GTA3.IMG", false) == 0 && CdStreamOpen("MODELS\\PLAYER.IMG", false) == 1 << 24);
    CHECK(Stream(0, files[4].sector, 2) == 'h' && Stream(1 << 24, 1, 1) == 'p');
    CHECK(PortPcModsFileAt(files[0].sector) != NULL && PortPcModsFileAt(1 << 24 | 1) == NULL);
    CdStreamRemoveImages();

    // the mods off: the game's own again
    PortPcModsLoad(top + "\\nofolder", ".");
    CHECK(CdStreamOpen("MODELS\\GTA3.IMG", false) == 0 && Stream(0, 1, 1) == 'g' && PortPcModsFileAt(1) == NULL);
    CdStreamRemoveImages();
    CdStreamShutdown();
}

int main()
{
    char start[512], name[64];
    CHECK(getcwd(start, sizeof(start)) != NULL);
    snprintf(name, sizeof(name), "\\pc_dev_archives_test_%d", (int)getpid());
    top = std::string(start) + name;
    Folder("");
    CheckList();
    const char *const folders[] = {"\\game", "\\game\\models", "\\sd", "\\sd\\switch", "\\sd\\switch\\CarlNX",
                                   "\\sd\\switch\\CarlNX\\modloader", "\\sd\\switch\\CarlNX\\modloader\\Zeta"};
    for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++)
        Folder(folders[i]);
    Write("\\game\\models\\gta3.img", MakeImg("infernus.dff:3:g infernus.txd:1:g "
                                               "coach.dff:1:g coach.txd:1:g"));
    Write("\\game\\models\\player.img", MakeImg("torso.txd:1:p"));
    CHECK(chdir((top + "\\game").c_str()) == 0);
    PortPcVfsStart(top + "\\sd", CASE_AUDIT_OFF, false);
    PortPcVfsSetGameFolder(top + "\\game");
    CheckStream();
    CHECK(chdir(start) == 0);
    for (size_t i = made.size(); i-- > 0;)
        if (remove(made[i].c_str()) != 0)
            rmdir(made[i].c_str());
    CHECK(_access(top.c_str(), 0) != 0);  // so nothing is left open either
    if (failures) {
        fprintf(stderr, "pc_dev_archives: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_archives: ok\n");
    return 0;
}
