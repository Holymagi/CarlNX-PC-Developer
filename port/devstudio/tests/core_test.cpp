// CarlNX Dev Studio without its window: the settings, the command line as the engine's own parser takes it, the log and
// its filter, the scans, the .nro header, and the game as a process that ends in every way (fake_game.cpp).
#include "../src/studio_command.h"
#include "../src/studio_files.h"
#include "../src/studio_log.h"
#include "../src/studio_nro.h"
#include "../src/studio_process.h"
#include "../src/studio_scan.h"
#include "../src/studio_settings.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>

using namespace studio;

static int failures;
#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static std::string root;  // a folder of this run's own, in the build folder

static void Put(const std::string &path, const std::string &data)
{
    std::string error;
    const std::string full = Join(root, path);
    MakeFolders(FromPath(ToPath(full).parent_path()), &error);
    CHECK(WriteWholeFile(full, data, &error));
}

static void TestSettings()
{
    const std::string base = "C:\\Tools\\CarlNX";
    const Settings first = ParseSettings("", base);
    CHECK(!first.setupDone && first.profile == Profile::Handheld && first.fpsLimit == 60 && first.streamingMb == 128 &&
          first.widescreen && !first.fullScreen && first.debugMenu && !first.inspectTxd && first.caseAudit == CaseAudit::On &&
          !first.caseStrict && first.mods && first.extraOptions.empty());

    Settings s;
    s.setupDone = true;
    s.gameDir = "D:\\Games\\GTA é = 1";
    s.virtualSd = "C:\\Tools\\CarlNX\\virtual_sd";
    s.profile = Profile::Docked;
    s.fpsLimit = 30;
    s.streamingMb = 64;
    s.widescreen = s.debugMenu = s.mods = false;
    s.inspectTxd = s.caseStrict = s.fullScreen = true;
    s.caseAudit = CaseAudit::Full;
    s.extraOptions = "--new-one=\"a b\"";
    s.unknown.emplace_back("FromTheFuture", "7");
    const std::string text = FormatSettings(s, base);
    CHECK(text.find("VirtualSD=virtual_sd\r\n") != std::string::npos);
    const Settings t = ParseSettings(text, base);
    CHECK(FormatSettings(t, base) == text && t.gameDir == s.gameDir && t.virtualSd == s.virtualSd && t.fullScreen);
    CHECK(!ParseSettings("Fullscreen=yes\n", base).fullScreen);
    // the portable folder moved
    CHECK(ParseSettings(text, "E:\\Else").virtualSd == "E:\\Else\\virtual_sd");
    // wrong values leave the defaults
    const Settings bad = ParseSettings("\xEF\xBB\xBFStreamingMB=9999\nFpsLimit=x\nWidescreen=yes\nCaseAudit=?\nMods=\n"
                                       "junk\n;GameDir=C:\\x\nWindowWidth=5", base);
    CHECK(bad.streamingMb == 128 && bad.fpsLimit == 60 && bad.widescreen && bad.caseAudit == CaseAudit::On && bad.mods &&
          bad.gameDir.empty() && bad.windowWidth == Settings().windowWidth);

    std::string error;
    const std::string file = Join(root, "s\\CarlNXDevStudio.ini");
    Settings loaded;
    CHECK(!LoadSettings(file, base, &loaded) && !SaveSettings(file, base, s, &error) && !error.empty());
    CHECK(MakeFolders(Join(root, "s"), &error) && SaveSettings(file, base, s, &error) &&
          SaveSettings(file, base, s, &error) && LoadSettings(file, base, &loaded) && loaded.streamingMb == 64);
    CHECK(!IsFile(file + ".tmp"));
}

