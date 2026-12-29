#pragma once
#ifndef SOUNDSTREAMLIMIT_H
#define SOUNDSTREAMLIMIT_H


// Can one more stream sound of the category be played; everything else can always be played. The name is descriptive.
int CanPlaySound(const char* name, int category, int active);  // 0x805A38F4

#endif  // SOUNDSTREAMLIMIT_H
