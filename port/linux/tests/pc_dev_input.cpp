// CarlNX PC Developer: the cheat box's keys (platform/pc_dev/pc_text_entry.cpp) and the mouse as the Switch's
// touchscreen (pc_touch.cpp).
#include "../platform/platform.h"
#include "skeleton/skeleton.h"
#include "../platform/pc_dev/pc_cli.h"
#include "../platform/pc_dev/pc_text_entry.h"
#include "../platform/pc_dev/pc_touch.h"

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

static void Type(PortPcTextEntry &box, const char *text)
{
    for (; *text; text++)
        box.Key((unsigned char)*text);
}

static void TestTextEntry()
{
    PortPcTextEntry box;
    CHECK(box.GetState() == PortPcTextEntry::CLOSED);
    CHECK(!box.Key('A'));  // the game's
    CHECK(!strcmp(box.Text(), ""));

    box.Open();
    Type(box, "HESOy am-");
    CHECK(!strcmp(box.Text(), "HESOYAM"));
    CHECK(box.Key(rsF10) && box.Key(rsNULL) && box.Key(rsUP));  // the box's too, and nothing typed
    CHECK(box.Key(rsBACKSP));
    CHECK(!strcmp(box.Text(), "HESOYA"));
    box.Key(rsNUMPAD_ZERO);
    box.Key(rsNUMPAD_FIVE);
    box.Key(rsNUMPAD_NINE);
    box.Key('7');
    CHECK(!strcmp(box.Text(), "HESOYA0597"));
    CHECK(box.GetState() == PortPcTextEntry::OPEN);
    CHECK(box.Key(rsENTER));
    CHECK(box.GetState() == PortPcTextEntry::ACCEPTED);
    CHECK(!box.Key('A'));
    box.Finish(false);  // answered already
    CHECK(box.GetState() == PortPcTextEntry::ACCEPTED);
    CHECK(!strcmp(box.Text(), "HESOYA0597"));

    box.Open();
    CHECK(!strcmp(box.Text(), ""));
    box.Key(rsBACKSP);
    CHECK(!strcmp(box.Text(), ""));
    for (int i = 0; i < 50; i++)
        box.Key('A');
    CHECK(strlen(box.Text()) == PortPcTextEntry::MAX_LENGTH);
    CHECK(box.Key(rsESC));
    CHECK(box.GetState() == PortPcTextEntry::CANCELLED);

    box.Open();
    box.Finish(true);  // the pad's A
    CHECK(box.GetState() == PortPcTextEntry::ACCEPTED);
    box.Close();
    CHECK(box.GetState() == PortPcTextEntry::CLOSED);
}

static void TestPanel()
{
    int x = 0, y = 0;
    CHECK(PortPcGameToPanel(0, 0, 1280, 720, &x, &y) && x == 0 && y == 0);
    CHECK(PortPcGameToPanel(1279, 719, 1280, 720, &x, &y) && x == 1279 && y == 719);
    CHECK(PortPcGameToPanel(641, 333, 1280, 720, &x, &y) && x == 641 && y == 333);
    CHECK(PortPcGameToPanel(960, 540, 1920, 1080, &x, &y) && x == 640 && y == 360);
    // 4:3 is the middle 960 of the panel
    CHECK(PortPcGameToPanel(0, 0, 640, 480, &x, &y) && x == 160 && y == 0);
    CHECK(PortPcGameToPanel(639, 479, 640, 480, &x, &y) && x == 1119 && y == 719);
    CHECK(!PortPcGameToPanel(-5, 10, 1280, 720, &x, &y) && x == 0);  // a black bar
    CHECK(!PortPcGameToPanel(1280, 10, 1280, 720, &x, &y) && x == 1279);
    CHECK(!PortPcGameToPanel(1, 1, 0, 0, &x, &y));
}

static void TestTouch()
{
    int id = 0, x = 0, y = 0;
    gPcOptions.profile = PC_PROFILE_DOCKED;
    CHECK(!PortPcTouchEnabled());
    PortPcTouchPointer(100, 200, 1280, 720);
    PortPcTouchButton(1);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 0);
    PortPcTouchButton(0);

    gPcOptions.profile = PC_PROFILE_HANDHELD;
    CHECK(PortPcTouchEnabled());
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 0);
    PortPcTouchButton(1);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 2) == 1 && x == 100 && y == 200);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 0) == 0);
    const int first = id;
    PortPcTouchPointer(-40, 210, 1280, 720);  // a drag off the panel stays at its edge
    PortPcTouchButton(1);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 1 && id == first && x == 0 && y == 210);
    PortPcTouchButton(0);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 0);
    PortPcTouchButton(1);  // a press off it is none
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 0);
    PortPcTouchButton(0);

    PortPcTouchPointer(5, 6, 1280, 720);
    PortPcTouchButton(1);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 1 && id != first);
    PortPcTouchRelease();
    PortPcTouchButton(1);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 0);
    PortPcTouchButton(0);
    PortPcTouchButton(1);
    CHECK(PortSwitchTouchPoll(&id, &x, &y, 1) == 1);
    PortPcTouchButton(0);
}

int main()
{
    TestTextEntry();
    TestPanel();
    TestTouch();
    if (failures)
        fprintf(stderr, "%d failed\n", failures);
    return failures ? 1 : 0;
}
