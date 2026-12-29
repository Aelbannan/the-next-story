#include "Em204BigMulue.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Bullet.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/ColliSphere.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"
#include "gs/NpcSetPoint.h"

Em204BigMulue::Em204BigMulue(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mIsHPLow(0), mNextActionState(0), mAfterWalkAction(ACTION_MODE_NORMAL),
      mExtraWaitFrame(0), mExecuted(false), mAttackDistance(40.0f), mWalkDirection(0), mWaitFrame(30),
      mAttackChanceFrame(80), mTumbleFrame(180), mStaggerFrame(80), mStingTime(60), mBaseMotionSpeed(0.4f),
      mBaseMotionBlendSpeed(0.01f), mAttackCount(0), mTumbleDamageRate(0.1f), mStaggerGauge(0.0f), mDownAfterTackle(0),
      mBreakGimmicks(true), mCollisionOnOff(1), mBodyPressOffset(45.0f), mDebugFolder(0), mDebugDisp(0), mDebugLog(0) {
    mBoss = 1;
    // Both texts end with two zeros in the pool, like in the other special enemies.
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em204_01_00.csv\0");
    }
    mDbFile.LoadRequest(path);
    mSk002bEff.LoadRequest("/effect/ef_sk002b.eff");
    mSk008dEfp.LoadRequest("/effect/ef_sk008d.efp");
    mUc011Efp.LoadRequest("/effect/ef_uc011.efp");
}

bool Em204BigMulue::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    if (mSk002bEff.IsLoading() || mSk008dEfp.IsLoading() || mUc011Efp.IsLoading()) {
        return false;
    }
    ReadParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
    if (mDebugFolder != 0) {
        atn::MindowsFolder* folder = mDebugFolder->AddFolder("PartsColli");
        for (unsigned int i = 0; i < mPartsColli.size(); i++) {
            char name[0x100];
            sprintf(name, "%s-%s\0", mPartsColli[i].mStartNode.c_str(), mPartsColli[i].mEndNode.c_str());
            folder->AddFloat(name, &mPartsColli[i].mRadius, 0.0f, 9999.0f, 1.0f, 0, 0);
        }
        atn::MindowsFolder* damageFolder = mDebugFolder->AddFolder("DamageColli");
        for (unsigned int i = 0; i < mDamageColli.size(); i++) {
            char name[0x100];
            sprintf(name, "%s\0", mDamageColli[i].mNode.c_str());
            damageFolder->AddFloat(name, &mDamageColli[i].mRadius, 0.0f, 9999.0f, 1.0f, 0, 0);
        }
    }
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
    mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP;
    mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
    mStatus.mImmuneCondition &= ~CharaStatus::COND_SLIP;
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
    UpdateCollision();
    for (int i = 0; i < mPartsColli.size(); i++) {
        mPartsCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mPartsCapsules[i].SetOwner(this);
        mPartsCapsules[i].SetFlags(atn::ColliBase::FLAG_CHARA);
        mPartsCapsules[i].ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
    }
    mCharaFlags |= CHARA_FLAG_PASS_WALLS;
    InitDamageSphere();
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    StartIdle();
    mExtraWaitFrame = 100;
    SetPartsColliEnable(0);
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mScale = atn::Vector3(5.1f, 5.1f, 5.1f);
    return true;
}

void Em204BigMulue::ReadParameter(const char* text, unsigned int size) {
    atn::Csv csv(text, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "BiteID") == 0) {
            mBiteID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "PressID") == 0) {
            mPressID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "WaveID") == 0) {
            mWaveID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "TackleID") == 0) {
            mTackleID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "CollisionID") == 0) {
            mCollisionID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "StingID") == 0) {
            mStingID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "WallSlashID") == 0) {
            mWallSlashID = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = ::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackDistance") == 0) {
            mAttackDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "AttackChanceFrame") == 0) {
            mAttackChanceFrame = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "TumbleFrame") == 0) {
            mTumbleFrame = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "StaggerFrame") == 0) {
            mStaggerFrame = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "TumbleDamageRate") == 0) {
            mTumbleDamageRate = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "StaggerNotifyFlag") == 0) {
            ReadEventFlag(mStaggerNotifyFlag, csv);
        } else if (strcmp(cell, "TumbleNotifyFlag") == 0) {
            ReadEventFlag(mTumbleNotifyFlag, csv);
        } else if (strcmp(cell, "Collision") == 0) {
            PartsColli colli;
            colli.mStartNode = csv.GetNextCell();
            colli.mEndNode = csv.GetNextCell();
            colli.mRadius = atn::atof(csv.GetNextCell());
            mPartsColli.push_back(colli);
        } else if (strcmp(cell, "DamageSphere") == 0) {
            DamageColli colli;
            colli.mNode = csv.GetNextCell();
            colli.mRadius = atn::atof(csv.GetNextCell());
            colli.mDamageSpeed = atn::atof(csv.GetNextCell());
            mDamageColli.push_back(colli);
        }
    } while (csv.NextLine());
}

