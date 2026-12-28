// CarlNX Dev Studio: the window. It draws only when something happened: an event, the game's output, a second's tick
// while the game runs. Idle, it costs nothing next to a game under test.
#include "studio_process.h"
#include "ui_script.h"
#include "ui_views.h"

#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstring>

namespace {

const char kTitle[] = "CarlNX Dev Studio";
const float kLeastWidth = 1080, kLeastHeight = 680;
Uint32 gWake, gPicked;

struct Answer
{
    ui::Pick what;
    std::string path;
};

int Fail(const char *what)
{
    const std::string text = std::string(what) + ": " + SDL_GetError();
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kTitle, text.c_str(), NULL);
    return 1;
}

// from any thread
void Wake()
{
    SDL_Event event;
    SDL_zero(event);
    event.type = gWake;
    SDL_PushEvent(&event);
}

// a dialog's answer, from a thread of its own on Windows
void SDLCALL Answered(void *data, const char *const *files, int)
{
    Answer *const answer = (Answer *)data;
    SDL_Event event;
    SDL_zero(event);
    event.type = gPicked;
    event.user.data1 = answer;
    if (files && files[0])
        answer->path = files[0];
    if (!files || !files[0] || !SDL_PushEvent(&event))
        delete answer;  // closed without one
}

void ShowPicker(SDL_Window *window, ui::Pick what, const std::string &start)
{
    static const SDL_DialogFileFilter nro[] = {{"Switch homebrew (gta_sa.nro)", "nro"}};
    static const SDL_DialogFileFilter text[] = {{"Log", "log"}, {"Text", "txt"}, {"All files", "*"}};
    Answer *const answer = new Answer{what, ""};
    const char *const at = start.empty() ? NULL : start.c_str();
    switch (what) {
    case ui::Pick::Nro: SDL_ShowOpenFileDialog(Answered, answer, window, nro, 1, NULL, false); break;
    case ui::Pick::SaveText: SDL_ShowSaveFileDialog(Answered, answer, window, text, 3, at); break;
    default: SDL_ShowOpenFolderDialog(Answered, answer, window, at, false); break;
    }
}

SDL_Texture *LoadLogo(SDL_Renderer *renderer)
{
    const std::string png = studio::GetIconPng();
    SDL_Surface *const surface = png.empty() ? NULL : SDL_LoadPNG_IO(SDL_IOFromConstMem(png.data(), png.size()), true);
    if (!surface)
        return NULL;
    SDL_Texture *const texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    return texture;
}

bool IsEastAsian()
{
    bool found = false;
    int count = 0;
    SDL_Locale **const locales = SDL_GetPreferredLocales(&count);
    for (int i = 0; i < count; i++)
        found |= !strcmp(locales[i]->language, "zh") || !strcmp(locales[i]->language, "ja") || !strcmp(locales[i]->language, "ko");
    SDL_free(locales);
    return found;
}

}  // namespace