static void TestPaths()
{
    CHECK(AbsolutePath("virtual_sd\\", "C:\\a") == "C:\\a\\virtual_sd" && AbsolutePath("D:/x/./y/../z/", "C:\\a") == "D:\\x\\z");
    CHECK(AbsolutePath("D:\\", "C:\\a") == "D:\\");
    CHECK(RelativeInside("C:\\a\\b", "C:\\a") == "b" && RelativeInside("C:\\ab", "C:\\a") == "C:\\ab" &&
          RelativeInside("D:\\a", "C:\\a") == "D:\\a" && RelativeInside("C:\\a", "C:\\a") == "C:\\a");
    CHECK(FileType("a.b/C.TXD") == "txd" && FileType("a.b/c").empty() && FileType("none").empty());
    std::string out, error;
    CHECK(PathForGame("C:\\Windows", "", &out, &error) && out == "C:\\Windows");
    const std::string longName(70, 'x');
    CHECK(!PathForGame("Q:\\" + longName, "switch\\CarlNX\\user", &out, &error) && error.find("too long") != std::string::npos);
    CHECK(!PathForGame("Q:\\\xE6\xB8\xB8\xE6\x88\x8F", "", &out, &error) && error.find("code page") != std::string::npos);
}

static void TestLog()
{
    std::string tag;
    CHECK(ParseLine("[00:00.023] [WARN] [Mods] x", &tag) == Level::Warn && tag == "Mods");
    CHECK(ParseLine("[ERROR] carlnx_dev: x", &tag) == Level::Error && tag.empty());
    CHECK(ParseLine("[00:15.1] [FATAL]   carlnx_dev.exe+0x1", &tag) == Level::Fatal && tag.empty());
    CHECK(ParseLine("[00:15.1] [INFO] [a b] x", &tag) == Level::Info && tag.empty());
    CHECK(ParseLine("plain", &tag) == Level::Other && ParseLine("[", &tag) == Level::Other &&
          ParseLine("[x] [y] z", &tag) == Level::Other && ParseLine("", &tag) == Level::Other);

    Log log(10);
    const std::string text = "[00:00.0] [INFO] [Mods] one\r\n[00:00.0] [WARN] [VirtualFS] Two\n\nplain\n";
    for (const char c : text)
        log.Add(&c, 1);
    CHECK(log.GetLines().size() == 3 && log.GetLines()[0].text == "[00:00.0] [INFO] [Mods] one" &&
          log.GetCount(Level::Warn) == 1 && log.GetCount(Level::Other) == 1 && log.GetTags().size() == 2);
    LogFilter all, some;
    CHECK(log.GetVisible(all).size() == 3);
    some.tags.push_back("VirtualFS");
    CHECK(log.GetVisible(some) == std::vector<unsigned>{1});
    some.tags.clear();
    some.search = "TWO";
    CHECK(log.GetVisible(some) == std::vector<unsigned>{1} && log.GetText(log.GetVisible(some)) == log.GetLines()[1].text + "\r\n");
    some = LogFilter();
    some.levels[(int)Level::Info] = false;
    CHECK((log.GetVisible(some) == std::vector<unsigned>{1, 2}));
    // more come, and the oldest go: the kept filter and a new one agree
    for (int i = 0; i < 25; i++) {
        const std::string line = std::string(i % 3 ? "[1] [INFO] " : "[1] [ERROR] ") + std::to_string(i) + "\n";
        log.Add(line.data(), line.size());
        const std::vector<unsigned> kept = log.GetVisible(some);
        Log fresh(10);
        for (const LogLine &from : log.GetLines())
            fresh.Add((from.text + "\n").c_str(), from.text.size() + 1);
        CHECK(kept == fresh.GetVisible(some));
    }
    CHECK(log.GetLines().size() == 10 && log.GetForgotten() == 18 && log.GetLines().back().text == "[1] [ERROR] 24");
    log.Add("cut", 3);
    log.Finish();
    CHECK(log.GetLines().back().text == "cut");
    const std::string endless(100000, 'x');
    log.Add(endless.data(), endless.size());
    log.Finish();
    log.Clear();
    CHECK(log.GetVisible(some).empty() && log.GetLines().empty() && log.GetForgotten() == 0);

    log.AddOwn(Level::Info, "hello");
    CHECK(DescribeEnd(log, 0, false, false).kind == EndKind::Clean && DescribeEnd(log, 0, true, false).kind == EndKind::Closed);
    CHECK(DescribeEnd(log, 1, true, true).kind == EndKind::Stopped && DescribeEnd(log, 7, false, false).kind == EndKind::Failed);
    log.Add("[1] [FATAL] [Renderer] x\n", 25);
    CHECK(DescribeEnd(log, 1, false, false).kind == EndKind::NotStarted && DescribeEnd(log, 3, false, false).kind == EndKind::Crashed);
    CHECK(DescribeEnd(log, 0xC00000FD, false, false).detail.find("0xC00000FD (stack overflow)") != std::string::npos);
}

