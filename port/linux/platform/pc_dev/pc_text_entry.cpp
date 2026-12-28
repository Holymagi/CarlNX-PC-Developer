// CarlNX PC Developer: the Debug Menu's cheat box (pc_text_entry.h).
#include "../platform.h"
#include "skeleton/skeleton.h"
#include "pc_text_entry.h"

void PortPcTextEntry::Open()
{
    state = OPEN;
    length = 0;
    text[0] = '\0';
}

void PortPcTextEntry::Finish(bool accepted)
{
    if (state == OPEN)
        state = accepted ? ACCEPTED : CANCELLED;
}

bool PortPcTextEntry::Key(int key)
{
    if (state != OPEN)
        return false;

    // the number pad, whose codes aren't in order
    static const int numpad[10] = {rsNUMPAD_ZERO, rsNUMPAD_ONE, rsNUMPAD_TWO,   rsNUMPAD_THREE, rsNUMPAD_FOUR,
                                   rsNUMPAD_FIVE, rsNUMPAD_SIX, rsNUMPAD_SEVEN, rsNUMPAD_EIGHT, rsNUMPAD_NINE};
    for (int i = 0; i < 10; i++) {
        if (key == numpad[i])
            key = '0' + i;
    }

    if (key == rsENTER || key == rsNUMPAD_ENTER)
        Finish(true);
    else if (key == rsESC)
        Finish(false);
    else if (key == rsBACKSP) {
        if (length > 0)
            text[--length] = '\0';
    } else {
        if (key >= 'a' && key <= 'z')
            key += 'A' - 'a';
        if (((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) && length < MAX_LENGTH) {
            text[length++] = (char)key;
            text[length] = '\0';
        }
    }
    return true;
}

static PortPcTextEntry box;

extern "C" void PortPcTextOpen(void) { box.Open(); }
extern "C" void PortPcTextClose(void) { box.Close(); }
extern "C" int PortPcTextKey(int key) { return box.Key(key) ? 1 : 0; }
extern "C" void PortPcTextFinish(int accepted) { box.Finish(accepted != 0); }
extern "C" int PortPcTextState(void) { return box.GetState(); }
extern "C" const char *PortPcTextValue(void) { return box.Text(); }
