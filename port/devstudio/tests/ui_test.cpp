// CarlNX Dev Studio's pages without a window: drawn off screen by SDL's software renderer, clicked by their labels, with
// fake_game.cpp as the game. `devstudio_ui_test <folder>` also saves a picture of each page there.
#include "../src/studio_files.h"
#include "../src/ui_views.h"

#include "backends/imgui_impl_sdlrenderer3.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <thread>

using namespace studio;

static int failures;
#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static std::string root, pictures;
static SDL_Surface *surface;
static SDL_Renderer *renderer;
static ui::Views *views;
static std::string clipboard;
static std::map<std::string, ImVec2> spots;

static void Put(const std::string &path, const std::string &data)
{
    std::string error;
    const std::string full = Join(root, path);
    MakeFolders(FromPath(ToPath(full).parent_path()), &error);
    CHECK(WriteWholeFile(full, data, &error));
}

// painted only for the pictures: that takes most of the time
static void Frame(int count = 1, bool paint = false)
{
    for (; count > 0; count--) {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui::GetIO().DeltaTime = 1.0f / 60;
        ImGui::NewFrame();
        spots.clear();
        views->Draw(ImGui::GetIO().DisplaySize);
        ImGui::Render();
        if (!paint)
            continue;
        SDL_SetRenderDrawColor(renderer, 14, 17, 19, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }
}

static void Picture(const char *name)
{
    ImGui::GetIO().AddMousePosEvent(-1, -1);
    Frame(3);
    Frame(1, true);
    if (!pictures.empty())
        CHECK(SDL_SavePNG(surface, Join(pictures, std::string(name) + ".png").c_str()));
}

static bool Click(const std::string &label)
{
    const auto found = spots.find(label);
    if (found == spots.end()) {
        fprintf(stderr, "no \"%s\" to click\n", label.c_str());
        failures++;
        return false;
    }
    ImGuiIO &io = ImGui::GetIO();
    const ImVec2 at = found->second;
    io.AddMousePosEvent(at.x, at.y);
    Frame(2);
    io.AddMouseButtonEvent(0, true);
    Frame();
    io.AddMouseButtonEvent(0, false);
    Frame(2);
    return true;
}

static void Type(const char *text)
{
    ImGuiIO &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiKey_A, true);
    Frame();
    io.AddKeyEvent(ImGuiKey_A, false);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    Frame();
    if (*text)
        io.AddInputCharactersUTF8(text);
    else
        io.AddKeyEvent(ImGuiKey_Delete, true);
    Frame();
    io.AddKeyEvent(ImGuiKey_Delete, false);
    io.AddKeyEvent(ImGuiKey_Enter, true);
    Frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    Frame(2);
}

static bool Until(const std::function<bool()> &done)
{
    for (int i = 0; i < 1000 && !done(); i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        views->app.Pump();
    }
    Frame(2);
    return done();
}

static void MakeFiles()
{
    Put("Game\\gta_sa.exe", "x");
    for (const std::string &file : CheckGame(Join(root, "Game")).missing)
        Put("Game\\" + file, "x");
    // the exe has v1.0's size
    std::filesystem::resize_file(ToPath(Join(root, "Game\\gta_sa.exe")), 14383616);
    const std::string sd = "virtual_sd\\switch\\CarlNX\\";
    Put(sd + "modloader\\CJ Grove Skin\\player.txd", std::string(4096, 'x'));
    Put(sd + "modloader\\CJ Grove Skin\\torso.dff", std::string(90000, 'x'));
    Put(sd + "modloader\\Neon Infernus\\infernus.dff", std::string(300000, 'x'));
    Put(sd + "modloader\\Neon Infernus\\infernus.txd", std::string(9 << 20, 'x'));
    Put(sd + "modloader\\.Old Taxi\\taxi.dff", "x");
    Put(sd + "modloader\\Mixed\\menu.asi", "x");
    Put(sd + "modloader\\Mixed\\ped.ifp", "x");
    // whole archives: one with a file of one sector in it, and one that isn't an archive
    const std::string one = "VER2" + std::string("\1\0\0\0\1\0\0\0\1\0\0\0", 12) + "bmost.dff";
    Put(sd + "modloader\\New Peds\\models\\gta3.img", one + std::string(4096 - one.size(), '\0'));
    Put(sd + "modloader\\Old Clothes\\player.img", std::string(4096, 'x'));
    Put(sd + "cleo\\hello.cs", "x");
    Put(sd + "cleo\\skygfx.asi", "x");
    Put(sd + "user\\GTASAsf1.b", "x");
}

