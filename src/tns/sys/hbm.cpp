// HBM (Home Button Menu): the port has no such menu, so these do nothing.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/HBM.h>

extern "C" {

void HBMCreate(const HBMDataInfo*) {}
void HBMDelete() {}
void HBMInit() {}

// Reports "HOME pressed again", which closes the menu at once. HBM_SELECT_NULL would mean
// "still open": HomeButtonMenu would then keep the game paused behind a menu that is never drawn.
HBMSelectBtnNum HBMCalc(const HBMControllerData*) { return HBM_SELECT_HOMEBTN; }
int HBMGetSelectBtnNum(void) { return HBM_SELECT_HOMEBTN; }

void HBMDraw() {}

void HBMCreateSound(void*, void*, u32) {}
void HBMDeleteSound() {}
void HBMUpdateSound() {}

void HBMSetAdjustFlag(BOOL) {}
void HBMStartBlackOut() {}
void HBMSetBlackOutColor(u8, u8, u8) {}

} // extern "C"
