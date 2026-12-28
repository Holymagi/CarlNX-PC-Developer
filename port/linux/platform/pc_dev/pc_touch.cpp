// CarlNX PC Developer: the mouse as the Switch's touchscreen (pc_touch.h).
#include "pc_cli.h"
#include "pc_touch.h"

static const int PANEL_WIDTH = 1280, PANEL_HEIGHT = 720;

static struct
{
    int x, y;
    bool inside;    // the pointer is on the panel
    bool down;      // the finger's on it
    bool button;    // the mouse's
    bool released;  // PortPcTouchRelease: not before the button's next press
    int id;         // a new one each time, as the Switch's
} touch;

bool PortPcGameToPanel(int x, int y, int gameWidth, int gameHeight, int *panelX, int *panelY)
{
    if (gameWidth <= 0 || gameHeight <= 0)
        return false;
    double width = PANEL_WIDTH, height = PANEL_HEIGHT;
    if (width * gameHeight > height * gameWidth)
        width = height * gameWidth / gameHeight;
    else
        height = width * gameHeight / gameWidth;
    // a pixel's middle, so that a size of its own gives the same pixel back
    const int px = (int)((PANEL_WIDTH - width) / 2 + (x + 0.5) * width / gameWidth);
    const int py = (int)((PANEL_HEIGHT - height) / 2 + (y + 0.5) * height / gameHeight);
    *panelX = px < 0 ? 0 : px >= PANEL_WIDTH ? PANEL_WIDTH - 1 : px;
    *panelY = py < 0 ? 0 : py >= PANEL_HEIGHT ? PANEL_HEIGHT - 1 : py;
    return x >= 0 && y >= 0 && x < gameWidth && y < gameHeight;
}

extern "C" int PortPcTouchEnabled(void) { return gPcOptions.profile == PC_PROFILE_HANDHELD ? 1 : 0; }

extern "C" void PortPcTouchPointer(int x, int y, int gameWidth, int gameHeight)
{
    touch.inside = PortPcGameToPanel(x, y, gameWidth, gameHeight, &touch.x, &touch.y);
}

extern "C" void PortPcTouchButton(int down)
{
    const bool pressed = down && !touch.button;
    touch.button = down != 0;
    if (!down)
        touch.down = touch.released = false;
    else if (pressed && touch.inside) {
        touch.down = true;
        touch.id++;
    }
}

extern "C" void PortPcTouchRelease(void) { touch.released = touch.button; }

extern "C" int PortSwitchTouchPoll(int *outIds, int *outX, int *outY, int maxPoints)
{
    if (!PortPcTouchEnabled() || !touch.down || touch.released || maxPoints < 1)
        return 0;
    outIds[0] = touch.id;
    outX[0] = touch.x;
    outY[0] = touch.y;
    return 1;
}