void Em204BigMulue::UpdateDamageColliPosition() {
    for (int i = 0; i < mDamageColli.size(); i++) {
        mDamageColli[i].mPosition = mModel.GetNodeMatrix(mDamageColli[i].mNode.c_str())->GetTranslation();
    }
}

void Em204BigMulue::Execute() {
    if (!mExecuted) {
        mExecuted = true;
        SetPartsColliEnable(1);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_FAR, 1, 0);
    }
    if (!GetRemote() || !IsLiving()) {
        if (IsLiving() && mActionMode != ACTION_MODE_IDLE && !CanFight()) {
            SetActionMode(ACTION_MODE_IDLE);
        }
        UpdateActionMode();
    }
    if (mStatus.mHP / mStatus.GetMaxHP() <= 0.4f) {
        mIsHPLow = 1;
    } else {
        mIsHPLow = 0;
    }
    if (!GetRemote() && mBreakGimmicks && mAIData.mBattleMode > 0) {
        BreakTouchedGimmicks();
        UpdateDamageColliPosition();
    }
    UpdateStatus();
    if (!IsPausedTask() && !IsInactive()) {
        Update();
    }
    if (mActionMode == ACTION_MODE_STAGGER && mAction.mState == 4) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if ((mPosition - player->GetPosition()).GetLength() < 80.0f && !player->GetCrouch() &&
            !player->GetHide() &&
            (player->GetCtrlMode() != CONTROL_MODE_PROGRAM || player->GetCtrlModeSub() == CTRL_SUB_ATTACK)) {
            if (GameUI::instance_ != 0) {
                GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_RIDE);
                help.mReactionIndex = 1;
                GameUI::instance_->mButtonRHelp = help;
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                mAction.mState = 5;
                atn::Vector3 position = mDamageSpheres[0].mPosition;
                position.y += 18.0f;
                mWallSlashPosition = player->GetPosition();
                BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP);
                command.mPosition = mWallSlashPosition;
                command.mTime = 90;
                command.mDelay = 5;
                player->SetNextAction(command);
                player->StartHighJumpAttack(mWallSlashID, position);
                atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
                if (GameUI::instance_ != 0) {
                    GameUI::instance_->ClearButtonHelp();
                }
            }
        }
    }
}

void Em204BigMulue::Draw() {
    DrawRegister();
}

int Em204BigMulue::PreDamaged(AttackInfo& info) {
    info.mForce = atn::constant::VEC3_ZERO;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    if (mActionMode == ACTION_MODE_BODY_PRESS && mCollisionOnOff == 0) {
        mCollisionOnOff = 1;
    }
    if (mActionMode == ACTION_MODE_STAGGER) {
        if (mAction.mState == 7) {
            info.mIsGuarded = 1;
        } else if (mAction.mState == 5 && info.mSkill == mWallSlashID) {
            info.mFlags |= AttackInfo::FLAG_CRITICAL;
        }
    } else {
        info.mIsGuarded = 1;
    }
    bool isGuard = mStatus.IsDefenseDown();
    if (isGuard) {
        info.mIsGuarded = 0;
    }
    return true;
}

void Em204BigMulue::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
        return;
    }
    if (mActionMode != ACTION_MODE_STAGGER) {
        return;
    }
    if (mAction.mState == 5) {
        if (info.mSkill == mWallSlashID) {
            mNextActionState = 6;
            SetActionMode(ACTION_MODE_STAGGER);
        }
    } else if (mAction.mState == 2 || mAction.mState == 0) {
        float rate = mStatus.mHP / mStatus.GetMaxHP();
        mStaggerGauge += rate * rate;
        if (mStaggerGauge > 5.0f) {
            mNextActionState = 3;
            SetActionMode(ACTION_MODE_STAGGER);
        } else if (info.mSkill != 0 && info.mSkill->mCondition.Check(CharaStatus::COND_SLIP)) {
            mNextActionState = 3;
            SetActionMode(ACTION_MODE_STAGGER);
        }
    }
}

void Em204BigMulue::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
}

void Em204BigMulue::InitDamageSphere() {
    DamageSphere sphere;
    for (int i = 0; i < mDamageColli.size(); i++) {
        sphere.mPosition = mModel.GetNodeMatrix(mDamageColli[i].mNode.c_str())->GetTranslation();
        sphere.mRadius = mCollisionRadius * mDamageColli[i].mRadius;
        mDamageSpheres.push_back(sphere);
    }
}

void Em204BigMulue::UpdateDamageSphere() {
    if (mDamageSpheres.size() == 0) {
        return;
    }
    for (int i = 0; i < mDamageColli.size(); i++) {
        mDamageSpheres[i].mRadius = mCollisionRadius * mDamageColli[i].mRadius;
        mDamageSpheres[i].mPosition = mModel.GetNodeMatrix(mDamageColli[i].mNode.c_str())->GetTranslation();
    }
    if (mActionMode == ACTION_MODE_BITE) {
        mDamageSpheres[1].mPosition.y -= 8.0f;
    }
}

