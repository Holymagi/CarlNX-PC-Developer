// CarlNX PC Developer: --inspect-txd's TXD and DFF readers, warnings and log lines (platform/pc_dev/pc_inspect.cpp),
// on files made here.
#include "../platform/platform.h"
#include "../platform/pc_dev/pc_cli.h"
#include "../platform/pc_dev/pc_inspect.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static std::string logged;
static void Log(const char *level, const char *format, va_list args)
{
    char line[1024];
    vsnprintf(line, sizeof(line), format, args);
    logged += std::string(level) + line + "\n";
}
extern "C" void PortSwitchLogInfo(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    Log("I ", format, args);
    va_end(args);
}
extern "C" void PortSwitchLogWarn(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    Log("W ", format, args);
    va_end(args);
}
static bool Has(const char *text) { return logged.find(text) != std::string::npos; }

// a copy whose end is the end of its last page, with no access to the next one: a byte read past it is a crash
extern "C" __declspec(dllimport) void *__stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
static const char *AtTheEdge(const std::string &data, size_t size)
{
    static char *edge;
    const size_t ROOM = 0x10000;
    if (!edge) {
        char *pages = (char *)VirtualAlloc(NULL, ROOM + 0x1000, 0x2000, 1);  // MEM_RESERVE, PAGE_NOACCESS
        edge = (char *)VirtualAlloc(pages, ROOM, 0x1000, 4) + ROOM;          // MEM_COMMIT, PAGE_READWRITE
    }
    CHECK(size <= ROOM);
    memcpy(edge - size, data.data(), size);
    return edge - size;
}

static std::string U32(unsigned n)
{
    const char bytes[4] = {(char)n, (char)(n >> 8), (char)(n >> 16), (char)(n >> 24)};
    return std::string(bytes, 4);
}
static std::string U16(unsigned n) { return U32(n).substr(0, 2); }
static std::string MakeChunk(unsigned type, const std::string &data)
{
    return U32(type) + U32((unsigned)data.size()) + U32(0x1803FFFF) + data;
}
static std::string Texture(const char *name, int width, int height, unsigned raster, unsigned d3dFormat, int depth,
                           const unsigned *levels, int count, unsigned platform = 9, int last = 0)
{
    std::string data = U32(platform) + U32(0x1106) + (std::string(name) + std::string(32, '\0')).substr(0, 32) +
                       std::string(32, '\0') + U32(raster) + U32(d3dFormat) + U16(width) + U16(height);
    data += (char)depth;
    data += (char)count;
    data += (char)4;
    data += (char)last;
    if (raster & 0x2000)
        data += std::string(1024, '\0');
    for (int i = 0; i < count; i++)
        data += U32(levels[i]) + std::string(levels[i], '\x55');
    return MakeChunk(0x15, MakeChunk(1, data) + MakeChunk(3, ""));
}
static std::string Txd(int count, const std::string &textures)
{
    return MakeChunk(0x16, MakeChunk(1, U16(count) + U16(2)) + textures + MakeChunk(3, ""));
}

// pc_mods.cpp's
extern "C" const char *PortPcModsFileAt(unsigned place) { return place >> 24 == 6 ? "Pack/a.txd" : place >> 24 == 7 ? "Pack/a.dff" : NULL; }
extern "C" const char *PortPcModsFileFor(const char *path) { return strcmp(path, "modded.txd") ? NULL : "Pack/m.txd"; }

