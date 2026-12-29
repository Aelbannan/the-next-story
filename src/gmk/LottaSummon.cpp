#include "gmk/LottaSummon.h"
#include "BattleTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"

#include <float.h>
#include <math.h>
#include <string.h>

namespace gmk {

LottaSummon* LottaSummon::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) LottaSummon(parent, id, no);
    }
    return 0;
}

LottaSummon* LottaSummon::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        LottaSummon* gimmick = new (MEMORY_TAG_12, "", "", 0) LottaSummon(parent, point->mGimmickId, point->mNo);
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

LottaSummon::~LottaSummon() {
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
    }
}

bool LottaSummon::Query() {
    return CheckCommonState() == 0;
}

void LottaSummon::Start() {
    ClearCommands();

    ScriptParam param(STATE_READY);
    if (mLocData == 1) {
        param.mState = STATE_OFF;
    }
    ScriptTrigger(&param);
}

void LottaSummon::Execute() {
    if (mPoint != 0) {
        int active = mPoint->mEnable;
        if (active == 0 && mIsEnabled != 0) {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, 0, 1);
            }
        }
        if (active != 0 && mIsEnabled == 0) {
            ScriptParam param(mState);
            ScriptTrigger(&param);
        }
        mIsEnabled = active;
    }
    if (mIsEnabled == 0) {
        return;
    }

    switch (mState) {
    case STATE_OFF:
    case STATE_READY:
        if (mChara != 0) {
            int ctrlMode = mChara->GetCtrlMode();
            int subMode = mChara->GetCtrlModeSub();
            if (!(ctrlMode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_DIVE)) {
                GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
                if (scene != 0) {
                    atn::Vector3 pos;
                    atn::Vector3 rot;
                    if (scene->GetNpcSetPoint(mChara, &pos, &rot) != 0) {
                        mChara->SetPosition(pos);
                        mChara->SetRotation(rot);
                    }
                }
                mChara = 0;
            }
        }
        if (mState == STATE_READY) {
            mIsPlayerNear = 0;
            PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
            if (player != 0) {
                if ((player->GetPosition() - mPosition).GetSquareLength() < 16.0f * 16.0f) {
                    if (GameTask::instance_ != 0) {
                        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_BLUE_SUMMON_CIRCLE);
                    }
                    if (!player->GetCrouch() && !player->IsHidingAtSide() && !player->GetHide()) {
                        GameUI* ui = GameUI::instance_;
                        GameUI::IconInfo help;
                        help.mAction = GameUI::IconInfo::ICON_SUMMON_ENEMY;
                        ui->mButtonLHelp = help;
                        mIsPlayerNear = 1;
                    }
                }
            }
        }
        break;

    case STATE_SUMMON:
        if (mChara != 0) {
            int ctrlMode = mChara->GetCtrlMode();
            int subMode = mChara->GetCtrlModeSub();
            if (!(ctrlMode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_DIVE)) {
                mState = STATE_SUMMONED;
            }
        }
        if (mBlowTimer > 0) {
            if (--mBlowTimer <= 0) {
                if (PlayerManager::instance_ != 0) {
                    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                         player = player->GetNext()) {
                        if (player->IsLiving()) {
                            atn::Vector3 dir = player->GetPosition() - mPosition;
                            float sqLen = dir.GetSquareLength();
                            if (!(sqLen >= 16.0f * 16.0f)) {
                                if (!(fabsf(sqLen) < FLT_EPSILON) && sqLen > 2.0f * 2.0f) {
                                    dir.Normalize();
                                } else {
                                    dir = -player->GetDirection();
                                }
                                player->StartPushedDown(dir, 1, 0, 0);
                            }
                        }
                    }
                }
            }
        }
        break;
    }
}

void LottaSummon::Draw() {}

bool LottaSummon::IsLoadingResource() {
    for (int i = 0; i < 5; i++) {
        if (mEfp[i].IsLoading()) {
            return true;
        }
    }
    return false;
}

void LottaSummon::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int index = 1;
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "EFP") == 0) {
                if (index < 5) {
                    mEfp[index++].LoadRequest(csv.GetNextCell());
                }
            }
        }
    } while (csv.NextLine());
}

void LottaSummon::ParseFileAfterLoad() {}

int LottaSummon::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }

    switch (param->mState) {
    case STATE_OFF:
    case STATE_READY:
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
        }
        {
            atn::EfpFile& efp = mEfp[param->mState];
            if (atn::EffectManager::instance_ != 0) {
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                atn::EffectManager::instance_->PlayEfp(efp, mPosition, mRotation, 1.0f);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        }
        if (mChara != 0) {
            mChara->StartBackStep(mPosition - atn::Vector3(0.0f, 50.0f, 0.0f), 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->PlayWarpEfp(mChara, mChara->GetModel());
            }
        }
        break;

    case STATE_SUMMON:
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
        }
        {
            atn::EfpFile& efp = mEfp[param->mState];
            if (atn::EffectManager::GetInstance() != 0) {
                atn::eff::nbEffGroup(this, 1);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                atn::EffectManager::instance_->PlayEfp(efp, mPosition, mRotation, 1.0f);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        }
        if (atn::EffectManager::instance_ != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::EffectManager::instance_->PlayEfp(mEfp[4], mPosition, mRotation, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        if (mPoint != 0) {
            mChara = NpcManager::instance_ != 0 ? NpcManager::instance_->FindByScriptId(mPoint->mIntParams[0]) : 0;
            if (mChara != 0) {
                mChara->SetPosition(mPosition - atn::Vector3(0.0f, 50.0f, 0.0f));
                mChara->SetRotation(mRotation);
                mChara->GetModel()->SetMotion(0, MOTION_ID::CH_WTN01, 0.0f, 1, 0, 0.1f, 1);
                mChara->StartBackStep(mPosition, 0);
                if (BattleTask::instance_ != 0) {
                    BattleTask::instance_->PlayWarpEfp(mChara, mChara->GetModel());
                }
                mBlowTimer = 5;
            }
        }
        break;

    case STATE_SUMMONED:
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
        }
        {
            atn::EfpFile& efp = mEfp[param->mState];
            if (atn::EffectManager::GetInstance() != 0) {
                atn::eff::nbEffGroup(this, 1);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                atn::EffectManager::instance_->PlayEfp(efp, mPosition, mRotation, 1.0f);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        }
        if (mChara != 0) {
            mChara->SetPosition(mPosition);
            mChara->SetRotation(mRotation);
        }
        break;
    }

    mState = param->mState;
    return mState;
}

void LottaSummon::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

void LottaSummon::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddBool("isShow", &mVisible, 0, 0);
}

bool LottaSummon::IsActive() {
    return mState == STATE_READY && mIsEnabled != 0 && mIsPlayerNear != 0;
}

}  // namespace gmk