void Em204BigMulue::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    float radius = 0.1f * mColliSphere.mRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    start = mModel.GetNodeMatrix("spine1")->GetTranslation();
    end = mModel.GetNodeMatrix("neck")->GetTranslation();
    end.y -= 1.0f;
    mColliCapsule.Set(start, end, radius);
    for (int i = 0; i < mPartsColli.size(); i++) {
        radius = mCollisionRadius * mPartsColli[i].mRadius;
        start = mModel.GetNodeMatrix(mPartsColli[i].mStartNode.c_str())->GetTranslation();
        end = mModel.GetNodeMatrix(mPartsColli[i].mEndNode.c_str())->GetTranslation();
        mPartsCapsules[i].Set(start, end, radius);
    }
}

// Triggers the fragile objects that touch one of the damage spheres.
void Em204BigMulue::BreakTouchedGimmicks() {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetKind() != GimmickCommon::KIND_FRAGILE_OBJECT || gimmick->IsDamageable() == 0) {
            continue;
        }
        const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(gimmick->GetDamageColli());
        if (colli == 0) {
            continue;
        }
        bool hit = false;
        atn::Sphere shape = colli->GetShape();
        for (int i = 0; i < mDamageColli.size(); i++) {
            atn::Sphere sphere;
            sphere.mCenter = mDamageSpheres[i].mPosition;
            sphere.mRadius = mDamageSpheres[i].mRadius;
            if (atn::IsOverlap(shape, sphere)) {
                hit = true;
                break;
            }
        }
        if (hit) {
            gmk::ScriptParam param;
            param.mState = 4;
            gimmick->ScriptTrigger(&param);
        }
    }
}

atn::Vector3 Em204BigMulue::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mDamageSpheres[3].mPosition;
    } else {
        position = mPosition;
    }
    return position;
}

void Em204BigMulue::SetActionMode(int mode) {
    if (mRemote) {
        return;
    }
    int timer = mAction.mTimer;
    mAction.Clear();
    if (mNextActionState != 0) {
        mAction.mState = mNextActionState;
        mAction.mTimer = timer;
    }
    int prevMode = mActionMode;
    mUnk14D8 = mode;
    mActionMode = mode;
    if (mAIData.mTarget != 0) {
        mWalkGoal = mAIData.mTarget->GetPosition();
    }
    if (mActionMode == ACTION_MODE_STAGGER) {
        mTargetMode = TARGET_MODE_NONE;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
    }
    switch (mActionMode) {
        case ACTION_MODE_IDLE:
            mAction.mEnableControlMotion = 1;
            SetPartsColliEnable(1);
            break;
        case ACTION_MODE_WAIT:
            StartMotion(MOTION_ID::CH_WTN00, 1, mBaseMotionSpeed, 0.0f);
            break;
        case ACTION_MODE_TURN:
            mTurnTarget = mAIData.mTarget;
            StartMotion(MOTION_ID::CH_GMS01, 1, 2.0f * mBaseMotionSpeed, 0.0f);
            break;
        case ACTION_MODE_WALK:
            if (mAction.mState == 1) {
                StartMotion(MOTION_ID::CH_WKN00, 1, 2.0f * mBaseMotionSpeed, 0.0f);
            } else if (mAction.mState == -1) {
                StartMotion(MOTION_ID::CH_GMS01, 1, 2.0f * mBaseMotionSpeed, 0.0f);
            }
            break;
        case ACTION_MODE_WALK_TO_CENTER:
            mWalkDirection = 0;
            StartMotion(MOTION_ID::CH_GMS01, 1, 2.0f * mBaseMotionSpeed, 0.0f);
            break;
        case ACTION_MODE_BITE: {
            int direction = CheckAttackDistance(ACTION_MODE_BITE, 0);
            if (direction == 0) {
                StartMotion(MOTION_ID::CH_ATS00, 0, mBaseMotionSpeed, 0.0f);
            } else {
                mNextActionState = direction;
                mAfterWalkAction = ACTION_MODE_BITE;
                SetActionMode(ACTION_MODE_WALK);
            }
            break;
        }
        case ACTION_MODE_BODY_PRESS: {
            // BUG: this is the distance of the bite, that of the body press is another one.
            int direction = CheckAttackDistance(ACTION_MODE_BITE, 0);
            if (direction == 0) {
                StartMotion(MOTION_ID::CH_SK03A, 0, mBaseMotionSpeed, 0.0f);
            } else {
                mNextActionState = direction;
                mAfterWalkAction = ACTION_MODE_BODY_PRESS;
                SetActionMode(ACTION_MODE_WALK);
            }
            break;
        }
        case ACTION_MODE_STING:
            mAction.mState = 0;
            StartMotion(MOTION_ID::CH_SK01A, 0, 3.0f * mBaseMotionSpeed, 0.0f);
            break;
        case ACTION_MODE_STAGGER:
            if (mAction.mState == 6) {
                StartMotion(MOTION_ID::CH_DDA00B, 0, 2.0f * mBaseMotionSpeed, 0.0f);
            } else if (mAction.mState == 0) {
                mStaggerGauge = 0.0f;
                SetEventFlag(mStaggerNotifyFlag, 1);
                StartMotion(MOTION_ID::CH_DMA01, 0, 2.0f * mBaseMotionSpeed, 0.0f);
            } else {
                StartMotion(MOTION_ID::CH_DMA03A, 0, 2.0f * mBaseMotionSpeed, 0.0f);
            }
            break;
        case ACTION_MODE_DEAD:
            if (IsDead() &&
                prevMode != ACTION_MODE_DEAD) {
                SetDead();
            }
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 1, 0.1f, 1);
            break;
    }
    mNextActionState = 0;
}

