#pragma once
#ifndef ATN_SE_H
#define ATN_SE_H

#include "atn/SoundHandle.h"
#include "atn/Vector3.h"

namespace atn {
namespace SE {

// Sound effects by name. The names are in LastWorld_tools.rso. The last two arguments are the start in the sound in
// milliseconds and the number for SoundManager::GetPlayerParam; most callers pass 0 and -1, which stands for 1.
SoundHandle Play(const char* name, float volume, int startOffset, int player);                  // 0x800C31F4
SoundHandle Play(unsigned int sound, float volume, int startOffset, int player);                // 0x800C32E0
SoundHandle Play(const char* name, const Vector3& position, float volume, int startOffset, int player);  // 0x800C344C

// Banks are groups of the sound archive (AudioDevice). LoadBank, IsLoadingBank and ReleaseBank are in
// LastWorld_tools.rso; the other names are descriptive.
int LoadBank(const char* name);       // 0x800C3094: 0 if there is no such bank or the sounds are switched off
int IsLoadingBank(const char* name);  // 0x800C310C: any bank if the name is null
int IsLoadedBank(const char* name);   // 0x800C3118, name descriptive
void ReleaseBank(const char* name);   // 0x800C3124
void ReleaseBankAll();                // 0x800C317C, name descriptive: releases all banks

// The extra bank, used for the loading screen.
int LoadExtraBank(const char* name);  // 0x800C3184, name descriptive: starts to load it
int IsLoadingExtraBank();           // 0x800C31E4, name descriptive
void ReleaseExtraBank();            // 0x800C31EC, name descriptive: releases it

}  // namespace SE
}  // namespace atn

#endif  // ATN_SE_H
