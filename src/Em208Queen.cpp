#include "Em208Queen.h"

#include <macros.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "atn/ColliBase.h"
#include "atn/ColliSphere.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "boost/function.hpp"
#include "db/Database.h"
#include "db/Skill.h"
#include "gmk/Cannonball.h"
#include "gmk/ScriptParam.h"

// Points that the tackle can go to.
static const int sTacklePoints[] = {601, 602, 603, 604, 605, 606, 607, 608};
static const int TACKLE_POINT_COUNT = sizeof(sTacklePoints) / sizeof(sTacklePoints[0]);

// Place of the mouth when it catches, from the position of the queen.
static const atn::Vector3 sCatchOffset(3.882f, 98.679f, 10.846f);

// Is it one of the two skills that make the queen drop the character in its mouth?
static inline bool IsDropSkill(const db::Skill* skill) {
    return skill->mId == db::SKILL_ID_CANNONBALL || skill->mId == db::SKILL_ID_CANNONBALL_UNDERGROUND_QUEEN;
}

inline void Em208Queen::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em208Queen::SetAction(int mode) {
    ResetAction();
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

// Starts ACTION_MODE_ROAR.
inline void Em208Queen::StartRoar() {
    ResetAction();
    mActionMode = ACTION_MODE_ROAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
}

// Starts ACTION_MODE_CATCH and turns to the target.
inline void Em208Queen::StartCatch() {
    ResetAction();
    mActionMode = ACTION_MODE_CATCH;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 direction(mTarget->GetPosition().x - mPosition.x, 0.0f, mTarget->GetPosition().z - mPosition.z);
    mRotation = atn::GetRotationFromDirection(direction);
    GameTask::instance_->SetLocalFlag(93, 2);
}

Em208Queen::Em208Queen(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId),
      mActionState(0),
      mActionTimer(0),
      mHungry(1),
      mHpLimitCount(0),
      mHpLimitReached(0),
      mNowHungryRate(0.0f),
      mMouthChara(0),
      mHasCannonball(0),
      mMouthGimmick(0),
      mTackleCount(0),
      mTacklePointId(-1),
      mUnk1514(0),
      mJumpCount(0),
      mJumpCountMax(1),
      mJumpMove(0.0f, 0.0f, 0.0f),
      mJumpCheckWall(1),
      mDebugDisp(0),
      mHungryJump(0.2f),
      mHungryTackle(0.4f) {
    mBoss = 1;
    mUiPointSlash = atn::D2A_Task::SetTask(this, "ui_point_slash.d2a", 0);
    mUiPointSlash->SetTaskPause(1);
}

Em208Queen::~Em208Queen() {}

bool Em208Queen::Query() {
    bool ready = true;
    if (IsLoading() || (mGimmick != 0 && !mGimmick->IsQueriedTask()) || !IsChildTaskAllQueried()) {
        ready = false;
    }
    if (ready) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        atn::MindowsFolder* folder = mMindows.CreateFolder("em208");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        folder->AddFloat("Hungry_Jump", &mHungryJump, 0.0f, 1.0f, 0.1f, 0, 0);
        folder->AddFloat("Hungry_Tackle", &mHungryTackle, 0.0f, 1.0f, 0.1f, 0, 0);
        folder->AddFloat("NowHungryRate", &mNowHungryRate, 0.0f, 1.0f, 0.1f, 0, 0);
        mHungry = 1;
        mNowHungryRate = 0.0f;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        mUiPointSlash->SetTaskPause(0);
        mUiPointSlash->FreezeTask();
        mUiPointSlash->SetLoop(0);
        mPointMove.SetMovePointType(1);
        return true;
    }
    return false;
}