// a DFF of one geometry, its vertices without positions' values
struct TestMesh
{
    unsigned lowest, highest;
};
static std::string F32(float value)
{
    unsigned bits;
    memcpy(&bits, &value, sizeof(bits));
    return U32(bits);
}
static std::string Geometry(unsigned flags, unsigned vertices, unsigned triangles, const TestMesh *meshes, int count,
                            int bones, float fourthWeight = 0, unsigned heavyVertex = 0)
{
    const int coordinates = flags >> 16 & 0xFF;
    std::string data = U32(flags) + U32(triangles) + U32(vertices) + U32(1);
    data += std::string((size_t)vertices * ((flags & 8 ? 4 : 0) + 8 * coordinates), '\0');
    for (unsigned i = 0; i < triangles; i++)
        data += U16(i % vertices) + U16(0) + U16(i % 2) + U16(1);
    data += std::string(24 + (size_t)vertices * (flags & 16 ? 24 : 12), '\0');
    std::string plugins;
    if (count) {
        std::string split = U32(0) + U32(count) + U32(count * 3);
        for (int i = 0; i < count; i++)
            split += U32(3) + U32(i) + U32(meshes[i].lowest) + U32(meshes[i].highest) + U32(meshes[i].lowest);
        plugins += MakeChunk(0x50E, split);
    }
    if (bones) {
        std::string skin;
        skin += (char)bones;
        skin += (char)2;
        skin += (char)4;
        skin += '\0';
        skin += std::string(2 + 4 * (size_t)vertices, '\0');
        std::string weights;
        for (unsigned i = 0; i < vertices; i++)
            weights += F32(1) + F32(0) + F32(0) + F32(i == heavyVertex ? fourthWeight : 0);
        plugins += MakeChunk(0x116, skin + weights + std::string(bones * 64, '\0'));
    }
    return MakeChunk(0x0F, MakeChunk(1, data) + MakeChunk(8, MakeChunk(1, U32(0))) + MakeChunk(3, plugins));
}
static std::string Dff(int count, const std::string &geometries)
{
    return MakeChunk(0x10, MakeChunk(1, U32(count) + U32(0) + U32(0)) + MakeChunk(0x0E, MakeChunk(1, U32(0))) +
                               MakeChunk(0x1A, MakeChunk(1, U32(count)) + geometries) + MakeChunk(3, ""));
}
static bool Warns(const PortPcModel &model, size_t count, const char *text, unsigned maxBones = 128)
{
    const std::vector<std::string> warnings = PortPcModelWarnings(model, maxBones);
    bool found = !*text;
    for (size_t i = 0; i < warnings.size(); i++)
        found = found || warnings[i].find(text) != std::string::npos;
    return warnings.size() == count && found;
}

