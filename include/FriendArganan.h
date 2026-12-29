#pragma once
#ifndef FRIENDARGANAN_H
#define FRIENDARGANAN_H

#include "PlayerTask.h"

// Player character that is not thrown back when hit. sizeof 0x14B0 (operator new at 0x8054A430),
// no members of its own. PlayerTask::SetTask creates it. Vtable 0x80789EE0, base list 0x80789FD0:
// PlayerTask.
class FriendArganan : public PlayerTask {
public:
    FriendArganan(atn::Task* parent, int type, int charaId);  // 0x80365390
    virtual ~FriendArganan();                                 // slot 0, 0x803653CC
    virtual void Damaged(AttackInfo& info, int unused);       // slot 13, 0x80365424
};

#endif  // FRIENDARGANAN_H