// ACTION_MODE_ROAR, roars and starts a skill.
inline void Em208Queen::UpdateRoar() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ClearBufferedSkills();
        SetAction(ACTION_MODE_WAIT);
    } else if (mActionTimer == 50) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_UNDERGROUND_QUEEN_ROAR);
        atn::Vector3 position(-450.0f, 0.0f, -1100.0f);
        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(607);
        if (point != 0) {
            position = point->mPosition;
        }
        SkillEffectManager::instance_->Play(skill, this, this, position, atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f,
                                            0);
    }
}

// ACTION_MODE_EAT, eats for two seconds.
inline void Em208Queen::UpdateEat() {
    if (mActionTimer >= 120) {
        if (mMouthChara != 0 && !mMouthChara->IsEnemy()) {
            BattleTask::instance_->RemoveDamageHate(this, mMouthChara, 1);
            if (mMouthChara->GetModel()->GetMotionNo(0) != MOTION_ID::CH_IOA08A &&
                mMouthChara->GetModel()->GetMotionNo(0) != MOTION_ID::CH_IOA08B) {
                ResetAction();
                mActionMode = ACTION_MODE_BITE;
                SetControlMode(CONTROL_MODE_ACTION);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
            } else if (mHasCannonball == 0) {
                ResetAction();
                mActionMode = ACTION_MODE_SPIT_OUT;
                SetControlMode(CONTROL_MODE_ACTION);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK03D, 0.0f, 0, 0, 0.1f, 1);
            }
        } else {
            ResetAction();
            mActionMode = ACTION_MODE_SWALLOW;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
        }
    }
}

void Em208Queen::Execute() {
    if (mActionMode == ACTION_MODE_TACKLE) {
        mTurnRate = 1.0f / 6.0f;
    } else {
        mTurnRate = 0.1f;
    }
    mPrevTarget = mTarget;
    mTarget = mAIData.mTarget;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_JUMP:
            UpdateJump();
            break;
        case ACTION_MODE_ROAR:
            UpdateRoar();
            break;
        case ACTION_MODE_CATCH:
            UpdateCatch();
            break;
        case ACTION_MODE_EAT:
            UpdateEat();
            break;
        case ACTION_MODE_SWALLOW:
            UpdateSwallow();
            break;
        case ACTION_MODE_SPIT_OUT:
            UpdateSpitOut();
            break;
        case ACTION_MODE_BITE:
            UpdateBite();
            break;
        case ACTION_MODE_DOWN:
            UpdateDown();
            break;
        case ACTION_MODE_TACKLE:
            UpdateTackle();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        default:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
                    if (mPrevTarget != mTarget) {
                        SetControlMode(CONTROL_MODE_ACTION);
                        MoveToChara(mTarget, -1.0f, 0);
                    }
                } else {
                    SetControlMode(CONTROL_MODE_ACTION);
                    MoveToChara(mTarget, -1.0f, 0);
                }
            }
            UpdateMove();
            SelectAttack();
            break;
        }
    }
    UpdateStatus();
    Update();
    if (mActionMode == ACTION_MODE_BITE) {
        mMouthMatrix.SetIdentity();
        mMouthMatrix.RotateY((float)M_PI + mRotation.y);
        mMouthMatrix.SetTranslation(mModel.GetNodeMatrix("eat_point")->GetTranslation());
    } else {
        mMouthMatrix = *mModel.GetNodeMatrix("eat_point");
    }
    if ((mActionMode == ACTION_MODE_SPIT_OUT || mActionMode == ACTION_MODE_BITE) && mActionTimer >= 5) {
        if (mMouthChara != 0) {
            mMouthChara->CalcBaseMatrix();
            mMouthChara->GetModel()->CalcMatrixStack(0);
            mMouthChara->UpdateEquipModels(40.0f);
        }
    }
    mActionTimer++;
}

