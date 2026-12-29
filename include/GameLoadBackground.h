#pragma once
#ifndef GAMELOADBACKGROUND_H
#define GAMELOADBACKGROUND_H

#include "GameSaveLoadBackgroundCommon.h"

class GameLoadBackground : public GameSaveLoadBackgroundCommon {
public:
    explicit GameLoadBackground(atn::Task* parent) : GameSaveLoadBackgroundCommon(parent), mBuffer(0) {}
    virtual ~GameLoadBackground();
    virtual void Execute();

    static GameLoadBackground* SetTask(atn::Task* parent);  // 0x803B33F8, name from LastWorld_tools.rso
    void Start(const char* name, signed char* buffer, unsigned int size, int offset);

private:
    signed char* mBuffer;  // +0x158
};

#endif  // GAMELOADBACKGROUND_H
