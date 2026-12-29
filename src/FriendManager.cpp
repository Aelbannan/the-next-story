#include "FriendManager.h"

#include "MemoryTag.h"
#include "PlayerManager.h"

FriendManager* FriendManager::instance_;

FriendManager* FriendManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) FriendManager(parent);
    }
    return instance_;
}

FriendManager::~FriendManager() {
    instance_ = 0;
}

PlayerTask* FriendManager::GetFriendTop() {
    return PlayerManager::instance_->GetCharaTop()->GetNext();
}