void Em208Queen::Draw() {
    DrawRegister();
    if (mAIData.mBattleMode != 0) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (mActionMode == ACTION_MODE_EAT && mMouthChara != player) {
            if (mUiPointSlash->IsFreezeTask()) {
                mUiPointSlash->MeltTask();
                mUiPointSlash->SetTimer(0.0f);
                mUiPointSlash->SetPlaying(1);
            }
            if (mIsCannonAimed == 0) {
                mUiPointSlash->SetTimer(2.0f);
            }
            if (mUiPointSlash->IsFinished()) {
                mUiPointSlash->SetTimer(5.0f);
            }
            atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
            position.y += 2.0f;
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
            mUiPointSlash->GetVars().SetVariablePos("base_point", screen.x, 0);
            mUiPointSlash->GetVars().SetVariablePos("base_point", screen.y, 1);
            const wchar_t* text = GameTextList::instance_->GetText(ID_POINT_UI_BOMB);
            if (text != 0) {
                mUiPointSlash->GetVars().SetVariableString("string0001(1)", text);
                mUiPointSlash->GetVars().SetVariableString("string0005(1)", text);
                mUiPointSlash->GetVars().SetVariableString("string0006(1)", text);
            }
        } else if (!mUiPointSlash->IsFreezeTask()) {
            mUiPointSlash->FreezeTask();
        }
    }
    mIsCannonAimed = 0;
}

void Em208Queen::Damaged(AttackInfo& info, int unused) {
    if (info.mAttacker == this) {
        info.mResult.mAmount = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mHitEffectType = -1;
        info.mIsPopupShown = 0;
        info.mIsHateAdded = 0;
        return;
    }
    info.mForce *= 0.0f;
    if (IsDropSkill(info.mSkill) && info.mDamageSphereNo == 1 && mActionMode == ACTION_MODE_EAT) {
        info.mFlags |= AttackInfo::FLAG_CRITICAL | AttackInfo::FLAG_NO_DEFENSE;
    }
    if (mActionMode == ACTION_MODE_DOWN) {
        info.mFlags |= AttackInfo::FLAG_CRITICAL;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em208Queen::DamagedSub(AttackInfo& info) {
    float oldRate = (mStatus.mHP + info.mResult.mAmount) / mStatus.GetMaxHP();
    float rate = mStatus.mHP / mStatus.GetMaxHP();
    float limit = 0.0f;
    switch (mHpLimitCount) {
    case 0:
        limit = 0.7f;
        break;
    case 1:
        limit = 0.4f;
        break;
    default:
        limit = 0.0f;
        break;
    }
    if (rate <= limit && limit < oldRate) {
        mHpLimitReached = 1;
        mHpLimitCount++;
    }
    if (IsDropSkill(info.mSkill) && info.mDamageSphereNo == 1 && mActionMode == ACTION_MODE_EAT) {
        StartDown();
    }
    if (IsDead()) {
        StartDeath();
    }
}

void Em208Queen::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += mCollisionRadius;
    mDamageSpheres.push_back(sphere);
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    sphere.mRadius = 15.0f;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em208Queen::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        mDamageSpheres[0].mPosition = mColliCapsule.GetShape().mStart;
        mDamageSpheres[0].mRadius = mColliCapsule.GetShape().mRadius;
        mDamageSpheres[1].mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    }
}

void Em208Queen::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    atn::Vector3 offset(0.0f, 0.0f, -10.0f);
    offset.Transform(atn::EulerMatrix(mRotation));
    mColliSphere.mCenter = mPosition + mColliOffset + offset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    const atn::Matrix3x4* left = mModel.GetNodeMatrix("leftleg");
    const atn::Matrix3x4* right = mModel.GetNodeMatrix("rightleg");
    start = (left->GetTranslation() + right->GetTranslation()) * 0.5f;
    end = mModel.GetNodeMatrix("neck")->GetTranslation();
    mColliCapsule.Set(start, end, 2.0f * mColliSphere.mRadius);
    mColliCapsule.SetUpright(0);
}

