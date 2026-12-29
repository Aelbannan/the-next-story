#include "gmk/SavePoint.h"

#include "ChaseManager.h"
#include "Config.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MindowsFolder.h"
#include "atn/NandManager.h"
#include "atn/SE.h"

#include <math.h>
#include <string.h>

namespace gmk {

SavePoint* SavePoint::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) SavePoint(parent, id, no);
    }
    return 0;
}

SavePoint* SavePoint::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        SavePoint* gimmick =
            new (MEMORY_TAG_12, "", "", 0) SavePoint(parent, point->mGimmickId + point->mIntParams[0], point->mNo);
        if (gimmick != 0) {
            gimmick->SetPosition(point->mPosition);
            gimmick->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
            gimmick->SetScale(atn::Vector3(1.0f, 1.0f, 1.0f));
            gimmick->mPoint = point;
        }
        return gimmick;
    }
    return 0;
}

SavePoint::~SavePoint() {
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
    }
}

bool SavePoint::Query() {
    return CheckCommonState() == 0;
}

void SavePoint::Start() {
    if (Config::instance_->mNoSave != 0) {
        return;
    }
    ClearCommands();
    UpdateModelBase(mModel, 1);
    ScriptParam param(STATE_OPEN);
    if (mLocData == 1) {
        param.mState = STATE_CLOSED;
    }
    ScriptTrigger(&param);
}

void SavePoint::Execute() {
    if (Config::instance_->mNoSave != 0) {
        return;
    }
    int prevEnabled = mIsEnabled;
    mIsEnabled = 1;
    if (mPoint != 0 && mPoint->mEnable == 0) {
        mIsEnabled = 0;
    }
    if (GameTask::instance_ != 0) {
        if (GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
            mIsEnabled = 0;
        }
        if ((GameTask::instance_->GetCamera().mCamera.GetPosition() - mPosition).GetSquareLength() >= 300.0f * 300.0f) {
            mIsEnabled = 0;
        }
        if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
            mIsEnabled = 0;
        }
    }
    if (mIsEnabled == 0) {
        if (atn::EffectManager::instance_ != 0 && atn::EffectManager::instance_->GroupCheck(this, 0) != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        return;
    }
    if (prevEnabled == 0) {
        int prevFollowsBattle = mFollowsBattle;
        ScriptParam param(mState);
        ScriptTrigger(&param);
        mFollowsBattle = prevFollowsBattle;
    }
    if (mState >= STATE_CLOSED && mState <= STATE_NEAR) {
        if (GameTask::instance_ != 0 && mFollowsBattle != 0) {
            if (GameTask::instance_->IsBattle() || GameTask::instance_->mIsDungeonFinished != 0) {
                if (IsActive()) {
                    ScriptParam param(STATE_CLOSED);
                    ScriptTrigger(&param);
                    mFollowsBattle = 1;
                }
            } else {
                if (!IsActive()) {
                    ScriptParam param(STATE_OPEN);
                    ScriptTrigger(&param);
                    mFollowsBattle = 1;
                }
            }
        }
    }
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0) {
        float sqDist = (player->GetPosition() - mPosition).GetSquareLength();
        if (mState == STATE_CLOSED) {
            if (sqDist < 8.0f * 8.0f) {
                if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle()) {
                    GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_NO_SAVE_IN_BATTLE);
                }
            }
        } else if (mState >= STATE_OPEN) {
            float sqDist2 = (player->GetPosition() - mPosition).GetSquareLength();
            if (mState == STATE_OPEN) {
                if (sqDist2 < mNearRadius * mNearRadius) {
                    ScriptParam param(STATE_NEAR);
                    ScriptTrigger(&param);
                }
            } else if (mState == STATE_NEAR) {
                if (sqDist2 >= mNearRadius * mNearRadius) {
                    mNearTimer -= 1.0f / 45.0f;
                }
                if (mNearTimer <= 0.0f) {
                    ScriptParam param(STATE_OPEN);
                    ScriptTrigger(&param);
                }
            }
            if (sqDist2 < 20.0f * 20.0f && GameTask::instance_ != 0 &&
                GameTask::instance_->FindUsableGimmick() == this) {
                if (mIsTargeted == 0) {
                    mIsTargeted = 1;
                    atn::SE::Play("SE_UICOM_024", 1.0f, 0, -1);
                }
            } else if (mIsTargeted != 0) {
                mIsTargeted = 0;
            }
        }
    }
    UpdateModelBase(mModel, 1);
}

bool SavePoint::IsActive() {
    return mState >= STATE_OPEN && mIsEnabled != 0;
}

void SavePoint::Draw() {
    if (Config::instance_->mDrawMap == 0) {
        return;
    }
    if (Config::instance_->mNoSave != 0) {
        return;
    }
    mModel.DrawRegister();
}

bool SavePoint::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    for (int i = 0; i < 3; i++) {
        if (mEfp[i].IsLoading()) {
            return true;
        }
    }
    return false;
}

void SavePoint::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int efpIndex = 0;
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
            } else if (strcmp(token, "EFP") == 0) {
                if (efpIndex < 3) {
                    mEfp[efpIndex++].LoadRequest(csv.GetNextCell());
                }
            }
        }
    } while (csv.NextLine());
}

void SavePoint::ParseFileAfterLoad() {}

inline void SavePoint::PlayEffect(const atn::EfpFile& efp) {
    if (atn::EffectManager::instance_ != 0) {
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::EffectManager::instance_->PlayEfp(efp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }
}

int SavePoint::ScriptTrigger(ScriptParam* param) {
    if (Config::instance_->mNoSave != 0) {
        return 0;
    }
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_CLOSED:
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
        }
        PlayEffect(mEfp[param->mState]);
        mFollowsBattle = 0;
        break;
    case STATE_OPEN:
        if (mState == STATE_CLOSED) {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, 0, 0);
            }
        } else {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, 0, 1);
            }
        }
        PlayEffect(mEfp[param->mState]);
        mFollowsBattle = 1;
        mNearTimer = 0.0f;
        break;
    case STATE_NEAR:
        if (mState == STATE_CLOSED) {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, 0, 0);
            }
        } else {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, 0, 1);
            }
        }
        PlayEffect(mEfp[param->mState]);
        mNearTimer = 1.0f;
        break;
    }
    mState = param->mState;
    return mState;
}

void SavePoint::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool SavePoint::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (!IsActive() || isDisabled != 0) {
        return false;
    }
    int error;
    if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
        return false;
    }
    if ((mPosition - position).GetSquareLength() < 8.0f * 8.0f) {
        if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(TUTORIAL_SAVE_POINT) == 0) {
            GameTask::instance_->SetGlobalFlag(TUTORIAL_SAVE_POINT, 1, 0);
        }
        return true;
    }
    return false;
}

void SavePoint::Operate(CharaTask* chara) {
    if (GameTask::instance_ != 0) {
        GameTask::instance_->OpenSaveLoadMenu(1);
        atn::SE::Play("SE_UICOM_049", 1.0f, 0, -1);
    }
}

void SavePoint::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddBool("isShow", &mVisible, 0, 0);
}

}  // namespace gmk