void Em204BigMulue::UpdateActionMode() {
    mAction.mTimer++;
    atn::Vector3 difference(0.0f, 0.0f, 0.0f);
    if (mAIData.mTarget != 0) {
        difference = mAIData.mTarget->GetPosition() - mPosition;
    }
    if (mActionMode >= ACTION_MODE_IDLE && mCtrlMode == CONTROL_MODE_PROGRAM) {
        mCtrlMode = CONTROL_MODE_AI;
    }
    switch (mActionMode) {
        case ACTION_MODE_IDLE:
            if (CanFight()) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_WAIT:
            if (mAction.mIsEnd) {
                mExtraWaitFrame = 0;
                atn::Vector3 center;
                if (GetWallCenter(&center)) {
                    if ((mPosition - center).GetSquareLength() > 2500.0f) {
                        SetActionMode(ACTION_MODE_WALK_TO_CENTER);
                        mWalkGoal = center;
                    } else if (mAfterWalkAction == ACTION_MODE_NORMAL) {
                        SetActionMode(ACTION_MODE_TURN);
                    } else {
                        SetActionMode(mAfterWalkAction);
                        mAfterWalkAction = ACTION_MODE_NORMAL;
                    }
                } else {
                    SetActionMode(ACTION_MODE_TURN);
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_TURN:
            if (mAction.mIsEnd) {
                if (mAttackCount >= 5) {
                    mDownAfterTackle = 1;
                    SetActionMode(ACTION_MODE_STING);
                    mAttackCount = 0;
                } else if (difference.GetSquareLength() < mAttackDistance * mAttackDistance) {
                    switch (mIsHPLow) {
                        case 0:
                            if (rand() % 10 < 7) {
                                SetActionMode(ACTION_MODE_BITE);
                            } else {
                                SetActionMode(ACTION_MODE_BODY_PRESS);
                            }
                            break;
                        case 1:
                            if (rand() % 10 < 5) {
                                SetActionMode(ACTION_MODE_BITE);
                            } else {
                                SetActionMode(ACTION_MODE_BODY_PRESS);
                            }
                            break;
                    }
                    mAttackCount++;
                } else {
                    SetActionMode(ACTION_MODE_WAIT);
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_WALK:
        case ACTION_MODE_WALK_TO_CENTER:
            if (mAction.mIsEnd) {
                if (mAfterWalkAction == ACTION_MODE_NORMAL) {
                    SetActionMode(ACTION_MODE_TURN);
                } else {
                    SetActionMode(mAfterWalkAction);
                    mAfterWalkAction = ACTION_MODE_NORMAL;
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_BITE:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_BODY_PRESS:
            if (mAction.mIsEnd) {
                mDownAfterTackle = 1;
                SetActionMode(ACTION_MODE_STING);
            }
            UpdateAction();
            break;
        case ACTION_MODE_STING:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_STAGGER:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_DEAD:
            UpdateDead();
            if (mInactive) {
                SetPartsColliEnable(0);
            }
            break;
        default:
            SetActionMode(ACTION_MODE_IDLE);
            break;
    }
}

void Em204BigMulue::UpdateAction() {
    float distance = 0.0f;
    float moveRate = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
            case ACTION_MODE_WAIT:
                if (mAction.mTimer > mWaitFrame + mExtraWaitFrame) {
                    mAction.mIsEnd = 1;
                }
                break;
            case ACTION_MODE_TURN:
                if (mAction.mTimer % 15 >= 10) {
                    if (TurnToPosition(0, 0.4f, 10.0f, 3.0f)) {
                        mModel.SetMotionSpeed(0, 2.0f * mBaseMotionSpeed);
                    } else {
                        mAction.mIsEnd = 1;
                    }
                }
                break;
            case ACTION_MODE_WALK: {
                float over;
                int direction = CheckAttackDistance(mAfterWalkAction, &over);
                if (direction == 0) {
                    mAction.mIsEnd = 1;
                } else {
                    if (mAction.mState != direction) {
                        if (direction == 1) {
                            StartMotion(MOTION_ID::CH_WKN00, 1, 2.0f * mBaseMotionSpeed, 0.0f);
                        } else if (direction == -1) {
                            StartMotion(MOTION_ID::CH_GMS01, 1, 2.0f * mBaseMotionSpeed, 0.0f);
                        }
                    }
                    mAction.mState = direction;
                    if (direction == 1) {
                        MoveForward(0.5f, 1.0f, 0.0f);
                    } else if (direction == -1) {
                        MoveForward(-0.5f, 1.0f, 0.0f);
                    }
                }
                if (mAction.mTimer % 15 >= 10) {
                    TurnToPosition(0, 0.4f, 0.0f, 3.0f);
                }
                break;
            }
            case ACTION_MODE_WALK_TO_CENTER:
                if (MoveToPoint(40)) {
                    mAction.mIsEnd = 1;
                }
                break;
            case ACTION_MODE_BITE:
                if (mModel.GetMotionFrame(0) <= 16.0f) {
                    TurnToPosition(0, 0.4f, 0.0f, 3.0f);
                }
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                }
                if (mModel.GetMotionFrame(0) >= 22.0f && mModel.GetMotionFrame(0) <= 23.5f) {
                    atn::Vector3 position = mModel.GetNodeMatrix("chin")->GetTranslation();
                    BattleTask::Order()->Explode(this, mBiteID, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1,
                                                       1.0f);
                }
                if (mModel.GetMotionFrame(0) >= 23.0f && mModel.GetMotionFrame(0) <= 27.0f) {
                    mModel.SetMotionSpeed(0, 0.2f * mBaseMotionSpeed);
                } else {
                    mModel.SetMotionSpeed(0, mBaseMotionSpeed);
                }
                break;
            case ACTION_MODE_BODY_PRESS:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                }
                if (mModel.GetMotionFrame(0) >= 28.0f && mModel.GetMotionFrame(0) <= 34.0f) {
                    mModel.SetMotionSpeed(0, 6.0f / (6.0f + mAttackChanceFrame));
                }
                if (mModel.GetMotionFrame(0) >= 34.0f) {
                    mModel.SetMotionSpeed(0, mBaseMotionSpeed);
                }
                if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) <= 19.0f) {
                    mCollisionOnOff = 0;
                    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
                    BattleTask::Order()->Explode(this, mPressID, mHitId, position, mRotation, 0.0f, 0, 30, -1,
                                                       -1, 1.0f);
                    position = mModel.GetNodeMatrix("spine1")->GetTranslation();
                    BattleTask::Order()->Explode(this, mPressID, mHitId, position, mRotation, 0.0f, 0, 30, -1,
                                                       -1, 1.0f);
                    position = mModel.GetNodeMatrix("joint1")->GetTranslation();
                    BattleTask::Order()->Explode(this, mPressID, mHitId, position, mRotation, 0.0f, 0, 30, -1,
                                                       -1, 1.0f);
                }
                if (mModel.GetMotionFrame(0) >= 20.0f && mModel.GetMotionFrame(0) <= 22.0f) {
                    atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
                    BattleTask::Order()->Explode(this, mWaveID, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1,
                                                       1.0f);
                }
                if (mModel.GetMotionFrame(0) >= 24.0f) {
                    mCollisionOnOff = 1;
                }
                if (mModel.GetMotionFrame(0) <= 22.0f) {
                    MoveForward(-45.0f, 22.0f, 0.0f);
                }
                if (mModel.GetMotionFrame(0) >= 42.0f && mModel.GetMotionFrame(0) <= 60.0f) {
                    MoveForward(45.0f, 18.0f, 0.0f);
                }
                break;
            case ACTION_MODE_STING:
                switch (mAction.mState) {
                    case 0:
                        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                            mAction.mTimer = 0;
                            mAction.mState = 1;
                            StartMotion(MOTION_ID::CH_SK01B, 1, 3.0f * mBaseMotionSpeed, 1.0f);
                            mCollisionOnOff = 0;
                        }
                        break;
                    case 1: {
                        if (mAction.mTimer > mStingTime) {
                            if (mDownAfterTackle != 0) {
                                mNextActionState = 0;
                                SetActionMode(ACTION_MODE_STAGGER);
                            } else {
                                mAction.mState = 2;
                                StartMotion(MOTION_ID::CH_SK01C, 0, 2.0f * mBaseMotionSpeed, 1.0f);
                            }
                            mCollisionOnOff = 1;
                        }
                        if (mAction.mTimer <= mStingTime) {
                            ShootStings(mAction.mTimer % 10 == 0);
                        }
                        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
                        BattleTask::Order()->Explode(this, mTackleID, mHitId, position, mRotation, 0.0f, 0, 30,
                                                           -1, -1, 1.0f);
                        break;
                    }
                    case 2:
                        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                            mAction.mIsEnd = 1;
                        }
                        break;
                }
                break;
            case ACTION_MODE_STAGGER:
                switch (mAction.mState) {
                    case 0:
                        if (mModel.GetMotionFrame(0) > 30.0f) {
                            mAction.mState = 2;
                            mAction.mTimer = 0;
                            StartMotion(MOTION_ID::CH_DMA02, 1, mBaseMotionSpeed, 0.0f);
                        }
                        break;
                    case 2:
                        if (mAction.mTimer > mStaggerFrame) {
                            mAction.mIsEnd = 1;
                        }
                        break;
                    case 3:
                        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                            mAction.mState = 4;
                            mAction.mTimer = 0;
                            StartMotion(MOTION_ID::CH_DMA03B, 1, mBaseMotionSpeed, 0.0f);
                            SetEventFlag(mTumbleNotifyFlag, 1);
                        }
                        if (mModel.GetMotionFrame(0) < 20.0f) {
                            MoveForward(40.0f, 20.0f, 0.0f);
                        } else if (mModel.GetMotionFrame(0) <= mModel.GetMotionEndFrame(0)) {
                            MoveForward(-20.0f, mModel.GetMotionEndFrame(0) - 20.0f, 0.0f);
                        }
                        break;
                    case 4:
                        if (mAction.mTimer > mTumbleFrame) {
                            mAction.mState = 7;
                            StartMotion(MOTION_ID::CH_DMA04B, 0, 4.0f * mBaseMotionSpeed, 0.0f);
                        }
                        break;
                    case 6:
                        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                            mAction.mState = 7;
                            StartMotion(MOTION_ID::CH_DMA04B, 0, 4.0f * mBaseMotionSpeed, 0.0f);
                        }
                        break;
                    case 7:
                        if (mModel.GetMotionFrame(0) > 25.0f) {
                            mDownAfterTackle = 0;
                            SetActionMode(ACTION_MODE_STING);
                        } else if (mModel.GetMotionFrame(0) > 15.0f && mModel.GetMotionFrame(0) < 25.0f) {
                            MoveForward(-20.0f, 10.0f, 0.0f);
                        }
                        break;
                }
                break;
            case ACTION_MODE_DEAD:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    PlayActionEffect(2);
                }
                if (mModel.GetMotionNo(0) == MOTION_ID::CH_DDA00A && mModel.GetMotionFrame(0) < 70.0f) {
                    MoveForward(-100.0f, 70.0f, 0.0f);
                }
                break;
        }
    } else {
        UpdateAutoMove();
        return;
    }
    SetPartsColliEnable(0);
    atn::ColliList::GetInstance()->UpdateActives();
    MoveWithTurn(distance, rotation, mMoveSpeed * moveRate, 1);
    if (mCollisionOnOff != 0) {
        SetPartsColliEnable(1);
        atn::ColliList::GetInstance()->UpdateActives();
    }
}