void Em208Queen::ControlMotion() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM &&
        (mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN ||
         mCtrlModeSub == CTRL_SUB_FALL_DEAD || mCtrlModeSub == CTRL_SUB_SWAP_POS ||
                           mCtrlModeSub == CTRL_SUB_ONE_MOTION)) {
        return;
    }
    if (mInertia < 0.01f) {
        mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
    } else {
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_RNN00 && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotionFrame(0, 0.0f);
        }
        mModel.SetMotion(0, MOTION_ID::CH_RNN00, 0.0f, 1, 0, 0.1f, 1);
        if (mActionMode == ACTION_MODE_TACKLE) {
            mModel.SetMotionSpeed(0, 3.5f);
        } else {
            mModel.SetMotionSpeed(0, 1.5f);
        }
    }
}

void Em208Queen::UpdateMove() {
    float speed = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        if (mActionMode == ACTION_MODE_TACKLE) {
            rate *= 3.5f;
            speed = move.GetLength();
        } else {
            rate *= 1.5f;
            if ((mTarget->GetPosition() - mPosition).GetLength() < 35.0f) {
                speed = 0.0f;
            } else {
                speed = move.GetLength();
            }
        }
        if (speed > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        } else {
            rotation = mRotation;
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

void Em208Queen::SelectAttack() {
    CharaTask* chara = mTarget;
    atn::Vector3 target = chara->GetPosition();
    atn::Vector3 direction = target - mPosition;
    float distance = direction.GetLength();
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    if (mHpLimitReached != 0) {
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_SHOUT), mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
        if (mHpLimitCount == 1) {
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_GUTS_UP), mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        } else {
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_GUTS_UP_G), mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        }
        StartRoar();
        mHpLimitReached = 0;
        return;
    }
    if (mTarget != 0) {
        atn::Vector3 rotation = atn::GetRotationFromDirection(direction.GetNormalize());
        float angle = atn::NormalizeDegree(atn::RadToDeg(rotation.y - mRotation.y));  // not used by the game
        if (mHungry == 0) {
            bool jump = true;
            if (mJumpCount >= mJumpCountMax) {
                jump = false;
                mJumpCount = 0;
            }
            if (distance < 35.0f || 100.0f < distance) {
                jump = false;
            }
            if (jump) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_JUMP), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
                StartJump(0, atn::Vector3(0.0f, 0.0f, 0.0f));
                mJumpCount++;
                mNowHungryRate -= mHungryJump;
            } else {
                float rate = mStatus.mHP / mStatus.GetMaxHP();
                if (rate < 0.4f) {
                    mTackleCount = 2;
                } else if (rate < 0.7f) {
                    mTackleCount = 2;
                } else {
                    mTackleCount = 1;
                }
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_DASH), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
                StartTackle(6, 0);
                mNowHungryRate -= mHungryTackle;
            }
        } else if (mHungry == 1) {
            if (mNowHungryRate >= 1.0f) {
                mHungry = 0;
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_RAGE), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
            }
            if (mActionTimer > 45 && distance < 35.0f) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_ESCAPE), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
                StartCatch();
            }
        }
    }
}

