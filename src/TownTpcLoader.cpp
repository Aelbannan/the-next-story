#include "TownTpcLoader.h"

#include "CharaTask.h"
#include "CoopPlayers.h"
#include "GameEventScript.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "TownTask.h"
#include "atn/MemoryManager.h"

// 0x805B9B0C
TownTpcLoader* TownTpcLoader::SetTask(atn::Task* parent, int x, int y, MapTask* map) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) TownTpcLoader(parent, x, y, map);
    }
    return 0;
}

// 0x805B9BA8
bool TownTpcLoader::Query() {
    if (mStep < 2) {
        if (mStep >= 1) {
            GameScene* scene = GameTask::instance_->GetCurrentScene();
            if (scene->mQueryState > 0) {
                for (int i = 0; i < scene->mNpcSetPointList.size(); i++) {
                    atn::Vector3 position = scene->GetNpcPosition(i);
                    int x = 0;
                    int y = 0;
                    TownTask::instance_->GetBlockIndex(position, &x, &y);
                    if (x == mBlockX && y == mBlockY) {
                        CharaTask* chara = scene->CreateNpc(i);
                        if (chara != 0) {
                            mCharas.push_back(chara);
                        }
                    }
                }
            }
        }
        if (mMap == 0 || mMap->IsQueriedTask()) {
            mStep++;
        }
        return false;
    }
    bool ready = true;
    for (unsigned int i = 0; i < mCharas.size(); i++) {
        if (!mCharas[i]->IsQueriedTask()) {
            ready = false;
        }
    }
    if (ready) {
        for (unsigned int i = 0; i < mCharas.size(); i++) {
            mCharas[i]->SetControlMode(CharaTask::CONTROL_MODE_AI);
            mCharas[i]->SetTaskPause(0);
        }
    }
    return ready;
}

// 0x805B9D5C
void TownTpcLoader::DeleteNpcs() {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    for (unsigned int i = 0; i < mCharas.size(); i++) {
        scene->CancelPointMove(mCharas[i]);
        scene->mEventScript->ClearNpcActivated(mCharas[i]->GetScriptId());
        scene->SetConstrainModelVisible(mCharas[i], 0);
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->RemoveChara(mCharas[i]);
        }
        if (GameUI::instance_ != 0) {
            GameUI::instance_->RemoveChara(mCharas[i]);
        }
        if (GameUI* other = CoopPlayers::GetOtherUI(GameUI::instance_)) {
            other->RemoveChara(mCharas[i]);
        }
        mCharas[i]->DeleteTask();
    }
    DeleteTask();
}

// 0x805B9E74
TownTpcLoader::~TownTpcLoader() {}