static void TestModels()
{
    PortPcModel m;
    std::string error;
    // a skin as the tester's bmost.dff: the same nine meshes, vertices, triangles and bones
    const TestMesh nine[] = {{309, 28902},   {0, 31540},     {1744, 9911},   {10114, 23885}, {14997, 17362},
                             {17031, 17471}, {15201, 17029}, {15140, 17473}, {15385, 15688}};
    const std::string skin = Dff(1, Geometry(0x10036, 31541, 44987, nine, 9, 32, 0.02f));
    CHECK(PortPcParseDff(skin.data(), skin.size(), &m, &error) && error.empty());
    CHECK(m.vertices == 31541 && m.triangles == 44987 && m.bones == 32 && m.meshes == 9);
    CHECK(m.largestUpload == 1261640 && m.totalUpload == 3573960 && m.neededUpload == 1261640);
    CHECK(Warns(m, 3, "31541 vertices and 44987 triangles, a lot for the Switch"));
    CHECK(Warns(m, 3, "a mesh of 1233 KB, over the render queue's 1024 KB"));
    CHECK(Warns(m, 3, "its meshes take 3491 KB where 1233 KB would do"));
    CHECK(Warns(m, 4, "32 bones, over the renderer's 31", 31));

    // a fourth weight that matters is 4 bytes more a vertex, but only among the first vertices the renderer looks at
    const TestMesh half[] = {{0, 99}, {100, 199}};
    std::string model = Dff(1, Geometry(0x10036, 200, 10, half, 2, 32, 0.07f, 99));
    CHECK(PortPcParseDff(model.data(), model.size(), &m, &error) && m.largestUpload == 4400 && m.totalUpload == 8800);
    model = Dff(1, Geometry(0x10036, 200, 10, half, 2, 32, 0.5f, 150));
    CHECK(PortPcParseDff(model.data(), model.size(), &m, &error) && m.largestUpload == 4000 && Warns(m, 0, ""));

    // not skinned: colours and two sets of coordinates; two geometries, an animation ahead, zeros behind
    const std::string plain = Geometry(0x2001C, 100, 50, half, 1, 0);
    model = MakeChunk(0x2B, U32(0)) + Dff(2, plain + plain) + std::string(700, '\0');
    CHECK(PortPcParseDff(model.data(), model.size(), &m, &error) && m.vertices == 200 && m.triangles == 100 && !m.bones &&
          m.meshes == 2 && m.largestUpload == 4400 && m.totalUpload == 8800 && m.neededUpload == 8800);
    // without the meshes' indices, they're the materials' triangles
    model = Dff(1, Geometry(0x10010, 100, 50, NULL, 0, 0));
    CHECK(PortPcParseDff(model.data(), model.size(), &m, &error) && m.meshes == 2 && m.largestUpload == 50 * 32);

    // each limit, and one below it
    memset(&m, 0, sizeof(m));
    m.bones = 32;
    m.vertices = 10000;
    m.triangles = 15000;
    CHECK(Warns(m, 0, ""));
    m.vertices++;
    CHECK(Warns(m, 1, "10001 vertices"));
    m.vertices--;
    m.triangles++;
    CHECK(Warns(m, 1, "15001 triangles"));
    m.bones = 0;
    CHECK(Warns(m, 0, ""));  // a building or a vehicle may have them
    m.largestUpload = 1048576 - 71;
    CHECK(Warns(m, 0, ""));
    m.largestUpload++;
    CHECK(Warns(m, 1, "render queue"));
    m.largestUpload = 1000;
    m.totalUpload = 3000000;
    m.neededUpload = 1500000;
    CHECK(Warns(m, 0, ""));
    m.neededUpload--;
    CHECK(Warns(m, 1, "sort the vertices by material"));
    m.totalUpload = 1048576;
    m.neededUpload = 1000;
    CHECK(Warns(m, 0, ""));
    m.bones = 128;
    m.triangles = 0;
    CHECK(Warns(m, 0, ""));
    m.bones++;
    CHECK(Warns(m, 1, "129 bones, over the renderer's 128"));

    // no reading past the end, wherever it's cut, and nothing believed about sizes
    const TestMesh all[] = {{0, 11}};
    for (int made = 0; made < 2; made++) {
        const std::string small = Dff(1, Geometry(0x1001E, 12, 6, all, made, 4));
        CHECK(PortPcParseDff(small.data(), small.size(), &m, &error));
        for (size_t size = 0; size < small.size(); size++) {
            CHECK(!PortPcParseDff(AtTheEdge(small, size), size, &m, &error) && !error.empty());
        }
        const unsigned lies[] = {0xFFFFFFF0, 0x7FFFFFFF, 0xFFFF, 13, 0};
        for (size_t at = 0; at + 4 <= small.size(); at++)
            for (int i = 0; i < 5; i++) {
                std::string lying = small;
                lying.replace(at, 4, U32(lies[i]));
                PortPcParseDff(AtTheEdge(lying, lying.size()), lying.size(), &m, &error);
            }
    }
    const TestMesh past[] = {{0, 200}};
    model = Dff(1, Geometry(0x10010, 200, 10, past, 1, 0));
    CHECK(!PortPcParseDff(model.data(), model.size(), &m, &error) && error == "its meshes are damaged");
    model = Dff(1, Geometry(0x1010010, 100, 0, NULL, 0, 0));
    CHECK(!PortPcParseDff(model.data(), model.size(), &m, &error) && error.find("PC's format") != std::string::npos);
    model = std::string(2048, '\0');
    CHECK(!PortPcParseDff(model.data(), model.size(), &m, &error) && error == "not a model");

    // the log
    PortPcInspectTxdName(15, "bmost");
    PortPcInspectFirst(15, 1);  // not a mod's
    logged.clear();
    PortPcInspectDff("bmost", "ped", 15, 15, skin.data(), skin.size(), 128);
    CHECK(Has("KB, bmost.txd, 31541 vertices, 44987 triangles, 32 bones, largest mesh 1233 KB\n"));
    CHECK(Has("W [Inspect] bmost.dff: 31541 vertices and 44987 triangles, a lot") && Has("bmost.dff: a mesh of 1233 KB") &&
          Has("W [Inspect] bmost.dff: its meshes take 3491 KB"));
    logged.clear();
    PortPcInspectDff("cut", "ped", 16, 15, skin.data(), 5000, 0);
    CHECK(Has("ID 16, 5 KB, bmost.txd\n") && Has("W [Inspect] cut.dff: not checked, the file is cut short\n"));

    // the model being drawn, for the render queue
    CHECK(!strcmp(PortPcRenderedModel(), ""));
    PortPcRenderingModel(15, 1234);
    CHECK(!strcmp(PortPcRenderedModel(), " (model (no name), ID 15)"));
    PortPcInspectModelName(1234, "bmost");
    CHECK(!strcmp(PortPcRenderedModel(), " (model bmost, ID 15)"));
    PortPcRenderingModel(-1, 0);
    CHECK(!strcmp(PortPcRenderedModel(), ""));
}

