#include "gmk/Cannonball.h"
#include "ApplySkill.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "GameUI.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Database.h"
#include "gmk/DropItem.h"

#include <stdlib.h>
#include <string.h>

namespace gmk {

static const char* const sSeNames[3] = {
    "SE_BTCOM_036",
    "SE_BTCOM_037",
    "SE_BTCOM_038",
};

Cannonball* Cannonball::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Cannonball(parent, point);
    }
    return 0;
}

Cannonball::Cannonball(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mModel(1, 32),
      mPoint(point),
      mCarrier(0),
      mIgnoreColli(0),
      mTimer(0),
      mHitEnabled(1),
      mExplodeTime(0),
      mExplodeSkill(0),
      mResetParam(0),
      mDropItem(0),
      mUserPlayerId(0xFF),
      mPendingMessage(-1) {
    mState = STATE_INIT;
    mHelpAction = GameUI::IconInfo::ICON_TALK;
    if (point->mGimmickId % 1000 == 1) {
        mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_BUG;
    } else {
        mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_LIFT;
    }
    if (mPoint->mIntParams[1] > 0) {
        mDropItem = DropItem::SetTask(this, 18000, mNo + 7000);
        mDropItem->SetTaskPause(1);
        mDropItem->SetPosition(mPoint->mPosition);
        mDropItem->SetRotation(atn::Vector3(0.0f, mPoint->mRotationY, 0.0f));
        mDropItem->Slot24(mPoint->mIntParams[1], 0);
    }
}

bool Cannonball::Query() {
    if (CheckCommonState() == 0 && !mEfpExplode.IsLoading() && !mEfpCarry.IsLoading() && IsChildTaskAllQueried()) {
        mState = STATE_SET;
        if (mDropItem != 0) {
            mDropItem->SetTaskPause(0);
            mDropItem->FreezeTask();
        }
        return true;
    }
    return false;
}

bool Cannonball::IsLoadingResource() {
    return mModel.IsLoading() != 0;
}

void Cannonball::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                char name[256];
                strcpy(name, csv.GetNextCell());
                mModel.AddLod(name, 0, atn::atof(csv.GetNextCell()));
            } else if (strcmp(token, "EFP") == 0) {
                char* explodeEfp = csv.GetNextCell();
                if (explodeEfp[0] != '\0') {
                    mEfpExplode.LoadRequest(explodeEfp);
                }
                char* carryEfp = csv.GetNextCell();
                if (carryEfp[0] != '\0') {
                    mEfpCarry.LoadRequest(carryEfp);
                }
            }
        }
    } while (csv.NextLine());
}

