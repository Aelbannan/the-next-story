// SC (Wii system configuration): fixed settings of an American console with a wide-screen,
// progressive, 60 Hz picture and stereo sound, set to English.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/SC.h>

#include <tns/wfc.h>

extern "C" {

void SCInit(void) {}

u32 SCCheckStatus(void) { return SC_STATUS_OK; }

u8 SCGetLanguage(void) { return SC_LANG_EN; }

u8 SCGetAspectRatio(void) { return SC_ASPECT_WIDE; }

u8 SCGetProgressiveMode(void) { return SC_PROGRESSIVE; }

u8 SCGetEuRgb60Mode(void) { return SC_EURGB_60_HZ; }

u8 SCGetSoundMode(void) { return SC_SND_STEREO; }

// Parental controls: messages to other players are allowed.
BOOL SCCheckPCMessageRestriction(void) { return FALSE; }

s8 SCGetProductArea(void) { return SC_AREA_USA; }

// Without a product code and a serial number DWC leaves both out of its log-in. Only a server for Nintendo WFC gets them.
char* SCGetProductCode(void) {
    static thread_local char code[4];
    u32 serial;
    return tnsWfcGetSerial(code, sizeof(code), &serial) ? code : nullptr;
}

BOOL SCGetProductSN(u32* serial) {
    char code[4];
    return tnsWfcGetSerial(code, sizeof(code), serial);
}

} // extern "C"
