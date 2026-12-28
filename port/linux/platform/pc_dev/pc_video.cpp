// CarlNX PC Developer: ANGLE's name and --profile's screen (pc_video.h). Nothing here is Windows' own.
#include "pc_video.h"
#include "pc_cli.h"

#include <stdio.h>
#include <string.h>

#include <string>

static std::string glRenderer;

bool PortPcIsAngleD3D11(const char *renderer)
{
    return renderer && strncmp(renderer, "ANGLE (", 7) == 0 && strstr(renderer, " Direct3D11 ");
}

static void Remove(std::string *text, const char *what)
{
    for (size_t at; (at = text->find(what)) != std::string::npos;)
        text->erase(at, strlen(what));
}

void PortPcGpuNameOf(const char *renderer, char *out, unsigned size)
{
    std::string name = renderer && *renderer ? renderer : "?";
    if (name.compare(0, 7, "ANGLE (") == 0) {
        const size_t comma = name.find(", ");  // the vendor's name, which the GPU's own starts with
        name.erase(0, comma == std::string::npos ? 7 : comma + 2);
        name.erase(name.find(" Direct3D") == std::string::npos ? name.size() : name.find(" Direct3D"));
        const size_t id = name.find(" (0x");
        if (id != std::string::npos)
            name.erase(id);
        Remove(&name, "(R)");
        Remove(&name, "(TM)");
    }
    snprintf(out, size, "%s", name.c_str());
}

void PortPcSetRenderer(const char *renderer) { glRenderer = renderer ? renderer : ""; }

extern "C" void PortPcGpuName(char *out, unsigned size) { PortPcGpuNameOf(glRenderer.c_str(), out, size); }

bool PortPcProfileSize(int *width, int *height)
{
    if (gPcOptions.profile == PC_PROFILE_NONE)
        return false;
    const bool docked = gPcOptions.profile == PC_PROFILE_DOCKED;
    *width = docked ? 1920 : 1280;
    *height = docked ? 1080 : 720;
    return true;
}

PortPcWindow PortPcProfileWindow(int desktopWidth, int desktopHeight)
{
    int width = 0, height = 0;
    PortPcProfileSize(&width, &height);
    if (gPcOptions.profile == PC_PROFILE_HANDHELD && desktopWidth > width && desktopHeight > height)
        return PC_WINDOW_FRAMED;
    // a desktop larger both ways has room for the size as it is; on any other the picture is the desktop's size
    return desktopWidth > width && desktopHeight > height ? PC_WINDOW_BORDERLESS : PC_WINDOW_FULL_SCREEN;
}

PortPcWindow PortPcWindowAsked(PortPcFullScreen asked, PortPcWindow normal)
{
    if (asked == PC_FULL_SCREEN_ON)
        return PC_WINDOW_FULL_SCREEN;
    return asked == PC_FULL_SCREEN_OFF && normal == PC_WINDOW_FULL_SCREEN ? PC_WINDOW_FRAMED : normal;
}

void PortPcFitWindow(int gameWidth, int gameHeight, int roomWidth, int roomHeight, int *width, int *height)
{
    const int frameWidth = 16, frameHeight = 40;  // about Windows' own, with the title
    *width = gameWidth;
    *height = gameHeight;
    if (gameWidth <= 0 || gameHeight <= 0 || roomWidth <= 0 || roomHeight <= 0 ||
        (gameWidth + frameWidth <= roomWidth && gameHeight + frameHeight <= roomHeight))
        return;
    *width = roomWidth * 9 / 10;
    *height = roomHeight * 9 / 10;
    if ((long long)*width * gameHeight > (long long)*height * gameWidth)
        *width = (int)((long long)*height * gameWidth / gameHeight);
    else
        *height = (int)((long long)*width * gameHeight / gameWidth);
}

extern "C" const char *PortPcProfileName(void)
{
    return gPcOptions.profile == PC_PROFILE_HANDHELD ? "HANDHELD" :
           gPcOptions.profile == PC_PROFILE_DOCKED   ? "DOCKED" : "CUSTOM";
}