void Cannonball::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "EXPLODE_PARAM") == 0) {
                mExplodeTime = atoi(csv.GetNextCell());
                mExplodeSkill = atoi(csv.GetNextCell());
                if (MP::Manager2::Instance() != 0 && mExplodeSkill == db::SKILL_ID_CANNONBALL) {
                    mExplodeSkill = db::SKILL_ID_ONLINE_CANNONBALL;
                }
            } else if (strcmp(token, "RESET_PARAM") == 0) {
                mResetParam = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void Cannonball::Start() {
    ScriptParam param(STATE_SET);
    ScriptTrigger(&param);
}

void Cannonball::Execute() {
    if (mPoint->mEnable == 0) {
        return;
    }
    if (GameTask::Order() != 0) {
        switch (GameTask::Order()->GetState()) {
        case GameTask::STATE_EVENT:
        case GameTask::STATE_LEARN_RESULT:
        case GameTask::STATE_MP_RESULT:
        case GameTask::STATE_MP_RESULT_LATE:
            if (GetVisible()) {
                ScriptParam param(STATE_EXPLODED);
                ScriptTrigger(&param);
                mTimer = 0;
            }
            return;
        }
    }
    if (mState == STATE_EXPLODED && mVisible == 0 && mDropItem == 0) {
        mTimer--;
        if (MP::Manager2::Instance() != 0 && !MP::Manager2::Instance()->IsHost()) {
            mTimer = mTimer > 2 ? mTimer : 2;
        }
        if (mTimer <= 0) {
            mVisible = 1;
            Start();
        } else {
            return;
        }
    }
    switch (mState) {
    case STATE_THROWN:
    case STATE_SHOT:
    case STATE_CARRIED:
        if (mExplodeTime > 0 || mState == STATE_SHOT) {
            mTimer--;
        } else {
            mTimer = 999;
        }
        if (mTimerSound.HasCore()) {
            mTimerSound.SetPosition(mPosition);
        } else if (mTimer < 150) {
            mTimerSound = atn::SE::Play(sSeNames[1], mPosition, 1.0f, 0, -1);
        }
        if (GameTask::Order() != 0 && GameTask::Order()->GetCurrentMap() != 0 &&
            GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LIZARD_HIDEOUT &&
            GameTask::Order()->GetCurrentMap()->GetMapSubId() == 3 && mState == STATE_CARRIED && mTimer <= 180) {
            mTimer = 180;
        }
        if (mCarrier != 0 && mCarrier->GetRemote()) {
            mTimer = mTimer > 2 ? mTimer : 2;
        }
        if (mTimer <= 0) {
            if (mState == STATE_CARRIED) {
                Explode(mPosition, PlayerManager::Order()->GetLeader(), 1);
            } else if (mState == STATE_SHOT) {
                Explode(mPosition, PlayerManager::Order()->GetLeader(), 1);
            } else {
                Explode(mPosition, PlayerManager::Order()->GetLeader(), 0);
            }
            return;
        }
        break;
    }
    if (mCarrier != 0) {
        const CharaTask* chara = mCarrier;
        atn::Matrix3x4 mtx(*chara->GetModel()->GetNodeMatrix("rightwepoint"));
        mtx.RotateZ(-1.5707964f);
        mModel.SetMatrix(mtx);
        mPosition = mModel.GetMatrix().GetTranslation();
    } else {
        if (mState == STATE_DROPPED) {
            mFallSpeed += Config::Order()->GetGravity();
            mPosition.y += mFallSpeed;
            atn::Vector3 start(mPosition);
            start.y += 10.0f;
            atn::Vector3 hit;
            if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&hit, start, mPosition,
                                                                      atn::ColliAttribute::FLAG_PASS_PLAYER |
                                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                mState = STATE_ON_GROUND;
                SetUserPlayerId(0xFF);
                mPosition = hit;
            }
        } else if (mState == STATE_THROWN) {
            atn::Vector3 prevPos(mPosition);
            mVelocity.y += Config::Order()->GetGravity();
            prevPos -= mVelocity;
            mPosition += mVelocity;
            atn::Vector3 unused;
            unsigned int mask = 2;
            if (mPoint->mIntParams[0] == 1) {
                mask |= atn::ColliList::QUERY_NO_CHARA;
            }
            atn::ColliResult entry;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, prevPos, mPosition, mask, mIgnoreColli, 0)) {
                if (mPoint->mIntParams[0] == 1) {
                    if (entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) < 0.70710677f) {
                        atn::Vector3 normalVelocity = entry.mNormal.Dot(mVelocity) * entry.mNormal;
                        atn::Vector3 slideVelocity = mVelocity - normalVelocity;
                        mVelocity = (-normalVelocity) * 0.5f + slideVelocity * 0.2f;
                        mPosition = entry.mContact + entry.mNormal;
                    } else if (mHitEnabled != 0) {
                        TriggerExplosion(entry.mContact);
                        return;
                    }
                } else if (mHitEnabled != 0) {
                    Explode(entry.mContact, PlayerManager::Order()->GetLeader(), 0);
                    return;
                }
            }
            if (mPosition.y - mPoint->mPosition.y < -500.0f) {
                Explode(mPosition, PlayerManager::Order()->GetLeader(), 0);
                return;
            }
            mIgnoreColli = 0;
            mRotation = atn::GetRotationFromDirection(mVelocity.GetNormalize());
            mRotation.x += 1.5707964f;
        } else if (mState == STATE_SHOT) {
            atn::Vector3 prevPos(mPosition);
            mPosition += mVelocity;
            mVelocity.y += Config::Order()->GetGravity() * 1.5f;
            mRotation = atn::GetRotationFromDirection(mVelocity.GetNormalize());
            mRotation.x += 1.5707964f;
        } else if (mState == STATE_MINE) {
            if (MP::Manager2::Instance() == 0 || MP::Manager2::IsHostInstance()) {
                for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                     player = player->GetNext()) {
                    if (player->IsLiving()) {
                        atn::Vector3 diff = player->GetPosition() - mPosition;
                        float r = player->GetColliCapsule()->GetShape().mRadius;
                        r += 1.0f;
                        if (diff.GetSquareLength() < r * r) {
                            Explode(mPosition, 0, 0);
                        }
                    }
                }
                for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0;
                     enemy = enemy->GetNext()) {
                    if (enemy->IsLiving()) {
                        atn::Vector3 diff = enemy->GetPosition() - mPosition;
                        float r = enemy->GetColliCapsule()->GetShape().mRadius;
                        r += 8.0f;
                        if (diff.GetSquareLength() < r * r) {
                            Explode(mPosition, 0, 0);
                        }
                    }
                }
            }
        }
        atn::Matrix3x4 mtx = atn::TransMatrix(mPosition);
        mtx.Rotate(mRotation);
        mModel.SetMatrix(mtx);
    }
    mModel.CalcMatrixStack(0);
}