int main()
{
    const unsigned DXT1 = 'D' | 'X' << 8 | 'T' << 16 | '1' << 24;
    const unsigned small[] = {8192, 2048}, wide[] = {16}, flat[] = {64 * 64};
    std::vector<PortPcTexture> t;
    std::string error;

    const std::string good = Txd(3, Texture("body", 128, 128, 0x8200, DXT1, 16, small, 2) +
                                        Texture("skin", 300, 2048, 0x500, 21, 32, wide, 1) +
                                        Texture("pal", 64, 64, 0x2500, 0, 8, flat, 1));
    CHECK(PortPcParseTxd(good.data(), good.size(), &t, &error) && error.empty() && t.size() == 3);
    CHECK(t.size() == 3 && t[0].name == "body" && t[0].width == 128 && t[0].height == 128 && t[0].levels == 2 &&
          !strcmp(t[0].format, "DXT1") && t[0].bytes == 10240 && PortPcTextureWarning(t[0]).empty());
    CHECK(t.size() == 3 && !strcmp(t[1].format, "8888") &&
          PortPcTextureWarning(t[1]).find("power of two") != std::string::npos &&
          PortPcTextureWarning(t[1]).find("over 1024") != std::string::npos);
    CHECK(t.size() == 3 && !strcmp(t[2].format, "PAL8") && t[2].bytes == 64 * 64 * 4);
    // the archives' sectors leave zeros after a file
    const std::string padded = good + std::string(500, '\0');
    CHECK(PortPcParseTxd(padded.data(), padded.size(), &t, &error) && t.size() == 3);
    // D3D8's has the DXT number in the last byte
    const std::string d3d8 = Txd(1, Texture("old", 128, 128, 0x8300, 1, 16, small, 2, 8, 3));
    CHECK(PortPcParseTxd(d3d8.data(), d3d8.size(), &t, &error) && t.size() == 1 && !strcmp(t[0].format, "DXT3"));
    const std::string largest = Txd(1, Texture("max", 1024, 1024, 0x8200, DXT1, 16, small, 1));
    CHECK(PortPcParseTxd(largest.data(), largest.size(), &t, &error) && PortPcTextureWarning(t[0]).empty());

    // no reading past the end, wherever it's cut
    for (size_t size = 0; size < good.size(); size++) {
        CHECK(!PortPcParseTxd(AtTheEdge(good, size), size, &t, &error) && !error.empty());
    }
    std::string lying = good;
    lying.replace(4, 4, U32(0xFFFFFFF0));
    CHECK(!PortPcParseTxd(lying.data(), lying.size(), &t, &error));
    std::string level = Txd(1, Texture("body", 128, 128, 0x8200, DXT1, 16, small, 1));
    level.replace(12 + 12 + 4 + 12 + 12 + 88, 4, U32(0xFFFFFFFF));
    CHECK(!PortPcParseTxd(level.data(), level.size(), &t, &error) && error == "body is cut short");
    const std::string ps2 = Txd(1, Texture("ps2", 64, 64, 0x500, 0, 32, wide, 1, 0x00325350));
    CHECK(!PortPcParseTxd(ps2.data(), ps2.size(), &t, &error) && error.find("PC's format") != std::string::npos);
    const std::string empty = Txd(0, "");
    CHECK(PortPcParseTxd(empty.data(), empty.size(), &t, &error) && t.empty());

    const std::string car = Dff(1, Geometry(0x10010, 12, 6, NULL, 0, 0));
    // the log
    CHECK(!PortPcInspectEnabled());
    PortPcInspectModelName(98, "off");
    CHECK(!strcmp(PortPcInspectGetModelName(98), "off"));  // kept without the option: the render queue names it
    PortPcInspectTxdName(7, "off");
    gPcOptions.inspectTxd = true;
    CHECK(PortPcInspectEnabled());
    CHECK(PortPcInspectFirst(20007, 5) && !PortPcInspectFirst(20007, 5) && PortPcInspectFirst(20007, 6) &&
          PortPcInspectFirst(20008, 5));
    PortPcInspectTxd(7, NULL, 0, empty.data(), empty.size());
    CHECK(logged == "I [Inspect] TXD slot 7: 0 texture(s), 0 KB\n");
    logged.clear();
    PortPcInspectTxdName(3, "*");
    PortPcInspectTxd(3, NULL, 0, empty.data(), empty.size());
    CHECK(logged == "I [Inspect] CJ's clothes, TXD slot 3: 0 texture(s), 0 KB\n");
    logged.clear();
    PortPcInspectTxdName(7, "infernus");
    PortPcInspectTxd(7, "vehicle infernus (ID 411)", 1, good.data(), good.size());
    CHECK(Has("I [Inspect] infernus.txd: 3 texture(s), 27 KB, vehicle infernus (ID 411)\n"));
    CHECK(Has("I [Inspect]   body 128x128 DXT1, 2 level(s), 10 KB\n"));
    CHECK(Has("W [Inspect] infernus.txd: skin is 300x2048 8888, 1 KB: its size isn't a power of two; over 1024"));
    logged.clear();
    PortPcInspectTxdFile("MODELS\\HUD.TXD", good.data(), 100);
    CHECK(Has("W [Inspect] MODELS\\HUD.TXD: the file is cut short\n") && !Has("body"));
    logged.clear();
    PortPcInspectModelName(99, "infernus");
    CHECK(!strcmp(PortPcInspectGetModelName(99), "infernus") && !strcmp(PortPcInspectGetModelName(97), "(no name)"));
    PortPcInspectDff("infernus", "vehicle", 411, 7, car.data(), car.size(), 128);
    CHECK(logged == "I [Inspect] DFF infernus.dff: vehicle, ID 411, 1 KB, infernus.txd, 12 vertices, 6 triangles, largest mesh 1 KB\n");
    // the modloader folder's, in the archives' place and in the game's folder
    logged.clear();
    CHECK(PortPcInspectFirst(20007, 0x6000005));
    PortPcInspectTxd(7, NULL, 0, empty.data(), empty.size());
    CHECK(logged == "I [Inspect] infernus.txd: 0 texture(s), 0 KB, from modloader/Pack/a.txd\n");
    CHECK(PortPcInspectFirst(411, 0x7000007));
    PortPcInspectDff("infernus", "vehicle", 411, 7, car.data(), car.size(), 128);
    PortPcInspectTxdFile("modded.txd", empty.data(), empty.size());
    CHECK(Has("ID 411, 1 KB, infernus.txd, 12 vertices, 6 triangles, largest mesh 1 KB, from modloader/Pack/a.dff\n") && Has("modded.txd: 0 texture(s), 0 KB, from modloader/Pack/m.txd\n"));
    TestModels();
    PortPcInspectStorySlot(273, "newped");
    CHECK(Has("W [Inspect] Model newped uses ID 273."));

    if (failures) {
        fprintf(stderr, "pc_dev_inspect: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_inspect: ok\n");
    return 0;
}
