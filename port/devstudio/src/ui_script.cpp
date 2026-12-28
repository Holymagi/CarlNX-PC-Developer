#include "ui_script.h"
#include "studio_files.h"

namespace ui {

Script::Script(const char *file)
{
    if (file && *file) {
        m_file = file;
        gSpots = &m_spots;
    }
}

void Script::Before(Views *views)
{
    if (!IsOn())
        return;
    ImGuiIO &io = ImGui::GetIO();
    if (m_step > 0) {
        io.AddMousePosEvent(m_at.x, m_at.y);
        if (m_step == 4 || m_step == 2)
            io.AddMouseButtonEvent(0, m_step == 4);
        m_step--;
        m_spots.clear();
        return;
    }
    std::string text;
    if (m_shot.empty() && studio::ReadWholeFile(m_file, &text)) {
        const size_t end = text.find('\n', m_read);
        if (end != std::string::npos) {
            std::string line = text.substr(m_read, end - m_read);
            m_read = end + 1;
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const auto spot = line.compare(0, 6, "click ") == 0 ? m_spots.find(line.substr(6)) : m_spots.end();
            if (spot != m_spots.end()) {
                m_at = spot->second;
                m_step = 6;
            } else if (line.compare(0, 5, "shot ") == 0) {
                m_shot = line.substr(5);
            } else if (line == "quit") {
                views->AskToQuit();
            } else {
                views->app.Say("Test: can't do \"" + line + "\"", true);
            }
        }
    }
    m_spots.clear();
}

void Script::After(SDL_Renderer *renderer)
{
    if (m_shot.empty())
        return;
    if (SDL_Surface *const picture = SDL_RenderReadPixels(renderer, NULL)) {
        SDL_SavePNG(picture, m_shot.c_str());
        SDL_DestroySurface(picture);
    }
    m_shot.clear();
}

}  // namespace ui
