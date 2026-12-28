// CarlNX PC Developer: the Debug Menu's cheat box, typed on the PC's keyboard in place of the Switch's on-screen one.
// osw_linux.cpp's HandleEvent gives it the keys as they come, so none is lost at 30 frames a second and none reaches
// the game; CarlNXDebugMenu.cpp opens it, draws it and takes the text.
#pragma once

class PortPcTextEntry
{
public:
    enum State { CLOSED, OPEN, ACCEPTED, CANCELLED };
    enum { MAX_LENGTH = 32 };  // the Switch's keyboard's

    PortPcTextEntry() : state(CLOSED), length(0) { text[0] = '\0'; }
    void Open();
    void Close() { state = CLOSED; }
    // a key going down (RsKeyCodes, or a character): true if it's the box's, as every key is while it's open
    bool Key(int key);
    void Finish(bool accepted);
    State GetState() const { return state; }
    const char *Text() const { return text; }

private:
    State state;
    int length;
    char text[MAX_LENGTH + 1];
};

extern "C" {
void PortPcTextOpen(void);
void PortPcTextClose(void);
int PortPcTextKey(int key);
void PortPcTextFinish(int accepted);
int PortPcTextState(void);  // PortPcTextEntry::State
const char *PortPcTextValue(void);
}
