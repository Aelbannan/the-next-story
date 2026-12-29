#pragma once
#ifndef THPDRAW_H
#define THPDRAW_H

#include <revolution/GX.h>

// Drawing part of the THP player sample of the Revolution SDK; the names are those of the sample.
#ifdef __cplusplus
extern "C" {
#endif

void THPGXRestore(void);                              // 0x805B4DF4
void THPGXYuv2RgbSetup(GXRenderModeObj* rmode);  // 0x805B4F0C
void THPGXYuv2RgbDraw(u8* yData, u8* uData, u8* vData, s16 x, s16 y, s16 textureWidth, s16 textureHeight,
                      s16 polygonWidth, s16 polygonHeight);  // 0x805B53D0

#ifdef __cplusplus
}
#endif

#endif  // THPDRAW_H