void Em208Queen::UpdateJump() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mNowHungryRate <= 0.0f) {
            mHungry = 1;
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_HUNGRY), mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        }
        SetAction(ACTION_MODE_WAIT);
        return;
    }
    if (mModel.GetMotionFrame(0) > 36.0f && mModel.GetMotionFrame(0) <= 56.0f) {
        if (mJumpCheckWall != 0) {
            atn::Vector3 move = mJumpMove;
            move.y += Config::instance_->GetGravity();
            atn::ColliResult entry;
            atn::Sphere sphere = GetColliSphere(mPosition);
            atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                     atn::ColliList::QUERY_ONLY_TREE, &mColliCapsule, 0);
            mPosition = entry.mPosition;
            mPosition -= mColliOffset;
            mPosition.y -= sphere.mRadius;
        } else {
            mPosition += mJumpMove;
        }
    }
    if (mModel.GetMotionFrame(0) >= 56.0f && mModel.GetMotionFrame(0) <= 59.0f) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_UNDERGROUND_QUEEN_JUMP);
        atn::Vector3 position = mPosition;  // not used by the game
        BattleTask::Order()->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
    if (mModel.GetMotionFrame(0) >= 59.0f && mModel.GetMotionFrame(0) <= 65.0f) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_UNDERGROUND_QUEEN_JUMP);
        atn::Vector3 position = mModel.GetNodeMatrix("rightfoot")->GetTranslation();  // not used by the game
        BattleTask::Order()->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
    if (mModel.GetMotionFrame(0) >= 36.0f && mModel.GetMotionFrame(0) <= 56.0f) {
        atn::Vector3 position = mModel.GetNodeMatrix("center_chara")->GetTranslation();
        DamageGimmicks(position, 100, 50.0f, 2.0f * (float)M_PI);
    }
    if (mDebugDisp != 0) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_UNDERGROUND_QUEEN_JUMP);
        atn::DrawHelper::instance_->DrawLineSphere(mPosition, skill->mEffect.mRadius, 0.0f, 0xFFFF0000);
    }
}

void Em208Queen::UpdateCatch() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mMouthChara == 0 && mMouthGimmick == 0) {
            SetAction(ACTION_MODE_WAIT);
        } else {
            mNowHungryRate += 0.3f;
            ResetAction();
            mActionMode = ACTION_MODE_EAT;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
        }
        return;
    }
    if (mActionTimer == 47) {
        CalcBaseMatrix();
        mMouthChara = 0;
        mHasCannonball = 0;
        mMouthGimmick = 0;
        atn::Vector3 center = mPosition + atn::Vector3(0.0f, 15.0f, 40.0f) * atn::RotMatrix('y', mRotation.y);
        float charaSquareDistance = 1e16f;
        bool isEvaded = false;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving()) {
                if (player->IsEarlyDive()) {
                    isEvaded = true;
                } else {
                    float squareDistance = (player->GetPosition() - center).GetSquareLength();
                    if (squareDistance < 35.0f * 35.0f) {
                        squareDistance *= 1.25f;
                        if (squareDistance < charaSquareDistance) {
                            mMouthChara = player;
                            charaSquareDistance = squareDistance;
                        }
                    }
                }
            }
        }
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving()) {
                float squareDistance = (enemy->GetPosition() - center).GetSquareLength();
                if (squareDistance < 35.0f * 35.0f && squareDistance < charaSquareDistance) {
                    mMouthChara = enemy;
                    charaSquareDistance = squareDistance;
                }
            }
        }
        float gimmickSquareDistance = 1e16f;
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmick->GetKind() == GimmickCommon::KIND_CANNONBALL &&
                gimmick->GetState() == gmk::Cannonball::STATE_SET) {
                float squareDistance = (gimmick->GetPosition() - center).GetSquareLengthXZ();
                if (squareDistance < 35.0f * 35.0f && squareDistance < gimmickSquareDistance) {
                    mMouthGimmick = gimmick;
                    gimmickSquareDistance = squareDistance;
                }
            }
        }
        if (mMouthGimmick != 0 && (gimmickSquareDistance < charaSquareDistance || isEvaded)) {
            mMouthChara = 0;
            atn::Vector3 position = mPosition + sCatchOffset * atn::RotMatrix('y', mRotation.y);
            position.y -= 10.0f;
            gmk::ScriptParam param;
            param.mState = 6;
            param.mPosition = position;
            param.mChara = PlayerManager::instance_->GetCharaTop();
            param.mValue0 = 118;
            mMouthGimmick->ScriptTrigger(&param);
        } else if (mMouthChara != 0) {
            atn::Vector3 position = mPosition + sCatchOffset * atn::RotMatrix('y', mRotation.y);
            mMouthChara->StoreActionMode(ACTION_MODE_NORMAL);
            if (mMouthChara->IsPlayer()) {
                mMouthChara->StartThrown(position, 148);
            } else {
                mMouthChara->StartThrown(position, 222);
            }
            if (mMouthChara->HasCannonball()) {
                mHasCannonball = 1;
            }
        }
        DamageGimmicks(center, 100, 30.0f, 2.0f * (float)M_PI);
    }
    if (mDebugDisp != 0) {
        atn::Vector3 center = mPosition + atn::Vector3(0.0f, 15.0f, 40.0f) * atn::RotMatrix('y', mRotation.y);
        atn::DrawHelper::instance_->DrawLineSphere(center, 35.0f, 0.0f, 0xFFFF0000);
    }
}