int Em204BigMulue::CheckAttackDistance(int mode, float* distance) {
    int result = 0;
    int maxSquareDistance;
    int minSquareDistance;
    switch (mode) {
        case ACTION_MODE_BITE:
            maxSquareDistance = 22500;
            minSquareDistance = 22500;
            break;
        case ACTION_MODE_BODY_PRESS:
            maxSquareDistance = 48400;
            minSquareDistance = (220.0f - mBodyPressOffset) * (220.0f - mBodyPressOffset);
            break;
        default:
            return 0;
    }
    float squareLength = (mAIData.mTarget->GetPosition() - mPosition).GetSquareLength();
    if (squareLength > maxSquareDistance) {
        result = 1;
        if (distance != 0) {
            *distance = squareLength - maxSquareDistance;
        }
    }
    atn::ColliResult entry;
    atn::Vector3 start = mPosition;
    atn::Vector3 end(0.0f, 0.0f, 300.0f);
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    end.Transform(matrix);
    end += mPosition;
    start.y += 15.0f;
    end.y += 15.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        squareLength = (entry.mPosition - mPosition).GetSquareLength();
        if (squareLength < minSquareDistance) {
            result = -1;
            if (distance != 0) {
                *distance = squareLength - minSquareDistance;
            }
        }
    }
    mWallHitPosition = entry.mPosition;
    return result;
}