static void TestSetup(App &app)
{
    CHECK(app.setup);
    Frame(3);
    Picture("setup_empty");
    Click("Continue to Dashboard");
    CHECK(app.setup);  // not without the game
    Click("##game");
    Type(Join(root, "Nowhere").c_str());
    CHECK(app.game.chosen && !app.game.folder);
    Click("##game");
    Type(root.c_str());
    CHECK(app.game.folder && !app.game.IsReady());
    Picture("setup_incomplete");
    views->Picked(ui::Pick::GameDir, Join(root, "Game"));
    Picture("setup_ready");
    CHECK(app.game.IsReady() && app.WhyNotLaunch().empty());
    CHECK(app.settings.virtualSd == Join(root, "virtual_sd"));
    Click("Continue to Dashboard");
    CHECK(!app.setup && app.settings.setupDone && app.tab == Tab::Dashboard);
}

static void TestDashboard(App &app)
{
    Picture("dashboard");
    Settings &s = app.settings;
    CHECK(s.debugMenu && s.widescreen && !s.inspectTxd && s.mods);
    Click("Debug Menu");
    Click("Widescreen 16:9");
    Click("Skin & TXD Inspector");
    Click("Mods & Scripts");
    CHECK(!s.debugMenu && !s.widescreen && s.inspectTxd && !s.mods);
    Click("Debug Menu");
    Click("Widescreen 16:9");
    Click("Skin & TXD Inspector");
    Click("Mods & Scripts");
    CHECK(s.debugMenu && s.widescreen && !s.inspectTxd && s.mods);
}

static void TestMods(App &app)
{
    Click("Mods & CLEO");
    CHECK(app.tab == Tab::Mods);
    Picture("mods");
    const std::string folder = app.GetFolder("modloader");
    Click("mod Neon Infernus");
    CHECK(IsFolder(Join(folder, ".Neon Infernus")) && !IsFolder(Join(folder, "Neon Infernus")));
    Click("mod Neon Infernus");
    CHECK(IsFolder(Join(folder, "Neon Infernus")));
    Click("mod Old Taxi");
    CHECK(IsFolder(Join(folder, "Old Taxi")) && app.sd.CountOn() == 6);
    Click("mod Old Taxi");
}

static void TestProfile(App &app)
{
    Click("Virtual SD & Profile");
    Picture("profile");
    Settings &s = app.settings;
    Click("Docked 1920x1080");
    Click("30 FPS");
    Click("Full");
    CHECK(s.profile == Profile::Docked && s.fpsLimit == 30 && s.caseAudit == CaseAudit::Full);
    Click("Handheld 1280x720");
    Click("60 FPS");
    Click("Mods and saves");
    CHECK(s.profile == Profile::Handheld && s.fpsLimit == 60 && s.caseAudit == CaseAudit::On);
    Click("Borderless fullscreen");
    CHECK(s.fullScreen && app.GetCommandLine().find(" --fullscreen ") != std::string::npos);
    Picture("profile_fullscreen");
    Click("Borderless fullscreen");
    CHECK(!s.fullScreen && app.GetCommandLine().find("--fullscreen") == std::string::npos);
    Click("Strict case");
    CHECK(s.caseStrict);
    Click("Strict case");
    s.streamingMb = 64;
    Frame(2);
    Picture("profile_streaming");
    Click("Switch: 128 MB");
    CHECK(s.streamingMb == 128);
    // an .nro that isn't one is refused, and nothing is copied
    Put("bad.nro", "not one");
    views->Picked(ui::Pick::Nro, Join(root, "bad.nro"));
    CHECK(app.messageBad && !IsFile(NroPath(s.virtualSd)));
    CHECK(app.WhyNotLaunch().empty());  // and the game starts without
    // a virtual SD whose path the game can't take
    const std::string sd = s.virtualSd;
    views->Picked(ui::Pick::VirtualSd, Join(root, std::string(90, 'n')));
    CHECK(!app.sdProblem.empty() && !app.WhyNotLaunch().empty());
    Picture("profile_long_path");
    views->Picked(ui::Pick::VirtualSd, sd);
    CHECK(app.WhyNotLaunch().empty());
}

