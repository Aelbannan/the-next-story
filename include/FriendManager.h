#pragma once
#ifndef FRIENDMANAGER_H
#define FRIENDMANAGER_H

#include "atn/Task.h"

class PlayerTask;

// sizeof 0x48 (operator new(0x48) at 0x80365490), no members of its own. Vtable 0x8078A040 (5 slots),
// destructor 0x803654EC. Base list 0x8078A054: atn::Task, not CharaManager<T>; the friends are the
// players behind the first one in PlayerManager.
// The method names are descriptive.
class FriendManager : public atn::Task {
public:
    explicit FriendManager(atn::Task* parent) : atn::Task(parent) {}
    virtual ~FriendManager();  // slot 0, 0x803654EC

    static FriendManager* SetTask(atn::Task* parent);  // 0x80365464, creates and returns instance_
    // First friend; the others follow with PlayerTask::GetNext (0x8000D8C0, 0x800F4504).
    PlayerTask* GetFriendTop();  // 0x8036554C

    static FriendManager* GetInstance() { return instance_; }  // 0x80323C2C, name descriptive
    static FriendManager* instance_;  // 0x8087F428
};

#endif  // FRIENDMANAGER_H