bool Em204BigMulue::MoveToPoint(int radius) {
    int prev = mWalkDirection;
    atn::Vector3 target;
    if (TurnToPosition(&mWalkGoal, 1.0f, 90.0f, 0.0f)) {
        mWalkDirection = -1;
        target = mPosition - (mWalkGoal - mPosition);
    } else {
        mWalkDirection = 1;
        target = mWalkGoal;
    }
    if (TurnToPosition(&target, 1.0f, 15.0f, 0.0f)) {
        mWalkDirection = 0;
    }
    if (mWalkDirection != prev) {
        switch (mWalkDirection) {
            case 0:
                StartMotion(MOTION_ID::CH_GMS01, 1, 2.0f * mBaseMotionSpeed, 0.0f);
                break;
            case 1:
                StartMotion(MOTION_ID::CH_WKN00, 1, 2.0f * mBaseMotionSpeed, 0.0f);
                break;
            case -1:
                StartMotion(MOTION_ID::CH_GMS01, 1, 2.0f * mBaseMotionSpeed, 0.0f);
                break;
        }
    }
    if (mWalkDirection == 0) {
        if (mAction.mTimer % 15 >= 10) {
            TurnToPosition(&target, 0.4f, 10.0f, 3.0f);
        }
    } else {
        TurnToPosition(&target, 1.0f, 0.1f, 10.0f);
        MoveForward(mWalkDirection, 1.0f, 0.0f);
    }
    return (target - mPosition).GetSquareLength() < radius * radius;
}