static void TestLog(App &app)
{
    app.settings.extraOptions = "--fake=flood";
    Click("Live Log");
    Click("LAUNCH NATIVE");
    CHECK(Until([&] { return app.ended; }));
    CHECK(!app.end.IsBad() && app.log.GetLines().size() == 200000 && app.log.GetForgotten() > 0);
    Picture("log_flood");
    const size_t all = app.log.GetVisible(views->page.filter).size();
    Click("INFO");
    const size_t warnings = app.log.GetVisible(views->page.filter).size();
    CHECK(warnings > 0 && warnings < all / 50);
    Click("INFO");
    Click("[Inspect]");
    CHECK(views->page.filter.tags.size() == 1);
    Click("##search");
    Type("line 299999 ");
    CHECK(app.log.GetVisible(views->page.filter).size() == 1);
    Picture("log_search");
    Click("Copy all###copy");
    CHECK(clipboard.find("line 299999 of the flood") != std::string::npos);
    Click("Save...");
    const std::string saved = Join(root, "saved.log");
    views->Picked(ui::Pick::SaveText, saved);
    std::string text;
    CHECK(ReadWholeFile(saved, &text) && text.find("line 299999 of the flood") != std::string::npos);
    Click("##search");
    Type("");
    Click("[Inspect]");
    CHECK(app.log.GetVisible(views->page.filter).size() == all);
}

// a heavy skin's lines, by the tag, the level and the model's name
static void TestSkin(App &app)
{
    app.settings.extraOptions = "--fake=skin";
    Click("Live Log");
    Click("LAUNCH NATIVE");
    CHECK(Until([&] { return app.ended; }) && !app.end.IsBad());
    const size_t all = app.log.GetVisible(views->page.filter).size();
    Picture("log_skin");
    Click("[Inspect]");
    CHECK(app.log.GetVisible(views->page.filter).size() == 5);
    Click("INFO");
    CHECK(app.log.GetVisible(views->page.filter).size() == 3);
    Click("[Inspect]");
    Click("##search");
    Type("bmost");
    CHECK(app.log.GetVisible(views->page.filter).size() == 4);
    Click("##search");
    Type("");
    Click("INFO");
    CHECK(app.log.GetVisible(views->page.filter).size() == all);
    const std::vector<std::string> tags = app.log.GetTags();
    CHECK(std::find(tags.begin(), tags.end(), "RenderQueue") != tags.end());
}