void Cannonball::Draw() {
    if (mPoint->mEnable == 0) {
        return;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() >= GameTask::STATE_EVENT &&
        GameTask::instance_->GetState() <= GameTask::STATE_MP_RESULT_LATE) {
        return;
    }
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

int Cannonball::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    if (param->mIsRemote == 1 && param->mState == STATE_THROWN && param->mState == mState) {
        return 0;
    }
    if (MP::Manager2::Instance() != 0 && !MP::Manager2::Instance()->IsHost() && param->mState == STATE_SET) {
        mVisible = 1;
    }
    mState = param->mState;
    mCarrier = param->mChara;
    switch (mState) {
    case STATE_SET:
        mVisible = 1;
        mCarrier = 0;
        mPosition = mPoint->mPosition;
        mRotation.Set(0.0f, mPoint->mRotationY, 0.0f);
        mHitEnabled = 1;
        mPendingMessage = -1;
        mUserPlayerId = 0xFF;
        if (mDropItem != 0 && mDropItem->IsActive()) {
            mDropItem->FreezeTask();
            EventHookList::GetInstance()->SetEnabled(0);
            ScriptParam dropParam(6);
            mDropItem->ScriptTrigger(&dropParam);
            EventHookList::GetInstance()->SetEnabled(1);
        }
        break;
    case STATE_CARRIED: {
        bool isLizardHideout3 = false;
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
            GameTask::instance_->GetCurrentMap()->GetMapId() == db::DUNGEON_LIZARD_HIDEOUT &&
            GameTask::instance_->GetCurrentMap()->GetMapSubId() == 3) {
            isLizardHideout3 = true;
        }
        mTimer = mExplodeTime;
        if (mTimer > 0 && !isLizardHideout3) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfpCarry, &mModel, 1.0f);
        }
        if (mId % 1000 != 1) {
            atn::SE::Play(sSeNames[0], mPosition, 1.0f, 0, -1);
        }
        if (mId % 1000 != 1 && GameTask::instance_ != 0) {
            if (mId % 1000 == 3) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_DAZE_CANNONBALL);
            } else {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_CANNONBALL);
            }
        }
        mIgnoreColli = mCarrier != 0 ? mCarrier->GetColliCapsule() : 0;
        break;
    }
    case STATE_DROPPED:
        mCarrier = 0;
        if (param->mIsRemote == 1) {
            if (param->mChara != 0) {
                param->mChara->ReleaseCannonball();
            }
            mPosition = param->mPosition;
        }
        mTimer = 0;
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        mTimerSound.Stop(10, 0);
        mIgnoreColli = 0;
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mUserPlayerId = 0xFF;
        break;
    case STATE_THROWN: {
        mCarrier = 0;
        mThrowTarget = param->mPosition;
        atn::Vector3 dir = mThrowTarget - mPosition;
        dir.y = 0.0f;
        float dist = dir.GetLength();
        float speed = 5.0f;
        float time = dist / speed;
        float dy = mPosition.y - mThrowTarget.y;
        float gravity = Config::instance_->GetGravity();
        float speedY = time * (-0.5f * gravity) - dy / time;
        dir.Normalize();
        dir.x *= speed;
        dir.y = speedY;
        dir.z *= speed;
        mVelocity = dir;
        atn::SE::Play(sSeNames[2], mPosition, 1.0f, 0, -1);
        if (param->mIsRemote == 1) {
            mHitEnabled = 0;
        }
        break;
    }
    case STATE_SHOT: {
        mCarrier = 0;
        mTimer = param->mValue0;
        mThrowTarget = param->mPosition;
        float time = (float)mTimer;
        mVelocity = (mThrowTarget - mPosition) / time;
        mVelocity.y -= 0.5f * (time * (1.5f * Config::instance_->GetGravity()));
        atn::SE::Play(sSeNames[2], mPosition, 1.0f, 0, -1);
        break;
    }
    case STATE_MINE:
        mPosition = param->mPosition;
        mHitEnabled = 1;
        mUserPlayerId = 0xFF;
        mTimerSound.Stop(10, 0);
        break;
    case STATE_EXPLODED:
        mVisible = 0;
        mTimer = mResetParam;
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
        mTimerSound.Stop(10, 0);
        break;
    }
    mFallSpeed = 0.0f;
    if (param->mIsRemote != 1 && mState == STATE_DROPPED) {
        param->mPosition = mPosition;
    }
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return mState;
}