void Em208Queen::UpdateSwallow() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAction(ACTION_MODE_WAIT);
        return;
    }
    if (mActionTimer == 5 && mMouthChara != 0) {
        if (mMouthChara->IsEnemy()) {
            Battle::ApplyResult result;
            result.mAmount = -mMouthChara->GetStatus()->mHP * 0.2f;
            result.mKind = Battle::ApplyResult::KIND_HIT;
            atn::Vector3 position = GetDamageSphere(0)->mPosition;
            position += atn::Vector3(0.0f, 15.0f, 0.0f);
            mStatus.ApplyDamage(result.mAmount, 0, 0);
            BattleTask::instance_->PopupDamage(result, position, this, mMouthChara, 0, 0);
            BattleTask::instance_->PlayVanishEfp(mMouthChara->GetModel());
            mMouthChara->StopModelEfp(1);
            mMouthChara->SetDead();
            mMouthChara->SetDeadDone(1);
            mMouthChara->Deactivate();
            mNowHungryRate += 1.0f;
        }
        mNowHungryRate = MIN(mNowHungryRate, 1.0f);
        mMouthChara = 0;
    }
}

void Em208Queen::UpdateSpitOut() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAction(ACTION_MODE_WAIT);
        return;
    }
    if (mActionTimer == 5) {
        if (mMouthChara != 0) {
            if (!mMouthChara->IsEnemy() && !mMouthChara->HasCannonball()) {
                mMouthChara->StartThrownAway(&mMouthMatrix, 300);
                mNowHungryRate += 0.5f;
            }
            mNowHungryRate = MIN(mNowHungryRate, 1.0f);
        }
    } else if (mActionTimer == 26) {
        if (mMouthChara != 0) {
            atn::Vector3 direction(1.0f, -3.0f, 1.0f);
            direction.Normalize();
            direction *= 20.0f;
            direction.Transform(atn::RotMatrix('y', mRotation.y));
            atn::Vector3 start = mPosition;
            start.y += 3.0f;
            atn::Vector3 end = mMouthChara->GetPosition();
            end.y += 3.0f;
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
                (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_TREE) == atn::ColliBase::FLAG_TREE) {
                entry.mPosition += entry.mNormal;
                mMouthChara->SetPosition(entry.mPosition);
            }
            mMouthChara->SetDead();
            mMouthChara->StartKnockdown(direction, -1, 0);
            mMouthChara = 0;
        }
    }
}

void Em208Queen::UpdateBite() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAction(ACTION_MODE_WAIT);
        return;
    }
    if (mActionTimer == 5) {
        if (mMouthChara != 0) {
            atn::Vector3 offset(0.0f, 0.0f, 3.0f);
            offset.Transform(atn::RotMatrix('y', mRotation.y));
            mMouthChara->StartThrownAvoid(&mMouthMatrix, offset);
            mNowHungryRate += 0.5f;
            CharaStatus* status = mMouthChara->GetStatus();
            int hp = status->mHP;
            // A tenth of the HP, but the last point stays. Follows the public decompilation of the European version
            // (TheSoraHD/TheLastStoryDecomp, CC0).
            int damage = MAX(0, MIN((int)(status->GetMaxHP() * 0.1f), hp - 1));
            status->ApplyDamage(damage, 0, 0);
            atn::Vector3 position = mMouthChara->GetDamageSphere(0)->mPosition;
            position += atn::Vector3(0.0f, 15.0f, 10.0f) * atn::RotMatrix('y', mMouthChara->GetRotation().y);
            Battle::ApplyResult result;
            result.mKind = Battle::ApplyResult::KIND_HIT;
            result.mAmount = damage;
            BattleTask::instance_->PopupDamage(result, position, this, mMouthChara, 0, 0);
        }
        mNowHungryRate = MIN(mNowHungryRate, 1.0f);
    } else if (mActionTimer == 12) {
        mMouthChara = 0;
    }
}