static void TestEnds(App &app)
{
    app.settings.extraOptions = "--fake=crash";
    Click("Dashboard");
    Click("LAUNCH NATIVE");
    CHECK(Until([&] { return app.ended; }));
    CHECK(app.end.kind == EndKind::Crashed && app.end.code == 0xC0000005);
    Picture("crash");
    Click("Copy report");
    CHECK(clipboard.find("[CRASH] exception 0xc0000005") != std::string::npos);
    Click("Close##crash");
    CHECK(!app.ended);

    // closed as its window's X does
    app.settings.extraOptions = "--fake=window";
    Click("LAUNCH NATIVE");
    CHECK(Until([&] {
        return app.IsRunning() && app.log.GetText(app.log.GetVisible(LogFilter())).find("[State] window") != std::string::npos;
    }));
    Picture("running");
    Click("Mods & CLEO");
    Click("mod Neon Infernus");  // not while it runs
    CHECK(IsFolder(Join(app.GetFolder("modloader"), "Neon Infernus")));
    // quitting asks first
    views->AskToQuit();
    Frame(2);
    CHECK(!views->quit);
    Picture("quit");
    Click("Cancel");
    CHECK(!views->quit);
    Click("STOP GAME");
    CHECK(Until([&] { return app.ended; }));
    CHECK(app.end.kind == EndKind::Closed && !app.end.IsBad());

    // one that doesn't answer: force stop is offered after a while, and asks
    app.settings.extraOptions = "--fake=wait";
    Click("LAUNCH NATIVE");
    CHECK(Until([&] { return app.IsRunning(); }));
    CHECK(!app.CanForce());
    Click("STOP GAME");
    CHECK(Until([&] { return app.CanForce(); }));
    Click("Force stop");
    CHECK(app.IsRunning());
    Picture("force");
    Click("End the game");
    CHECK(Until([&] { return app.ended; }));
    CHECK(app.end.kind == EndKind::Stopped);

    // an option it doesn't take is an error of the start, not a crash
    app.settings.extraOptions = "--streaming-mb=1";
    Click("LAUNCH NATIVE");
    CHECK(Until([&] { return app.ended; }));
    CHECK(app.end.kind == EndKind::BadOptions);
    Click("Dashboard");
    Picture("bad_options");
    app.settings.extraOptions.clear();
}

int main(int argc, char **argv)
{
    if (argc > 1)
        pictures = AbsolutePath(argv[1], FromPath(std::filesystem::current_path()));
    const std::string here = GetExeFolder();
    root = Join(here, "ui_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000000));
    MakeFiles();

    surface = SDL_CreateSurface(1345, 757, SDL_PIXELFORMAT_ARGB8888);
    renderer = SDL_CreateSoftwareRenderer(surface);
    CHECK(renderer);
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = NULL;
    io.DisplaySize = ImVec2(1345, 757);
    ImGui::GetPlatformIO().Platform_SetClipboardTextFn = [](ImGuiContext *, const char *text) { clipboard = text; };
    ui::SetStyle(1);
    ui::AddFonts(false);
    ui::gSpots = &spots;
    ImGui_ImplSDLRenderer3_Init(renderer);
    {
        App app(root, Join(here, "devstudio_fake_game.exe"), [] {});
        ui::Views v(app);
        v.pick = [](ui::Pick, const std::string &) {};
        views = &v;
        TestSetup(app);
        TestDashboard(app);
        TestMods(app);
        TestProfile(app);
        TestLog(app);
        TestSkin(app);
        TestEnds(app);
        app.SaveNow();
        Settings kept;
        CHECK(LoadSettings(Join(root, "CarlNXDevStudio.ini"), root, &kept) && kept.setupDone && kept.gameDir == Join(root, "Game"));
        // the second start has no setup page
        App again(root, Join(here, "devstudio_fake_game.exe"), [] {});
        CHECK(!again.setup && again.WhyNotLaunch().empty());
        // twice as sharp a screen, and the smallest window
        ui::SetStyle(1.25f);
        io.DisplaySize = ImVec2(1345, 757);
        Picture("scale_125");
        ui::SetStyle(1);
        io.DisplaySize = ImVec2(1080, 640);
        for (const Tab tab : {Tab::Dashboard, Tab::Mods, Tab::Profile, Tab::Log}) {
            app.tab = tab;
            Picture(("small_" + std::to_string((int)tab)).c_str());
        }
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    std::error_code error;
    std::filesystem::remove_all(ToPath(root), error);  // this run's own
    CHECK(!error);
    printf("%s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}