static void TestScan()
{
    CHECK(!CheckGame("").chosen && !CheckGame(Join(root, "none")).IsReady() && CheckGame(Join(root, "none")).chosen);
    Put("game\\models\\gta3.img", "x");
    GameCheck check = CheckGame(Join(root, "game"));
    CHECK(check.folder && !check.IsReady() && check.missing.size() == 15);
    for (const std::string &name : std::vector<std::string>(check.missing))
        Put(name == "audio/SFX" || name == "audio/streams" ? "game\\" + name + "\\x" : "game\\" + name, "x");
    check = CheckGame(Join(root, "game"));
    CHECK(check.IsReady() && check.warnings.size() == 1);  // no exe
    Put("game\\gta_sa.exe", std::string(14383616, '\0'));
    CHECK(CheckGame(Join(root, "game")).warnings.empty());
    Put("game\\gta_sa.exe", "x");
    Put("game\\cleo.asi", "x");
    Put("game\\modloader\\x", "x");
    check = CheckGame(Join(root, "game"));
    CHECK(check.IsReady() && check.warnings.size() == 2 && check.warnings[1].find("cleo.asi, modloader") != std::string::npos);
    Put("game\\data\\gta.dat", "");
    CHECK(!CheckGame(Join(root, "game")).IsReady());

    const std::string sd = Join(root, "sd"), modloader = "sd\\switch\\CarlNX\\modloader\\";
    CHECK(ScanSd(sd).mods.empty() && ScanSd("").mods.empty());
    Put(modloader + "Pack\\models\\a.TXD", std::string((8 << 20) + 1, 't'));
    Put(modloader + "Pack\\b.dff", "12");
    Put(modloader + "Pack\\c.dff", "3");
    Put(modloader + "Pack\\old.asi", "x");
    Put(modloader + "Pack\\s.cs", "x");
    Put(modloader + "Pack\\readme.txt", "x");
    Put(modloader + "Pack\\.off\\d.dff", "x");
    Put(modloader + ".Quiet\\e.gxt", "x");
    Put(modloader + "alone.txd", "x");
    Put("sd\\switch\\CarlNX\\cleo\\run.cs", "abc");
    Put("sd\\switch\\CarlNX\\cleo\\no.asi", "abc");
    Put("sd\\switch\\CarlNX\\cleo\\run.ini", "abc");
    Put("sd\\switch\\CarlNX\\user\\GTASAsf8.b", "s");
    SdScan scan = ScanSd(sd);
    CHECK(scan.mods.size() == 2 && scan.CountOn() == 1 && scan.looseFiles == 1 && scan.CountScripts() == 1 &&
          scan.scripts.size() == 2 && scan.saves.size() == 1);
    const Mod quiet = scan.mods[0], pack = scan.mods[1];
    CHECK(!quiet.on && quiet.name == "Quiet" && quiet.folder == ".Quiet" && DescribeTypes(quiet) == "1 .gxt");
    CHECK(pack.on && pack.files == 3 && pack.asi == 1 && pack.scripts == 1 && pack.others == 1 && pack.heavy.size() == 1 &&
          pack.heavy[0] == "models/a.TXD (8.0 MB)" && DescribeTypes(pack) == "1 .txd, 2 .dff");
    std::string folder, error;
    CHECK(SetModOn(sd, pack, false, &folder, &error) && folder == ".Pack" && ScanSd(sd).CountOn() == 0);
    CHECK(SetModOn(sd, quiet, true, &folder, &error) && folder == "Quiet" && ScanSd(sd).CountOn() == 1);
    // one that is there twice is left alone
    Put(modloader + "Pack\\new.txd", "x");
    scan = ScanSd(sd);
    CHECK(scan.mods.size() == 3 && !SetModOn(sd, scan.mods[0], true, &folder, &error) && folder == ".Pack" &&
          IsFile(Join(root, modloader + ".Pack\\b.dff")) && IsFile(Join(root, modloader + "Pack\\new.txd")));
}