void Em208Queen::UpdateDown() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 0, 0.1f, 1);
        }
    } else if (mActionState == 1) {
        if (mActionTimer >= 180) {
            mActionState = 2;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK04C, 0.0f, 0, 0, 0.1f, 1);
            BattleTask::instance_->StopPiyoEfp(&mModel);
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            SetAction(ACTION_MODE_WAIT);
        }
    }
}

void Em208Queen::UpdateTackle() {
    atn::Vector3 rotation = mRotation;
    atn::Vector3 move = mTackleGoal - mPosition;
    float speed = move.GetLength();
    float rate = 3.5f;
    if (speed > 0.0001f) {
        rotation = atn::GetRotationFromDirection(move.GetNormalize());
    } else {
        rotation = mRotation;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
    if (mInertia > 0.05f) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_UNDERGROUND_QUEEN_RUSH);
        BattleTask::Order()->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 60, -1, -1, 1.0f);
    }
    DamageGimmicks(mPosition, 100, 35.0f, 2.0f * (float)M_PI);
    atn::Vector3 diff = mPosition - mTackleGoal;
    if (diff.GetSquareLength() < 35.0f * 35.0f) {
        if (--mTackleCount <= 0) {
            if (mNowHungryRate <= 0.0f) {
                mHungry = 1;
                wchar_t text[256];
                memset(text, 0, sizeof(text));
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_QUEEN_HUNGRY), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
                for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                     player = player->GetNext()) {
                    BattleTask::instance_->RemoveDamageHate(this, player, 1);
                }
            }
            switch (mAfterTackleAction) {
            case ACTION_MODE_WAIT:
                SetAction(ACTION_MODE_WAIT);
                return;
            case ACTION_MODE_JUMP:
                StartJump(0, atn::Vector3(0.0f, 0.0f, 0.0f));
                return;
            case ACTION_MODE_CATCH:
                StartCatch();
                return;
            case ACTION_MODE_ROAR:
                StartRoar();
                return;
            }
        } else {
            StartTackle(6, 0);
        }
        mUnk1514 = 0;
    } else {
        atn::Vector3 start = mPosition;
        start.y += 10.0f;
        atn::Vector3 end = mTackleGoal;
        end.y += 10.0f;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_TREE, 0, 0)) {
            mHungry = 1;
            StartJump(1, mTackleGoal);
            mNowHungryRate -= mHungryJump;
        }
    }
}

void Em208Queen::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        if (mDeadTime > 0) {
            mDeadTime--;
        } else {
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 15;
    }
}

void Em208Queen::StartJump(int fixed, atn::Vector3 position) {
    ResetAction();
    mActionMode = ACTION_MODE_JUMP;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 target = mTarget->GetPosition();
    if (fixed) {
        mJumpCheckWall = 0;
        target = position;
    } else {
        mJumpCheckWall = 1;
        atn::Vector3 offset = atn::Vector3(0.0f, 0.0f, 10.0f) * atn::RotMatrix('y', mTarget->GetRotation().y);
        target += offset;
        atn::Vector3 start = target;
        atn::Vector3 end = target;
        start.y += 10.0f;
        end.y -= 1000.0f;
        atn::ColliList::instance_->FindSegmentHitPosition(&target, start, end, atn::ColliList::QUERY_ONLY_TREE,
                                                          &mColliCapsule, 0);
    }
    mJumpMove = (target - mPosition) / 20.0f;
}

