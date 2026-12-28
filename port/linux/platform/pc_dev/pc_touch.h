// CarlNX PC Developer: the mouse as the Switch's touchscreen, with --profile=handheld: the left button is one finger on
// the 1280x720 panel. src/Game/Core/CarlNXTouch.cpp makes the gestures out of it, as on the Switch, in the menus, on
// the map and in the Debug Menu; in play the mouse stays a mouse.
#pragma once

// the place on the panel of a point of the game's screen: CarlNXTouch.cpp's PanelToGame the other way round. False
// outside the panel
bool PortPcGameToPanel(int x, int y, int gameWidth, int gameHeight, int *panelX, int *panelY);

extern "C" {
int PortPcTouchEnabled(void);
// osw_linux.cpp: where the mouse is on the game's screen, and its left button
void PortPcTouchPointer(int x, int y, int gameWidth, int gameHeight);
void PortPcTouchButton(int down);
// nothing touches until the button has come up again: the mouse is the game's own for now
void PortPcTouchRelease(void);
// switch_boot.c's: the fingers on the panel, at most maxPoints
int PortSwitchTouchPoll(int *outIds, int *outX, int *outY, int maxPoints);
}