int Em204BigMulue::GetWallCenter(atn::Vector3* center) {
    int result = 0;
    atn::Vector3 points[4];
    atn::Vector3 centers[2];
    atn::Vector3 flat[2];
    int i;
    for (i = 0; i < 4; i++) {
        atn::Sphere shape = GetColliSphere(mPosition);
        shape.mCenter += mRotation * shape.mRadius;
        shape.mRadius *= 0.5f;
        float angle = mRotation.y;
        angle += (float)M_PI * i * 0.5f;
        angle = atn::NormalizeAngle(angle);
        atn::Vector3 hit;
        atn::Vector3 start;
        atn::Vector3 direction(0.0f, 0.0f, 300.0f);
        start = mPosition;
        start.y += 20.0f;
        atn::Matrix3x4 matrix = atn::RotMatrix('y', angle);
        direction.Transform(matrix);
        if (!atn::ColliList::instance_->FindSphereHitPosition(&hit, start, direction, shape.mRadius,
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            break;
        }
        points[i] = hit;
        if (mDebugDisp != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(points[i], 20.0f, 0.0f, 0xFF00FFFF);
            atn::DrawHelper::instance_->DrawArrow(start, start + direction, 10.0f, 7.0f, 0xFF00FFFF);
        }
    }
    if (i == 4) {
        centers[0] = (points[0] + points[2]) * 0.5f;
        centers[1] = (points[1] + points[3]) * 0.5f;
        *center = centers[0] + centers[1] - mPosition;
        center->y = 0.0f;
        mCenterPos = *center;
        if (mDebugDisp != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(centers[0], 10.0f, 0.0f, 0xFFFFFF00);
            atn::DrawHelper::instance_->DrawLineSphere(centers[1], 10.0f, 0.0f, 0xFFFFAA00);
            atn::DrawHelper::instance_->DrawArrow(centers[0], mCenterPos, 10.0f, 7.0f, 0xFF00FFFF);
            atn::DrawHelper::instance_->DrawArrow(centers[1], mCenterPos, 10.0f, 7.0f, 0xFF00AAFF);
        }
        result = 1;
    }
    if (mDebugDisp != 0) {
        flat[0] = mPosition;
        flat[1] = mCenterPos;
        flat[0].y = flat[1].y = 0.0f;
        if ((flat[0] - flat[1]).GetSquareLength() < 2500.0f) {
            atn::DrawHelper::instance_->DrawLineSphere(mCenterPos, 20.0f, 0.0f, 0xFF0044AA);
        } else {
            atn::DrawHelper::instance_->DrawLineSphere(mCenterPos, 20.0f, 0.0f, 0xFFAA0000);
        }
    }
    return result;
}

bool Em204BigMulue::GetWallSlashTarget(atn::Vector3& target) const {
    return false;
}

boost::function<void()> Em204BigMulue::GetSpecialWallSlashFunc(CharaTask* chara) {
    return 0;
}

bool Em204BigMulue::TurnToPosition(const atn::Vector3* target, float rate, float limit, float maxStep) {
    if (target == 0 && mAIData.mTarget == 0) {
        return false;
    }
    atn::Vector3 direction;
    if (target != 0) {
        direction = *target - mPosition;
    } else {
        direction = mAIData.mTarget->GetPosition() - mPosition;
    }
    if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
        direction.Normalize();
    }
    float targetAngle = atn::GetRotationFromDirection(direction).y;
    float current = mRotation.y;
    float angle = atn::LerpAngle(current, targetAngle, rate);
    float step = atn::NormalizeAngle(angle - mRotation.y);
    if (!(atn::Abs(maxStep) < FLT_EPSILON)) {
        float degree = 180.0f / (float)M_PI * step;
        if (atn::Abs(degree) >= maxStep) {
            int sign = 1;
            if (degree < 0.0f) {
                sign = -1;
            }
            angle = atn::math::DegreeToRadian(maxStep) * sign + mRotation.y;
        }
        mRotation.y = angle;
        // BUG: the result is not stored, so the angle is not normalized.
        atn::NormalizeAngle(mRotation.y);
    }
    if (atn::Abs(180.0f / (float)M_PI * step) >= limit) {
        return true;
    }
    return false;
}