void Em208Queen::StartDown() {
    ResetAction();
    mActionMode = ACTION_MODE_DOWN;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
    mNowHungryRate = 1.0f;
    if (mMouthChara != 0) {
        if (mMouthChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            (mMouthChara->mCtrlModeSub == CTRL_SUB_THROWN || mMouthChara->mCtrlModeSub == CTRL_SUB_THROWN_AWAY)) {
            mMouthChara->SetVelocity(atn::Vector3(0.0f, -0.1f, 0.0f));
            mMouthChara->StartDropDown(atn::constant::VEC3_ZERO);
            mMouthChara->ClearAiAction(0, 1, 1, 1);
        }
        mMouthChara = 0;
    }
    BattleTask::instance_->PlayPiyoEfp(&mModel, &mModel);
}

inline int Em208Queen::SelectTacklePoint() const {
    int ids[TACKLE_POINT_COUNT];
    int count = 0;
    for (int i = 0; i < TACKLE_POINT_COUNT; i++) {
        int id = sTacklePoints[i];
        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(id);
        if (point != 0 && (point->mPosition - mPosition).GetSquareLength() > 170.0f * 170.0f) {
            ids[count++] = point->mId;
        }
    }
    return count > 0 ? ids[rand() % count] : -1;
}

void Em208Queen::StartTackle(int next, CharaTask* target) {
    ResetAction();
    mActionMode = ACTION_MODE_TACKLE;
    SetControlMode(CONTROL_MODE_ACTION);
    mAfterTackleAction = next;
    if (target != 0) {
        mTacklePointId = -1;
        mTackleGoal = target->GetPosition();
        return;
    }
    mTacklePointId = SelectTacklePoint();
    mUnk1514 = 0;
    const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(mTacklePointId);
    if (point == 0) {
        SetAction(ACTION_MODE_WAIT);
    } else {
        mTackleGoal = point->mPosition;
    }
}

void Em208Queen::StartDeath() {
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    StopModelEfp(1);
    if (mMouthChara != 0) {
        mMouthChara->SetVelocity(atn::Vector3(0.0f, -0.1f, 0.0f));
        mMouthChara->StartDropDown(atn::constant::VEC3_ZERO);
        mMouthChara->ClearAiAction(0, 1, 1, 1);
        mMouthChara = 0;
    }
    AddDefeatExp();
}

// BUG: measures from mPosition, the argument position is not used.
void Em208Queen::DamageGimmicks(atn::Vector3 position, int damage, float distance, float angle) {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetKind() == GimmickCommon::KIND_FRAGILE_OBJECT) {
            atn::Vector3 target = gimmick->GetCenterPosition();
            atn::Vector3 diff(target.x - mPosition.x, 0.0f, target.z - mPosition.z);
            float length = diff.GetLength();
            const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(gimmick->GetDamageColli());
            if (colli != 0) {
                length -= colli->GetRadius();
            }
            if (length <= distance) {
                diff.Normalize();
                atn::Vector3 front(0.0f, 0.0f, 1.0f);
                front.Transform(atn::RotMatrix('y', mRotation.y));
                front.y = 0.0f;
                if ((float)acos(diff.Dot(front)) <= angle * 0.5f) {
                    GimmickDamageParam param;
                    memset(&param, 0, sizeof(param));
                    param.mDamage = damage;
                    gimmick->Damaged(&param);
                }
            }
        }
    }
}

bool Em208Queen::IsEating() const {
    return IsLiving() && mActionMode == ACTION_MODE_EAT;
}

atn::Vector3 Em208Queen::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mDamageSpheres[0].mPosition;
        position.y = mPosition.y;
    } else {
        position = mDamageSpheres[0].mPosition;
    }
    return position;
}
