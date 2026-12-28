// CarlNX PC Developer: what pc_cleo.cpp needs from the game besides the scripts themselves
#include "Core/Pad.h"
#include "Core/Pools.h"
#include "FrontEnd/hud.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Text/messages.h"
#include "Vehicles/Vehicle.h"
#include "Vehicles/handlingMgr.h"

#include <string.h>

#include "pc_cleo.h"

// a Windows key code (0AB0), from the keyboard and the mouse as the game has them
extern "C" int PortPcCleoKey(int key)
{
    const CKeyboardState &k = CPad::NewKeyState;
    const CMouseControllerState &m = CPad::NewMouseControllerState;
    static const char symbols[] = {';', '=', ',', '-', '.', '/', '`'};
    static const char brackets[] = {'[', '\\', ']', '\''};
    if ((key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z') || key == ' ')
        return k.kAscii[key] != 0;
    if (key >= 0x70 && key < 0x70 + PAD_NUM_FUNCTION_KEYS)
        return k.kFunc[key - 0x70] != 0;
    if (key >= 0xba && key <= 0xc0)
        return k.kAscii[(unsigned char)symbols[key - 0xba]] != 0;
    if (key >= 0xdb && key <= 0xde)
        return k.kAscii[(unsigned char)brackets[key - 0xdb]] != 0;
    switch (key) {
    case 0x01: return m.m_bLeftButton;
    case 0x02: return m.m_bRightButton;
    case 0x04: return m.m_bMiddleButton;
    case 0x05: return m.m_bMsFirstXButton;
    case 0x06: return m.m_bMsSecondXButton;
    case 0x08: return k.kBACKSP != 0;
    case 0x09: return k.kTAB != 0;
    case 0x0d: return k.kENTER || k.kNUMPAD_ENTER;
    case 0x10: return k.kLSHIFT || k.kRSHIFT || k.k98_SHIFT;
    case 0x11: return k.kLCTRL || k.kRCTRL;
    case 0x12: return k.kLALT || k.kRALT;
    case 0x13: return k.kPAUSE_BREAK != 0;
    case 0x14: return k.kCAPSLK != 0;
    case 0x1b: return k.kESC != 0;
    case 0x21: return k.kPGUP != 0;
    case 0x22: return k.kPGDN != 0;
    case 0x23: return k.kEND != 0;
    case 0x24: return k.kHOME != 0;
    case 0x25: return k.kLEFT != 0;
    case 0x26: return k.kUP != 0;
    case 0x27: return k.kRIGHT != 0;
    case 0x28: return k.kDOWN != 0;
    case 0x2d: return k.kINS != 0;
    case 0x2e: return k.kDEL != 0;
    case 0x60: return k.kNUMPAD_ZERO != 0;
    case 0x61: return k.kNUMPAD_ONE != 0;
    case 0x62: return k.kNUMPAD_TWO != 0;
    case 0x63: return k.kNUMPAD_THREE != 0;
    case 0x64: return k.kNUMPAD_FOUR != 0;
    case 0x65: return k.kNUMPAD_FIVE != 0;
    case 0x66: return k.kNUMPAD_SIX != 0;
    case 0x67: return k.kNUMPAD_SEVEN != 0;
    case 0x68: return k.kNUMPAD_EIGHT != 0;
    case 0x69: return k.kNUMPAD_NINE != 0;
    case 0x6a: return k.kNUMPAD_TIMES != 0;
    case 0x6b: return k.kNUMPAD_PLUS != 0;
    case 0x6d: return k.kNUMPAD_MINUS != 0;
    case 0x6e: return k.kNUMPAD_DOT != 0;
    case 0x6f: return k.kNUMPAD_DIVIDE != 0;
    case 0x90: return k.kNUMPAD_NUMLOCK != 0;
    case 0x91: return k.kSCROLL_LOCK != 0;
    case 0xa0: return k.kLSHIFT != 0;
    case 0xa1: return k.kRSHIFT != 0;
    case 0xa2: return k.kLCTRL != 0;
    case 0xa3: return k.kRCTRL != 0;
    case 0xa4: return k.kLALT != 0;
    case 0xa5: return k.kRALT != 0;
    }
    return 0;
}

extern "C" void PortPcCleoTextBox(const char *text) { CHud::SetHelpMessage(text, false, false, false); }

// not among the briefs, which would keep the pointer
extern "C" void PortPcCleoText(char *text, unsigned milliseconds, int now)
{
    if (now)
        CMessages::AddMessageJumpQ(text, milliseconds, 0, false);
    else
        CMessages::AddMessage(text, milliseconds, 0, false);
}

extern "C" void PortPcCleoBigText(char *text, unsigned milliseconds, int style)
{
    CMessages::AddBigMessage(text, milliseconds, style - 1);
}

extern "C" int PortPcCleoVehicle(int what, int handle, int value, int *result)
{
    CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
    if (!vehicle)
        return 0;
    switch (what) {
    case PC_CLEO_GEARS: *result = vehicle->pHandling->Transmission.m_nNumberOfGears; break;
    case PC_CLEO_GEAR: *result = vehicle->GetCurrentGear(); break;
    case PC_CLEO_SIREN: *result = vehicle->m_nVehicleFlags.bSirenOrAlarm; break;
    case PC_CLEO_ENGINE: *result = vehicle->m_nVehicleFlags.bEngineOn; break;
    case PC_CLEO_SET_ENGINE: vehicle->SetEngineOn(value != 0); break;
    }
    return 1;
}

extern "C" int PortPcCleoVehicleName(int model, char name[8])
{
    CBaseModelInfo *info = model >= 0 && model < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(model) : NULL;
    if (!info || info->GetModelType() != MI_TYPE_VEHICLE)
        return 0;
    memcpy(name, ((CVehicleModelInfo *)info)->GetGameName(), 8);
    return 1;
}