void Em204BigMulue::StartMotion(int motionNo, int loop, float speed, float blendSpeed) {
    if (atn::Abs(speed) < FLT_EPSILON) {
        speed = mBaseMotionSpeed;
    }
    if (atn::Abs(blendSpeed) < FLT_EPSILON) {
        blendSpeed = mBaseMotionBlendSpeed;
    }
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, blendSpeed, 1);
}

void Em204BigMulue::MoveForward(float distance, float frame, float speed) {
    if (atn::Abs(frame) < FLT_EPSILON) {
        frame = mModel.GetMotionEndFrame(0);
    }
    if (atn::Abs(speed) < FLT_EPSILON) {
        speed = mModel.GetMotionSpeed(0);
    }
    float step = speed * (distance / frame);
    atn::Vector3 move(0.0f, 0.0f, step);
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    move.Transform(matrix);
    mPosition += move;
}

void Em204BigMulue::PlayActionEffect(int mode) {
    switch (mode) {
        case ACTION_MODE_BODY_PRESS:
            atn::eff::nbEffGroup(this, 1000);
            atn::EffectManager::instance_->PlayEfp(mBodyPressEfp, &mModel, 1.0f);
            break;
        case ACTION_MODE_DEAD:
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mUc011Efp, &mModel, 1.0f);
            break;
    }
}

void Em204BigMulue::SetPartsColliEnable(int enable) {
    for (int i = 0; i < mPartsColli.size(); i++) {
        if (enable != 0) {
            mPartsCapsules[i].SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mPartsCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
}

// Returns whether there was a free bullet; the caller does not use it.
// The result is inferred from the code of Em204BigMulue::ShootStings.
bool Em204BigMulue::ShootSting(const atn::Vector3& target) {
    Bullet* bullet = BattleTask::instance_->GetFreeBullet();
    if (bullet != 0) {
        atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
        atn::Vector3 direction = (target - position).GetNormalize();
        BulletParam param;
        param.mForce = 2.0f;
        param.mEff = &mSk002bEff;
        param.mExplodeEfp = 0;
        param.mSkill = mStingID;
        bullet->Shoot(param, position, direction, this, -1, 0, -1.0f);
        return true;
    }
    return false;
}

void Em204BigMulue::ShootStings(int fire) {
    if (mStingID == 0) {
        return;
    }
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    if (fire == 0) {
        return;
    }
    atn::SE::Play("SE_EM204_014", mPosition, 1.0f, 0, -1);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsLiving()) {
            atn::Vector3 target = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            ShootSting(target);
        }
    }
}

void Em204BigMulue::SetMindows(atn::MindowsFolder* parent) {
    char name[0x100];
    sprintf(name, "Em204 BigMulue\0");
    atn::MindowsFolder* folder = mMindows.CreateFolder(parent, name);
    AddTransformMindows(folder);
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddBool("DebugLog", &mDebugLog, 0, 0);
    folder->AddInt("ActionMode", &mActionMode, 0, 100000, 1, 0, 0);
    folder->AddFloat("AttackDistance", &mAttackDistance, 0.0f, 500.0f, 1.0f, 0, 0);
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 500, 1, 0, 0);
    folder->AddInt("AttackChanceFrame", &mAttackChanceFrame, 0, 500, 1, 0, 0);
    folder->AddInt("TumbleFrame", &mTumbleFrame, 0, 500, 1, 0, 0);
    folder->AddInt("StaggerFrame", &mStaggerFrame, 0, 500, 1, 0, 0);
    folder->AddFloat("BaseMotionSpeed", &mBaseMotionSpeed, 0.0f, 50.0f, 1.0f, 0, 0);
    folder->AddFloat("BaseMotionBlendSpeed", &mBaseMotionBlendSpeed, 0.0f, 50.0f, 0.01f, 0, 0);
    folder->AddVector3("WallSlashPos", &mWallSlashPos, -5000.0f, 5000.0f, 1.0f, 0, 0);
    folder->AddVector3("CenterPos", &mCenterPos, -5000.0f, 5000.0f, 1.0f, 0, 0);
    folder->AddFloat("BodyPressOffset", &mBodyPressOffset, -5000.0f, 5000.0f, 1.0f, 0, 0);
    folder->AddBool("CollisionOnOff", &mCollisionOnOff, 0, 0);
    folder->AddInt("ActionTimer", &mAction.mTimer, 0, 500, 1, 0, 0);
    folder->AddInt("ActionState", &mAction.mState, -1, 500, 1, 0, 0);
    mDebugFolder = folder;
}

float Em204BigMulue::GetConditionEffScale() const {
    return 0.9f;
}

Em204BigMulue::~Em204BigMulue() {}
