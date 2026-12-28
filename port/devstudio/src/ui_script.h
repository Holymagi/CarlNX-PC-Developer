// CarlNX Dev Studio: for tests of the whole program, like the game's GTASA_PORT_TEST_PAD. With CARLNX_STUDIO_TEST naming
// a file, the lines added to it are done as they come, whatever the real mouse does:
//   click <label>     a button, tab or switch by its text
//   shot <file.png>   what the window shows
//   quit              as the window's X
#pragma once

#include "ui_views.h"

#include <SDL3/SDL.h>

namespace ui {

class Script
{
public:
    explicit Script(const char *file);
    bool IsOn() const { return !m_file.empty(); }
    // before ImGui::NewFrame(), and after the frame is drawn but not yet shown
    void Before(Views *views);
    void After(SDL_Renderer *renderer);

private:
    std::string m_file, m_shot;
    size_t m_read = 0;
    std::map<std::string, ImVec2> m_spots;
    ImVec2 m_at;
    int m_step = 0;  // of a click
};

}  // namespace ui