int main(int, char **)
{
    SDL_SetAppMetadata(kTitle, NULL, NULL);
    if (!SDL_Init(SDL_INIT_VIDEO))
        return Fail("Can't start SDL");
    gWake = SDL_RegisterEvents(2);
    gPicked = gWake + 1;
    {
        studio::App app(studio::GetExeFolder(), "carlnx_dev.exe", Wake);

        // the size it had, if the screen has room for it
        const SDL_DisplayID display = SDL_GetPrimaryDisplay();
        float scale = SDL_GetDisplayContentScale(display);
        if (scale <= 0)
            scale = 1;
        SDL_Rect room = {0, 0, 1280, 720};
        SDL_GetDisplayUsableBounds(display, &room);
        room.h -= (int)(32 * scale);  // the title bar
        const int width = std::min((int)(std::max((float)app.settings.windowWidth, kLeastWidth) * scale), room.w);
        const int height = std::min((int)(std::max((float)app.settings.windowHeight, kLeastHeight) * scale), room.h);
        SDL_Window *const window = SDL_CreateWindow(kTitle, width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN |
                                                                               SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!window)
            return Fail("Can't make the window");
        SDL_SetWindowMinimumSize(window, std::min((int)(kLeastWidth * scale), room.w), std::min((int)(kLeastHeight * scale), room.h));
        SDL_Renderer *const renderer = SDL_CreateRenderer(window, NULL);
        if (!renderer)
            return Fail("Can't draw in the window");
        SDL_SetRenderVSync(renderer, 1);

        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = NULL;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ui::SetStyle(scale);
        ui::AddFonts(IsEastAsian());
        ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual);  // a pad is the game's
        ImGui_ImplSDLRenderer3_Init(renderer);

        ui::Views views(app);
        SDL_Texture *logo = LoadLogo(renderer);
        views.logo = (ImTextureID)(intptr_t)logo;
        views.pick = [window](ui::Pick what, const std::string &start) { ShowPicker(window, what, start); };

        ui::Script script(SDL_getenv("CARLNX_STUDIO_TEST"));

        // Frames to draw at once, then two more for what waits for the mouse to rest (a tooltip)
        int frames = 3;
        Uint64 last = SDL_GetTicks();
        int late = 0;
        bool shown = false;
        while (!views.quit) {
            SDL_Event event;
            const Uint64 since = SDL_GetTicks() - last;
            Sint32 wait = 1000;
            if (frames > 0 || io.MouseDown[0])
                wait = 0;
            else if (late < 2)
                wait = (Sint32)std::max<Sint64>(1, (late ? 700 : 250) - (Sint64)since);
            else if (io.WantTextInput)
                wait = 400;  // the cursor blinks
            if (script.IsOn() && wait > 0) {
                wait = std::min(wait, 50);
                frames = 1;
            }
            bool any = wait ? SDL_WaitEventTimeout(&event, wait) : SDL_PollEvent(&event);
            const bool ticked = !any && wait;
            while (any) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                frames = 3;
                if (event.type != gWake) {
                    last = SDL_GetTicks();
                    late = 0;
                }
                if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                    views.AskToQuit();
                } else if (event.type == gPicked) {
                    const Answer *const answer = (const Answer *)event.user.data1;
                    views.Picked(answer->what, answer->path);
                    delete answer;
                } else if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
                    app.Refresh();  // files may have been put there meanwhile
                } else if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
                    scale = SDL_GetWindowDisplayScale(window);
                    ui::SetStyle(scale > 0 ? scale : 1);
                } else if (event.type == SDL_EVENT_WINDOW_RESIZED && shown &&
                           !(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED))) {
                    app.settings.windowWidth = (int)(event.window.data1 / scale + 0.5f);
                    app.settings.windowHeight = (int)(event.window.data2 / scale + 0.5f);
                    app.Changed();
                } else if (event.type == SDL_EVENT_RENDER_DEVICE_RESET) {
                    ImGui_ImplSDLRenderer3_DestroyDeviceObjects();
                    SDL_DestroyTexture(logo);
                    logo = LoadLogo(renderer);
                    views.logo = (ImTextureID)(intptr_t)logo;
                }
                any = SDL_PollEvent(&event);
            }
            if (ticked) {
                late = std::min(late + 1, 2);
                if (late <= 2 && (SDL_GetTicks() - last < 1000 || io.WantTextInput || app.IsRunning()))
                    frames = std::max(frames, 1);
            }
            if (app.Pump())
                frames = 3;
            if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
                frames = 0;
                late = 2;
                continue;
            }
            if (frames <= 0 && !io.MouseDown[0])
                continue;
            frames--;

            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            script.Before(&views);
            ImGui::NewFrame();
            views.Draw(io.DisplaySize);
            ImGui::Render();
            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 14, 17, 19, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
            script.After(renderer);
            SDL_RenderPresent(renderer);
            if (!shown) {
                SDL_ShowWindow(window);
                shown = true;
            }
        }
        app.SaveNow();
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyTexture(logo);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
    }
    SDL_Quit();
    return 0;
}
