#include "EnemyManager.h"

#include "MemoryTag.h"

EnemyManager* EnemyManager::instance_;

EnemyManager* EnemyManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) EnemyManager(parent);
    }
    return instance_;
}

EnemyManager::EnemyManager(atn::Task* parent) : CharaManager<EnemyTask>(parent), mDebugFolder(0) {}

EnemyManager::~EnemyManager() {
    instance_ = 0;
}

bool EnemyManager::Query() {
    if (IsChildTaskAllQueried()) {
        mDebugFolder = mFolder.CreateFolder("EnemyManager");
        return true;
    }
    return false;
}
