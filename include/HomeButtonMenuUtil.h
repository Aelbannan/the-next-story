#pragma once
#ifndef HOMEBUTTONMENUUTIL_H
#define HOMEBUTTONMENUUTIL_H

#include <revolution/HBM.h>

// Functions of src/HomeButtonMenuUtil.cpp between HomeButtonMenu and the library. The name of the header is
// descriptive.

// 0x80440F64, name descriptive: loads the files and starts the library
void InitHomeButton(HBMDataInfo* info, unsigned char** soundData, unsigned char** soundBuffer);
// 0x804410C0, name descriptive: ends it
void ExitHomeButton(HBMDataInfo* info, unsigned char** soundData, unsigned char** soundBuffer);
void OpenHomeButton(HBMControllerData* controllers);  // 0x80441170, name descriptive: opens the menu
// 0x804411DC, name descriptive: once per frame, number of the chosen button or -1
int UpdateHomeButton(HBMControllerData* controllers);
void DrawHomeButton();                             // 0x804413D4, name descriptive: draws the menu

#endif  // HOMEBUTTONMENUUTIL_H
