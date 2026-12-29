#include "FriendArganan.h"

#include "AttackInfo.h"

FriendArganan::FriendArganan(atn::Task* parent, int type, int charaId) : PlayerTask(parent, type, charaId) {}

FriendArganan::~FriendArganan() {}

void FriendArganan::Damaged(AttackInfo& info, int unused) {
    info.mIsPopupShown = 0;
    info.mForce.x *= 0.0f;
    info.mForce.y *= 0.0f;
    info.mForce.z *= 0.0f;
    info.mResult.mAmount = 0;
}