bool Cannonball::IsActive() {
    return mPoint->mEnable != 0 && mCarrier == 0 && mVisible != 0;
}

void Cannonball::Operate(CharaTask* chara) {
    if (chara == 0) {
        return;
    }
    if (chara->HasCannonball()) {
        chara->ReleaseCannonball();
    } else {
        chara->StartCannonLift(this);
    }
}

float Cannonball::GetExplodeRadius() const {
    if (mExplodeSkill > 0) {
        const db::Skill* skill = db::GetSkill(mExplodeSkill);
        if (skill != 0) {
            return skill->mEffect.mRadius;
        }
    }
    return 10.0f;
}

void Cannonball::Explode(const atn::Vector3& pos, CharaTask* attacker, int ignoreTargetType) {
    if (mExplodeSkill > 0) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mEfpExplode, pos, atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f);
        const db::Skill* skill = db::GetSkill(mExplodeSkill);
        if (mHitEnabled != 0) {
            if (skill->mLaunchKind == db::SkillBase::LAUNCH_PLACE) {
                if (attacker != 0) {
                    Battle::ApplyResult result;
                    Battle::ApplySkillGround(&result, skill, attacker, pos, atn::constant::VEC3_ZERO, 0);
                }
            } else {
                BattleTask::instance_->SetDisableSP(1);
                BattleTask* battle = BattleTask::instance_;
                battle->Explode(attacker, skill, battle->GetHitId(), pos, atn::Vector3(0.0f, 0.0f, 0.0f), 0.0f,
                                ignoreTargetType, 30, -1, -1, 1.0f);
                BattleTask::instance_->SetDisableSP(0);
            }
        }
        ScriptParam param(STATE_EXPLODED);
        ScriptTrigger(&param);
    } else {
        ScriptParam param(STATE_DROPPED);
        ScriptTrigger(&param);
    }
    mRotation.x = 0.0f;
    mRotation.z = 0.0f;
    mTimerSound.Stop(10, 0);
    mUserPlayerId = 0xFF;
    if (mDropItem != 0 && mDropItem->IsFreezeTask()) {
        mDropItem->MeltTask();
        mDropItem->SetPosition(pos - mVelocity);
        mDropItem->SetRotation(mRotation);
        EventHookList::GetInstance()->SetEnabled(0);
        ScriptParam param(3);
        mDropItem->ScriptTrigger(&param);
        EventHookList::GetInstance()->SetEnabled(1);
    }
}

void Cannonball::TriggerExplosion(const atn::Vector3& pos) {
    if (mExplodeSkill > 0) {
        ScriptParam param;
        param.mChara = mCarrier;
        param.mState = STATE_MINE;
        param.mPosition = pos - mVelocity.GetNormalize() * 1.5f;
        ScriptTrigger(&param);
    }
    mTimerSound.Stop(10, 0);
}

bool Cannonball::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (IsActive() && isDisabled == 0) {
        if (mState == STATE_SET || mState == STATE_MINE || mState == STATE_ON_GROUND) {
            atn::Vector3 diff = mPosition - position;
            if (diff.GetSquareLength() > 625.0f) {
                return false;
            }
            return !(diff.GetNormalize().Dot(direction) < 0.25881904f);
        }
    }
    return false;
}

void Cannonball::SetGimmickState(int state) {
    ScriptParam param(state);
    if (state != 1 && state != 8) {
        param.mState = STATE_SET;
    }
    ScriptTrigger(&param);
}

atn::Model* Cannonball::GetCurrentModel() {
    return &mModel;
}

Cannonball::~Cannonball() {}

}  // namespace gmk