// an archive with files of these sizes, in sectors; its data is all zeros
static std::string ImgOf(const std::vector<std::pair<std::string, unsigned>> &files)
{
    std::string head = "VER2";
    const auto number = [&head](unsigned value, int bytes) {
        for (int i = 0; i < bytes; i++)
            head += (char)(value >> i * 8 & 0xff);
    };
    number((unsigned)files.size(), 4);
    unsigned sector = 1;
    for (const auto &file : files) {
        number(sector, 4);
        number(file.second, 4);
        head += (file.first + std::string(24, '\0')).substr(0, 24);
        sector += file.second;
    }
    head.resize(sector * 2048);
    return head;
}

static void TestArchives()
{
    const std::string sd = Join(root, "imgs"), modloader = "imgs\\switch\\CarlNX\\modloader\\";
    Put(modloader + "Alpha\\gta3.img", ImgOf({{"a.dff", 1}}));
    Put(modloader + "Alpha\\anim.img", "x");
    Put(modloader + "Alpha\\custom.img", ImgOf({{"a.dff", 1}}));
    Put(modloader + "Alpha\\player.img\\torso.txd", "a folder, not an archive");
    Put(modloader + "Broken\\gta3.img", "VER2" + std::string("\5\0\0\0", 4) + std::string(100, 'x'));
    Put(modloader + "Zeta\\models\\GTA3.IMG", ImgOf({{"a.dff", 1}, {"big.txd", 4097}, {"c.col", 0}}));
    Put(modloader + ".Zzz\\gta3.img", ImgOf({{"a.dff", 1}}));
    SdScan scan = ScanSd(sd);
    CHECK(scan.mods.size() == 4 && scan.mods[0].folder == ".Zzz" && scan.mods[3].name == "Zeta");
    const Mod &off = scan.mods[0], &alpha = scan.mods[1], &broken = scan.mods[2], &zeta = scan.mods[3];
    CHECK(off.archives.size() == 1 && off.archives[0].why.empty() && off.archives[0].files == 1);
    CHECK(DescribeTypes(alpha) == "1 .txd, 3 .img" && alpha.archives.size() == 3 && alpha.heavy.empty());
    CHECK(alpha.archives[0].name == "anim.img" && alpha.archives[0].why == "the game never reads this one");
    CHECK(alpha.archives[1].name == "custom.img" && alpha.archives[1].why == "the game has no archive of this name");
    CHECK(alpha.archives[2].name == "gta3.img" && alpha.archives[2].why == "Zeta has one too, and the last mod's is used");
    CHECK(broken.archives.size() == 1 && broken.archives[0].why.find("cut short or damaged") != std::string::npos);
    // the archive itself is over 8 MB, and only the file in it is named
    CHECK(zeta.archives.size() == 1 && zeta.archives[0].shown == "models/GTA3.IMG" && zeta.archives[0].why.empty() &&
          zeta.archives[0].files == 3 && zeta.archives[0].moved == 0 && zeta.bytes > (8u << 20));
    CHECK(zeta.heavy.size() == 1 && zeta.heavy[0] == "models/GTA3.IMG: big.txd (8.0 MB)");

    // an editor can save it, rename it and delete it, and a scan leaves nothing open
    const std::string path = Join(root, modloader + "Zeta\\models\\GTA3.IMG");
    std::string error;
    FILE *const file = OpenToRead(path, &error);
    CHECK(file && error.empty());
    std::error_code code;
    std::filesystem::rename(ToPath(path), ToPath(path + ".old"), code);
    CHECK(!code);
    if (file)
        fclose(file);
    CHECK(std::filesystem::remove(ToPath(path + ".old"), code) && !code);
    CHECK(!OpenToRead(path, &error) && !error.empty());
    scan = ScanSd(sd);
    CHECK(scan.mods[1].archives[2].why.empty());  // Alpha's is the last one now
    // changed without a rebuild: the list's second file is before its first
    const std::string two = ImgOf({{"a.txd", 1}, {"a.dff", 1}});
    Put(modloader + "Alpha\\gta3.img", two.substr(0, 8) + two.substr(40, 32) + two.substr(8, 32) + two.substr(72));
    scan = ScanSd(sd);
    CHECK(scan.mods[1].archives[2].why.empty() && scan.mods[1].archives[2].files == 2 &&
          scan.mods[1].archives[2].moved == 1);
    std::filesystem::remove_all(ToPath(sd), code);
    CHECK(!code);
}

