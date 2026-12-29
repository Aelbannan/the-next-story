#include "gmk/AttractHatePoint.h"

#include "Config.h"
#include "GameTask.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"

#include <string.h>

namespace gmk {

// 0x807533A8, name descriptive: sounds of the point
static const char* const sPointSe[2] = {
    "SE_DGCOM_007",
    "SE_BTCOM_021",
};

AttractHatePoint* AttractHatePoint::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) AttractHatePoint(parent, point);
    }
    return 0;
}

AttractHatePoint::~AttractHatePoint() {
    mSoundHandle.Stop(0, 0);
}

bool AttractHatePoint::IsLoadingResource() {
    if (mEfpOn.IsLoading() || mEfpAttract.IsLoading() || mEfpWait.IsLoading()) {
        return true;
    }
    return false;
}

void AttractHatePoint::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "EFP") == 0) {
                char* kind = csv.GetNextCell();
                if (strcmp(kind, "ON") == 0) {
                    mEfpOn.LoadRequest(csv.GetNextCell());
                } else if (strcmp(kind, "ATTRACT") == 0) {
                    mEfpAttract.LoadRequest(csv.GetNextCell());
                } else if (strcmp(kind, "WAIT") == 0) {
                    mEfpWait.LoadRequest(csv.GetNextCell());
                }
            }
        }
    } while (csv.NextLine());
}

bool AttractHatePoint::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_INIT;
        return true;
    }
    return false;
}

void AttractHatePoint::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    mCheckRadius = mPoint->mFloatParams[0];
    ScriptParam param(STATE_OFF);
    ScriptTrigger(&param);
}

void AttractHatePoint::Execute() {
    if (Config::instance_->mIsDemo != 0) {
        return;
    }
    mIsPlayerNear = 0;
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_OFF) {
        return;
    }
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mState == STATE_READY) {
        if ((player->GetPosition() - mPosition).GetSquareLength() < mCheckRadius * mCheckRadius) {
            if (!player->GetCrouch() && !player->IsHidingAtSide() && !player->GetHide()) {
                GameUI* ui = GameUI::instance_;
                GameUI::IconInfo help;
                help.mAction = GameUI::IconInfo::ICON_SUMMON_ENEMY;
                ui->mButtonLHelp = help;
                mIsPlayerNear = 1;
            }
            if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(TUTORIAL_SUMMON_CIRCLE) == 0) {
                GameTask::instance_->SetGlobalFlag(TUTORIAL_SUMMON_CIRCLE, 1, 0);
            }
        }
    }
}

void AttractHatePoint::Draw() {}

int AttractHatePoint::ScriptTrigger(ScriptParam* param) {
    if (Config::instance_->mIsDemo != 0) {
        return 0;
    }
    if (param == 0) {
        return 0;
    }
    if (param->mState != STATE_OFF && GameTask::instance_ != 0 && GameTask::instance_->IsDungeonFinished() != 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_OFF:
        mState = param->mState;
        if (atn::EffectManager::instance_->GroupCheck(this, 2) != 0) {
            atn::EffectManager::instance_->GroupClear(this, 2, 1);
        }
        if (atn::EffectManager::instance_->GroupCheck(this, 4) != 0) {
            atn::EffectManager::instance_->GroupClear(this, 4, 1);
        }
        mSoundHandle.Stop(15, 0);
        break;
    case STATE_READY:
        mState = param->mState;
        if (atn::EffectManager::instance_->GroupCheck(this, 2) == 0) {
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::eff::nbEffGroup(this, 2);
            atn::EffectManager::instance_->PlayEfp(mEfpOn, mPosition, mRotation, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        if (atn::EffectManager::instance_->GroupCheck(this, 4) != 0) {
            atn::EffectManager::instance_->GroupClear(this, 4, 1);
        }
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->mRefuseSilent = 0;
        }
        mSoundHandle.Stop(15, 0);
        mSoundHandle = atn::SE::Play(sPointSe[0], mPosition, 0.3f, 0, -1);
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->mRefuseSilent = 1;
        }
        break;
    case STATE_ATTRACT:
        if (mIsPlayerNear != 0) {
            if (GameTask::instance_ != 0 && !GameTask::instance_->IsBattle() && SetConfig::instance_->mAutoSave != 0) {
                GameTask::instance_->StartAutoSave();
            }
            mState = param->mState;
            atn::SE::Play(sPointSe[1], mPosition, 1.0f, 0, -1);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mEfpAttract, mPosition, mRotation, 1.0f);
        }
        break;
    case STATE_WAIT:
        mState = param->mState;
        if (atn::EffectManager::instance_->GroupCheck(this, 2) != 0) {
            atn::EffectManager::instance_->GroupClear(this, 2, 1);
        }
        if (atn::EffectManager::instance_->GroupCheck(this, 4) == 0) {
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::eff::nbEffGroup(this, 4);
            atn::EffectManager::instance_->PlayEfp(mEfpWait, mPosition, mRotation, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        mSoundHandle.Stop(15, 0);
        break;
    }
    return mState;
}

bool AttractHatePoint::IsActive() {
    if (Config::instance_->mIsDemo != 0) {
        return false;
    }
    return mState >= STATE_READY && mPoint->mEnable != 0;
}

void AttractHatePoint::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

void AttractHatePoint::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* sub = mFolder.CreateFolder(folder, name);
    sub->AddInt("state", &mState, 0, 99, 1, 0, 0);
    sub->AddFloat("check_radius", &mCheckRadius, 0.0f, 1000.0f, 0.1f, 0, 0);
}

}  // namespace gmk