static void TestNro()
{
    CHECK(Sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Sha256(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(PlainVersion("v0.8.1 BETA") == "0.8.1" && PlainVersion("0.8.1.0") == "0.8.1" && PlainVersion("x").empty());

    // a header alone, with no code in it
    std::string nro(0x100, '\0'), assets(0x38, '\0'), nacp(0x4000, '\0');
    nro.replace(0x10, 4, "NRO0");
    nro[0x19] = 1;  // 0x100 bytes
    assets.replace(0, 4, "ASET");
    assets[0x18] = 0x38;
    assets[0x21] = 0x40;  // 0x4000 bytes
    nacp.replace(0, 6, "CarlNX");
    nacp.replace(0x200, 8, "Holymagi");
    nacp.replace(0x3060, 5, "0.8.1");
    Put("good.nro", nro + assets + nacp);
    Put("bare.nro", nro);
    Put("cut.nro", nro + assets + nacp.substr(0, 100));
    Put("not.nro", "MZ");
    const NroInfo info = ReadNro(Join(root, "good.nro"));
    CHECK(info.good && info.name == "CarlNX" && info.author == "Holymagi" && info.version == "0.8.1" &&
          info.sha256 == Sha256(nro + assets + nacp));
    CHECK(!ReadNro(Join(root, "none.nro")).found);
    for (const char *const name : {"bare.nro", "cut.nro", "not.nro"})
        CHECK(ReadNro(Join(root, name)).found && !ReadNro(Join(root, name)).good && !ReadNro(Join(root, name)).error.empty());
    const std::string sd = Join(root, "nro_sd");
    NroInfo imported;
    std::string error;
    CHECK(!ImportNro(Join(root, "not.nro"), sd, &imported, &error) && !IsFile(NroPath(sd)));
    CHECK(ImportNro(Join(root, "good.nro"), sd, &imported, &error) && ReadNro(NroPath(sd)).sha256 == info.sha256);
    CHECK(!ImportNro(Join(root, "cut.nro"), sd, &imported, &error) && ReadNro(NroPath(sd)).good);  // kept
}

static void TestVersions()
{
    // the .nro is compared with the engine's, whatever PC Developer's own is
    const ExeVersions now = GetExeVersions(Join(GetExeFolder(), "devstudio_fake_game.exe"));
    CHECK(now.pc == "2.3.4" && now.engine == "1.0.1");
    const ExeVersions old = GetExeVersions(Join(GetExeFolder(), "devstudio_core_test.exe"));
    CHECK(old.pc.empty() && old.engine == "0.8.1");
    const ExeVersions none = GetExeVersions(Join(GetExeFolder(), "none.exe"));
    CHECK(none.pc.empty() && none.engine.empty());
}

struct Run
{
    std::mutex mutex;
    std::condition_variable wake;
    std::string bytes;
    bool ended = false;
    unsigned code = 0;
    GameProcess game;

    bool Start(const Settings &s, const std::string &gameDir = "C:\\My Games\\GTA\\", const std::string &sd = "D:\\sd")
    {
        std::string error;
        GameProcess::Events events;
        events.output = [this](const char *data, size_t size) {
            std::lock_guard<std::mutex> lock(mutex);
            bytes.append(data, size);
            wake.notify_all();
        };
        events.ended = [this](unsigned with) {
            std::lock_guard<std::mutex> lock(mutex);
            code = with;
            ended = true;
            wake.notify_all();
        };
        const bool started = game.Start(Join(GetExeFolder(), "devstudio_fake_game.exe"), BuildArguments(s, gameDir, sd),
                                        root, events, &error);
        if (!started)
            fprintf(stderr, "%s\n", error.c_str());
        return started;
    }
    bool WaitFor(const char *text)
    {
        std::unique_lock<std::mutex> lock(mutex);
        return wake.wait_for(lock, std::chrono::seconds(20), [&] { return bytes.find(text) != std::string::npos; });
    }
    bool WaitForEnd()
    {
        std::unique_lock<std::mutex> lock(mutex);
        return wake.wait_for(lock, std::chrono::seconds(20), [&] { return ended; });
    }
    bool Has(const std::string &text) { return bytes.find(text) != std::string::npos; }
    SessionEnd End(Log *log, bool asked = false, bool killed = false)
    {
        CHECK(WaitForEnd() && !game.IsRunning());
        log->Add(bytes.data(), bytes.size());
        log->Finish();
        return DescribeEnd(*log, code, asked, killed);
    }
};

static Settings Fake(const std::string &mode)
{
    Settings s;
    s.extraOptions = "--fake=" + mode;
    return s;
}

static void TestProcess()
{
    CHECK((SplitOptions(" --a  \"b c\" --d=\"e f\"g \"\" ") == std::vector<std::string>{"--a", "b c", "--d=e fg", ""}));
    CHECK(SplitOptions("  ").empty() && SplitOptions("\"open").size() == 1);
    {
        // the first run's options, as the engine takes them; a folder with spaces and a backslash at its end
        Run run;
        Log log;
        CHECK(run.Start(Settings()) && run.End(&log).kind == EndKind::Clean);
        CHECK(run.Has("game=C:\\My Games\\GTA\\|sd=D:\\sd|profile=1|fps=60|mb=128|wide=1|debug=1|inspect=0|audit=1|strict=0|"
                      "nomods=0|full=0|stdout=1|unknown=\n"));
        CHECK(run.Has("cwd=" + root + " console=0"));
    }
    {
        // every one the other way, and a newer engine's options with quotes and backslashes
        Settings s;
        s.profile = Profile::Docked;
        s.fpsLimit = 30;
        s.streamingMb = 256;
        s.widescreen = s.debugMenu = s.mods = false;
        s.inspectTxd = s.caseStrict = s.fullScreen = true;
        s.caseAudit = CaseAudit::Full;
        s.extraOptions = "--new=\"a\\b c\\\" plain";
        Run run;
        Log log;
        CHECK(run.Start(s, "C:\\A\"B\\\\\"C") && run.End(&log).kind == EndKind::Clean);
        CHECK(run.Has("game=C:\\A\"B\\\\\"C|sd=D:\\sd|profile=2|fps=30|mb=256|wide=0|debug=0|inspect=1|audit=2|strict=1|nomods=1|"
                      "full=1|stdout=1|unknown=--new\n"));
        CHECK(run.Has("left=--new=a\\b c\\\n") && run.Has("left=plain\n"));
        s.caseAudit = CaseAudit::Off;
        s.caseStrict = false;
        Run off;
        Log offLog;
        CHECK(off.Start(s) && off.End(&offLog).kind == EndKind::Clean && off.Has("audit=0|strict=0"));
    }
    {
        Run run;
        Log log;
        Settings s;
        s.streamingMb = 7;
        CHECK(run.Start(s));
        const SessionEnd end = run.End(&log);
        CHECK(end.kind == EndKind::BadOptions && end.IsBad() && end.GetText().find("50 to 256, not '7'") != std::string::npos);
    }
    {
        Run run;
        Log log;
        CHECK(run.Start(Fake("nostart")) && run.End(&log).kind == EndKind::NotStarted && log.GetCount(Level::Error) == 1);
    }
    {
        Run run;
        Log log;
        CHECK(run.Start(Fake("crash")));
        const SessionEnd end = run.End(&log);
        CHECK(end.kind == EndKind::Crashed && end.code == 0xC0000005u && end.report.size() == 2 &&
              end.before.back().find("Pack/taxi.dff") != std::string::npos);
        const std::string text = end.GetText();
        CHECK(text.find("access violation") != std::string::npos && text.find("carlnx_dev.exe+0x20bb") != std::string::npos);
    }
    {
        // no line of 300000 is lost, and only the newest are kept
        Run run;
        Log log;
        CHECK(run.Start(Fake("flood")) && run.End(&log).kind == EndKind::Clean);
        CHECK(log.GetCount(Level::Info) + log.GetCount(Level::Warn) == 300003 && log.GetCount(Level::Warn) == 3000 &&
              log.GetLines().size() == 200000 && log.GetForgotten() == 100003 &&
              log.GetLines().back().text.find("line 299999 ") != std::string::npos);
    }
    {
        Run run;
        Log log;
        CHECK(run.Start(Fake("cut")));
        const SessionEnd end = run.End(&log);
        CHECK(end.kind == EndKind::Failed && end.code == 7 && log.GetLines().back().text.find("no end") != std::string::npos);
    }
    {
        // the window's X, then the hard way
        Run run;
        Log log;
        CHECK(run.Start(Fake("window")) && run.WaitFor("[State] window") && run.game.IsRunning() && run.game.AskToClose());
        CHECK(run.End(&log, true).kind == EndKind::Closed && run.Has("closed cleanly") && !run.game.AskToClose());
        Run stuck;
        Log stuckLog;
        std::string error;
        CHECK(stuck.Start(Fake("wait")) && stuck.WaitFor("console=0") && !stuck.game.AskToClose());
        CHECK(!stuck.game.Start("x", {}, root, GameProcess::Events(), &error) && error.find("already") != std::string::npos);
        stuck.game.Kill();
        CHECK(stuck.End(&stuckLog, true, true).kind == EndKind::Stopped);
    }
    std::string error;
    GameProcess none;
    CHECK(!none.Start(Join(root, "none.exe"), {}, root, GameProcess::Events(), &error) && !error.empty() && !none.IsRunning());
}

int main()
{
    root = Join(GetExeFolder(), "devstudio_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::string error;
    CHECK(MakeFolders(root, &error));
    TestSettings();
    TestPaths();
    TestLog();
    TestScan();
    TestArchives();
    TestNro();
    TestVersions();
    TestProcess();
    std::error_code code;
    std::filesystem::remove_all(ToPath(root), code);  // this run's own
    if (failures) {
        fprintf(stderr, "devstudio_core: %d failed\n", failures);
        return 1;
    }
    printf("devstudio_core: ok\n");
    return 0;
}
