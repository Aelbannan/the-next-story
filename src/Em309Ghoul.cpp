#include "Em309Ghoul.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "BattleTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "atn/Camera.h"
#include "atn/ColliBase.h"
#include "atn/Color.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/Sphere.h"
#include "atn/StringUtil.h"
#include "atn/XSCAObject.h"
#include "atn/XSCameraAnimation.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em309Ghoul::Em309Ghoul(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mMoveState(MOVE_STATE_STAY),
      mDamageSum(0.0f),
      mSameBaseCount(0), mStayTimer(0), mDeadEfpWait(0), mEffectGroup(1000), mExplosionRowsActive(false),
      mExplosionRowsTimer(0), mUnk15C4(false), mRollHitCount(0), mUnk15EC(0), mAttackCount(1),
      mRollGoal(ROLL_GOAL_BASE_POINT),
      mBaseIndex(1), mNoMove(false), mWallPointMissing(false), mHideDebugCircle(false), mDebugDisp(0),
      mBaseRadius(80.0f), mWaitTime(15), mStayTime(30), mChargeTime(60), mShakeRot(30.0f), mShakeLength(300.0f),
      mAllDirCharaNum(3), mUnk16B4(30.0f), mAttackLenge(40.0f), mDamageRollingSpeed(10.0f), mDamageRollingRot(20.0f),
      mAttackRollingSpeed(7.0f), mAttackRollingRot(18.0f), mAttackKey(0), mRollTime(1800), mAttackTime(3),
      mRollWait(50), mFitTime(10), mColliRadius(18.0f), mNoHitFrame(30), mHitLag(10), mHeadSpeareRadius(25.0f),
      mHeadSpeareOfs(15.0f), mJumpTgtOfsetY(12.0f), mWallCountMax(15) {
    mUc027aEfp.LoadRequest("/effect/ef_uc027a.efp");
    mUc027cEfp.LoadRequest("/effect/ef_uc027c.efp");
    mMb001cEff.LoadRequest("/effect/ef_mb001c.eff");
    mSk030aEfp.LoadRequest("/effect/ef_sk030a.efp");
    mSk030bEff.LoadRequest("/effect/ef_sk030b.eff");
    mSk030bEfp.LoadRequest("/effect/ef_sk030b.efp");
    mBu002Efp.LoadRequest("/effect/ef_bu002.efp");
    mBu004Efp.LoadRequest("/effect/ef_bu004.efp");
    mBu003Efp.LoadRequest("/effect/ef_bu003.efp");
    mBd001Efp.LoadRequest("/effect/ef_bd001.efp");
    mBs068Efp.LoadRequest("ef_bs068.efp");
    mCameraFiles[0].LoadRequest("camera/battle/cm000_em309_00.xsca");
    mCameraFiles[1].LoadRequest("camera/battle/cm000_em309_01.xsca");
    if (point->mCharaId == db::CHARA_ID_GHOUL) {
        mBoss = 1;
        mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    }

    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    while (true) {
        const char* cell = csv.GetNextCell();
        if (cell == 0 || strcmp(cell, "") == 0) {
            break;
        }
        if (strncmp(cell, "base1=", 5) == 0) {
            mBase[0] = atn::atoi(cell + 6);
        } else if (strncmp(cell, "base2=", 5) == 0) {
            mBase[1] = atn::atoi(cell + 6);
        } else if (strncmp(cell, "base3=", 5) == 0) {
            mBase[2] = atn::atoi(cell + 6);
        }
    }

    for (int i = 0; i < 3; i++) {
        const gs::WarpPoint* base = GameTask::instance_->FindPoint(mBase[i]);
        if (base != 0) {
            mBasePoints[i] = base;
        } else {
            mBasePoints[i] = 0;
            mNoMove = true;
        }
    }
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    const gs::WarpPoint* center = scene->FindPoint(901);
    if (center != 0) {
        mCenterPoint = center;
        mCenterPosition = scene->FindPoint(901)->mPosition;
    } else {
        mHideDebugCircle = true;
    }
    int id = 801;
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            mWallPointIds[i][j] = id++;
            const gs::WarpPoint* wall = scene->FindPoint(mWallPointIds[i][j]);
            if (wall != 0) {
                atn::Vector3 position(wall->mPosition);
                mWallEnds[i][j].x = position.x;
                mWallEnds[i][j].y = position.z;
            } else {
                mWallPointMissing = true;
            }
        }
    }
    id = 1101;
    for (int i = 0; i < 6; i++) {
        mPointIds[i] = id++;
    }
    mPoint1104 = scene->FindPoint(1104);
    mNoMagicCircle = 1;
    mNormalParam = db::GetCharaParam("em_dg010Boss");
    mWeakParam = db::GetCharaParam("em_dg010Boss_B");
    mHitPosition.Set(0.0f, 0.0f, 0.0f);
    mHitRollMove.Set(0.0f, 0.0f, 0.0f);
}

Em309Ghoul::~Em309Ghoul() {}

bool Em309Ghoul::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mUc027aEfp.IsLoading() || mUc027cEfp.IsLoading() || mMb001cEff.IsLoading() || mSk030aEfp.IsLoading() ||
        mBu002Efp.IsLoading() || mBu003Efp.IsLoading() || mBu004Efp.IsLoading() || mSk030bEfp.IsLoading() ||
        mBd001Efp.IsLoading() || mBs068Efp.IsLoading()) {
        result = false;
    }
    if (mCameraFiles[0].IsLoading() || mCameraFiles[1].IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (result) {
        CreateMindows();
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            mCurrentBasePoint = mBasePoints[0];
        }
        mPointMove.SetMovePointType(1);
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        for (mGimmick2058 = GimmickManager::instance_->GetHead(); mGimmick2058 != 0;
             mGimmick2058 = mGimmick2058->GetNext()) {
            if (mGimmick2058->GetId() == 2058) {
                break;
            }
        }
        mTurnRate = 0.08f;
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
        mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
    }
    return result;
}

void Em309Ghoul::Execute() {
    UpdateTarget();
    mActionTimer++;
    mUnk15EC++;
    if (mAIData.mBattleMode != 0) {
        mStayTimer++;
    }
    GameTask::instance_->SetCameraTarget(0);
    if (mAIData.mBattleMode != 0 && mAIData.mTarget != 0) {
        switch (mActionMode) {
            case ACTION_MODE_ATTACK:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mActionState = 0;
                    mActionTimer = 0;
                    mHitId = BattleTask::instance_->GetHitId();
                    mModel.ClearMotion(2, 0.0f);
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                    mAttackCount++;
                }
                if (mModel.GetMotionFrame(0) >= 35.0f && mModel.GetMotionFrame(0) <= 38.0f) {
                    CalcBaseMatrix();
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_GHOUL_ATTACK);
                    BattleTask::instance_->Attack(this, skill, mHitId, 0.0f, 30, -1);
                }
                if (mDebugDisp != 0) {
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_GHOUL_ATTACK);
                    atn::DrawHelper::instance_->DrawLineSphere(
                        mPosition, mStatus.mBaseParam.mRange + skill->mEffect.mRange, 0.0f, 0xFFFF0000);
                }
                break;
            case ACTION_MODE_ATTACK_NORMAL_2:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mActionState = 0;
                    mActionTimer = 0;
                    mHitId = BattleTask::instance_->GetHitId();
                    mModel.ClearMotion(2, 0.0f);
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                    mAttackCount++;
                }
                if (mModel.GetMotionFrame(0) >= 35.0f && mModel.GetMotionFrame(0) <= 38.0f) {
                    CalcBaseMatrix();
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_GHOUL_ALL_AROUND);
                    BattleTask::instance_->Attack(this, skill, mHitId, 0.0f, 30, -1);
                }
                if (mDebugDisp != 0) {
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_GHOUL_ALL_AROUND);
                    atn::DrawHelper::instance_->DrawLineSphere(
                        mPosition, mStatus.mBaseParam.mRange + skill->mEffect.mRange, 0.0f, 0xFFFF0000);
                }
                break;
            case ACTION_MODE_DEAD:
                ControlDead();
                break;
            case ACTION_MODE_SHAKE:
                UpdateShake();
                break;
            case ACTION_MODE_ATTACK_LONG:
                UpdateAttackLong();
                break;
            case ACTION_MODE_JUMP_ATTACK:
                UpdateJumpAttack();
                break;
            case ACTION_MODE_DAMAGE_ROLLING:
                UpdateDamageRolling();
                break;
            case ACTION_MODE_ATTACK_ROLLING:
                UpdateAttackRolling();
                break;
            case ACTION_MODE_FIT:
                UpdateFit();
                break;
            case ACTION_MODE_ROLL_WAIT:
                if (mActionTimer > mRollWait) {
                    mUnk15EC = 0;
                    mActionState = 0;
                    mActionTimer = 0;
                    mHitId = BattleTask::instance_->GetHitId();
                    mModel.ClearMotion(2, 0.0f);
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                    mAttackCount++;
                }
                break;
            default:
                UpdateMove();
                SelectAction();
                break;
        }
    }
    UpdateStatus();
    Update();
    if (mExplosionRowsActive) {
        UpdateExplosionRows();
    }
    if (mDebugDisp != 0) {
        atn::DrawHelper::instance_->DrawLineSphere(mPosition, mBaseRadius, 0.0f, 0xFFFFFF00);
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'P')) {
            StartFit();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'M')) {
            StartShake();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'L')) {
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_ATTACK_NORMAL_2;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
            wchar_t text[0x100];
            memset(text, 0, sizeof(text));
            const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_SWING);
            atn::swprintf(text, format, mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'J')) {
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_JUMP_ATTACK;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 0, 0, 0.1f, 1);
            wchar_t text[0x100];
            memset(text, 0, sizeof(text));
            const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_BRROW_OFF);
            atn::swprintf(text, format, mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'H')) {
            const gs::WarpPoint* point = mBasePoints[0];
            mPosition = point->mPosition;
            mRotation.y = point->mRotationY;
            mRotation.z = 0.0f;
            mRotation.x = 0.0f;
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_ACTION);
            mAttackCount++;
        }
        if (!mHideDebugCircle) {
            atn::DrawHelper::instance_->DrawCircle(mCenterPosition.x, mCenterPosition.y, mCenterPosition.z, 1000.0f,
                                                   10.0f, 1, 0xFF0000FF);
        }
        char text[0x20];
        sprintf(text, "%3f %3f %3f", mRotation.x, mRotation.y, mRotation.z);
        atn::DrawHelper::instance_->DrawFont(100.0f, 100.0f, 1000.0f, 15.0f, 15.0f, text, 0xFF0000FF, true, 1, 0.0f,
                                             false);
        if (IsWallBeforePlayer()) {
            char mark[8];
            sprintf(mark, "!");
            atn::DrawHelper::instance_->DrawFont(300.0f, 100.0f, 1000.0f, 10.0f, 10.0f, mark, 0xFFFF0000, true, 1, 0.0f,
                                                 false);
        }
        atn::DrawHelper::instance_->DrawLineSphere(mHitPosition, 10.0f, 1000.0f, 0xFFFFFFFF);
        atn::Vector3 end = mHitPosition + mHitRollMove;
        atn::DrawHelper::instance_->DrawArrow(mHitPosition, end, 1000.0f, -1.0f, 0xFFFFFFFF);
        if (mNoMove) {
            atn::DrawHelper::instance_->DrawLineSphere(mCurrentBasePoint->mPosition, mBaseRadius, 10000.0f, 0xFF000000);
        }
    }
}

void Em309Ghoul::Damaged(AttackInfo& info, int unused) {
    if ((info.mDamageSphereNo == 1 && mActionMode != ACTION_MODE_DAMAGE_ROLLING) ||
        info.mSkill->mId == db::SKILL_ID_SILVER_ARROW) {
        if (info.mDamageSphereNo == 1) {
            GameTask::instance_->StartMotionBlur(3, 5);
        }
        info.mFlags |= AttackInfo::FLAG_NO_DEFENSE;
        if (info.mSkill->mId == db::SKILL_ID_SILVER_ARROW) {
            GameTask::instance_->SetLocalFlag(6, 1);
        }
        if (mActionMode == ACTION_MODE_ATTACK || (mActionMode == ACTION_MODE_SHAKE && mActionState == 1) ||
            mActionMode == ACTION_MODE_ATTACK_NORMAL_2 || mActionMode == ACTION_MODE_ATTACK_LONG ||
            mActionMode == ACTION_MODE_DAMAGE_ROLLING || mActionMode == ACTION_MODE_FIT) {
            info.mForce *= 0.0f;
        }
        ApplyDamage(info);
        DamagedSub(info);
        if (IsDead()) {
            return;
        }
        if (mActionMode != ACTION_MODE_DAMAGE_ROLLING && mActionMode != ACTION_MODE_ATTACK_ROLLING &&
            mActionMode != ACTION_MODE_FIT) {
            atn::Vector3 direction = mPosition - info.mAttacker->GetPosition();
            direction.y = 0.0f;
            direction.Normalize();
            if (mCurrentBasePoint != 0) {
                // Turns the direction towards the line between the current point and the centre.
                atn::Vector3 line = mCenterPosition - mCurrentBasePoint->mPosition;
                line.y = 0.0f;
                line.Normalize();
                float dot = line.Dot(direction);
                if (atn::Abs(dot) < 0.70710677f) {
                    direction = direction * 1.2f + line * (dot >= 0.0f ? 1.0f : -1.0f);
                    direction.Normalize();
                }
            }
            mRollRotation = atn::GetRotationFromDirection(direction);
            mRollRotation.x = 0.0f;
            mRollRotation.z = 0.0f;
            mRollRotation.y = atn::NormalizeAngle(mRollRotation.y);
            StartDamageRolling();
        }
        atn::EffectManager::instance_->PlayEfp(mBd001Efp, &mModel, 1.0f);
        mMoveState = MOVE_STATE_TO_BASE_POINT;
    } else {
        if (mActionMode == ACTION_MODE_FIT &&
            (mActionState == 0 || (mActionState == 1 && mModel.GetMotionFrame(0) < 40.0f))) {
            info.mFlags |= AttackInfo::FLAG_CRITICAL;
            info.mForce *= 0.0f;
            mModel.SetActiveSetNum(2);
            mModel.SetMotionWeight(1, 1.0f);
            mModel.SetMotionSpeed(1, 1.0f);
            mModel.SetMotion(1, MOTION_ID::CH_DMA03A, 0.0f, 0, 1, 0.1f, 1);
        } else {
            info.mForce *= 0.0f;
        }
        ApplyDamage(info);
        DamagedSub(info);
    }
}

void Em309Ghoul::DamagedSub(AttackInfo& info) {
    mDamageSum += info.mResult.mAmount;
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_DAMAGE &&
        (mActionMode == ACTION_MODE_ATTACK || mActionMode == ACTION_MODE_SHAKE ||
         mActionMode == ACTION_MODE_ATTACK_LONG)) {
        mActionMode = ACTION_MODE_NORMAL;
        mActionState = 0;
        mActionTimer = 0;
    }
    if (IsDead()) {
        if (mActionMode == ACTION_MODE_FIT) {
            SetDead();
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_DEAD;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.1f, 1);
            mDeadKind = true;
            mCameraFrame = 0.0f;
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF, 1, 0);
            atn::EffectManager::instance_->GroupClear(this, 0x131, 1);
            AddDefeatExp();
        } else {
            atn::EffectManager::instance_->GroupClear(this, 0x190, 1);
            SetDead();
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_DEAD;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
            mDeadKind = false;
            mCameraFrame = 0.0f;
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF, 1, 0);
            AddDefeatExp();
        }
    }
}

void Em309Ghoul::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = 10.0f;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    sphere.mFlags = DamageSphere::FLAG_NO_SLASH;
    mDamageSpheres.push_back(sphere);

    sphere.mRadius = mHeadSpeareRadius;
    sphere.mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
    sphere.mPosition.y += mHeadSpeareOfs;
    sphere.mFlags = DamageSphere::FLAG_NO_MAGIC;
    sphere.mFlags |= DamageSphere::FLAG_NO_ATTACK | DamageSphere::FLAG_NO_TARGET;
    mDamageSpheres.push_back(sphere);

    sphere.mRadius = 0.7f * mHeadSpeareRadius;
    sphere.mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
    sphere.mPosition.y += 0.7f * mHeadSpeareOfs;
    sphere.mFlags = DamageSphere::FLAG_NO_ATTACK;
    sphere.mFlags |= DamageSphere::FLAG_NO_SLASH | DamageSphere::FLAG_NO_TARGET;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em309Ghoul::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        mDamageSpheres[0].mRadius = 10.0f;
        mDamageSpheres[0].mPosition = mPosition + mColliOffset;
        mDamageSpheres[0].mPosition.y += mDamageSpheres[0].mRadius;
        mDamageSpheres[1].mRadius = mHeadSpeareRadius;
        mDamageSpheres[1].mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
        mDamageSpheres[1].mPosition.y += mHeadSpeareOfs;
        mDamageSpheres[2].mRadius = 0.7f * mHeadSpeareRadius;
        mDamageSpheres[2].mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
        mDamageSpheres[2].mPosition.y += 0.5f * mHeadSpeareOfs;
    }
    if (mDebugDisp != 0) {
        atn::DrawHelper::instance_->DrawLineSphere(mDamageSpheres[1].mPosition, 20.0f, 1000.0f, 0xFFFF00FF);
    }
}

atn::Vector3 Em309Ghoul::GetTargetPosition(int kind) const {
    atn::Vector3 position(mPosition);
    if (kind == 0) {
        position = mPosition;
    } else if (GameTask::instance_->GetLocalFlag(0xA1) == 0) {
        position = mPosition;
    } else {
        position = mDamageSpheres[1].mPosition;
    }
    return position;
}

void Em309Ghoul::SetDead() {
    ClearConditionEffect();
    mStatus.SetDead();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mLookTarget = 0;
    mDeadTime = 80;
    mDeadEfpWait = 30;
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle() && mType == TYPE_ENEMY) {
        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_DEAD, this, 0, 0);
    }
}

void Em309Ghoul::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mPosition.x, mPosition.y, mPosition.z);
    atn::Vector3 end;
    end = start;
    end.y += 1.5f * mCollisionRadius;
    mColliCapsule.Set(start, end, mCollisionRadius);
}

void Em309Ghoul::UpdateTarget() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (IsWallBeforePlayer()) {
        mWallCount++;
    } else {
        mWallCount = 0;
    }
    PlayerTask* leader = PlayerManager::instance_->GetCharaTop();
    if (mWallCount >= mWallCountMax) {
        mTargetMode = TARGET_MODE_NONE;
        mTarget = leader;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(this);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        int index = hate->GetCharaIndex(player);
        if (index >= 0) {
            if (mWallCount >= mWallCountMax) {
                hate->mHateRate[index] = player == leader ? 1.0f : 0.0f;
            } else {
                hate->mHateRate[index] = 1.0f;
            }
        }
    }
    mAIData.mTarget = mTarget;
}

void Em309Ghoul::UpdateMove() {
    float speed = 0.0f;
    float moveSpeed = 1.0f;
    int isTurn = 0;
    atn::Vector3 rotation(mRotation);
    atn::Vector3 position(mPosition);
    atn::Vector3 target;
    target = mTarget->GetPosition();
    atn::Vector3 difference = target - mPosition;
    float distance = difference.GetLength();
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move(mPointMove.GetMoveVector());
        speed = move.GetLength();
        if (speed > 0.0001f) {
            float limit = -100.0f;
            if (mMoveState == MOVE_STATE_AT_POINT) {
                limit = 25.0f;
            }
            if (distance < limit) {
                speed = 0.0f;
                rotation = atn::GetRotationFromDirection(difference.GetNormalize());
                mPointMove.Stop(0, 0, 0);
            } else {
                rotation = atn::GetRotationFromDirection(move.GetNormalize());
                if (atn::Abs(rotation.y - mRotation.y) > (float)M_PI / 10.0f && speed < 0.0001f) {
                    speed = 1.0f;
                    isTurn = 1;
                }
            }
        } else {
            rotation = mRotation;
        }
    } else if (mCtrlMode == CONTROL_MODE_ACTION) {
        if (mActionMode == ACTION_MODE_NORMAL) {
            rotation = atn::GetRotationFromDirection(difference.GetNormalize());
            if (atn::Abs(rotation.y - mRotation.y) > (float)M_PI / 10.0f && speed < 0.0001f) {
                speed = 1.0f;
                isTurn = 1;
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, moveSpeed, 1);
    if (isTurn) {
        mPosition = position;
    }
}

void Em309Ghoul::SelectAction() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_DAMAGE) {
        return;
    }
    GameTask::Order()->GetCurrentScene();  // the result is not used
    PlayerTask* leader = PlayerManager::Order()->GetCharaTop();
    float targetPointDistance = 1e16f;
    float pointDistance = 1e16f;
    float targetDistance = 1e16f;
    float targetAngle = 1e16f;
    float leaderDistance = 1e16f;
    float leaderAngle = 1e16f;
    if (mBasePoints != 0 && mTarget != 0) {
        if (mCurrentBasePoint != 0) {
            atn::Vector3 difference = mTarget->GetPosition() - mCurrentBasePoint->mPosition;
            difference.y = 0.0f;
            targetPointDistance = difference.GetLength();
            atn::Vector3 offset = mPosition - mCurrentBasePoint->mPosition;
            pointDistance = offset.GetLengthXZ();
        }
        if (mTarget != 0) {
            atn::Vector3 difference = mTarget->GetPosition() - mPosition;
            targetDistance = difference.GetLengthXZ();
            targetAngle = atn::NormalizeAngle(atn::GetRotationFromDirection(difference).y - mRotation.y);
        }
        if (leader != 0) {
            atn::Vector3 difference = leader->GetPosition() - mPosition;
            leaderDistance = difference.GetLengthXZ();
            leaderAngle = atn::NormalizeAngle(atn::GetRotationFromDirection(difference).y - mRotation.y);
        }
    }
    if (mMoveState == MOVE_STATE_STAY) {
        if (mStayTimer > mStayTime) {
            mMoveState = MOVE_STATE_TO_BASE_POINT;
            return;
        }
    } else if (pointDistance < 10.0f) {
        mMoveState = MOVE_STATE_AT_POINT;
    } else if (mAttackCount > mAttackTime) {
        mMoveState = MOVE_STATE_TO_BASE_POINT;
    }

    int move;
    if (mNoMove) {
        move = 0;
    } else if (mMoveState == MOVE_STATE_STAY) {
        if (pointDistance > 15.0f) {
            move = 2;
        } else {
            move = 3;
        }
    } else if (mMoveState == MOVE_STATE_TO_BASE_POINT) {
        int isSame = 0;
        float distance1 = (mBasePoints[1]->mPosition - mTarget->GetPosition()).GetLength();
        float distance2 = (mBasePoints[2]->mPosition - mTarget->GetPosition()).GetLength();
        if (distance1 < distance2) {
            if (mCurrentBasePoint->mId == mBasePoints[1]->mId && pointDistance < 70.0f) {
                isSame = 1;
                mSameBaseCount++;
                mCurrentBasePoint = mBasePoints[1];
            } else {
                mSameBaseCount = 0;
                mCurrentBasePoint = mBasePoints[1];
            }
        } else {
            if (mCurrentBasePoint->mId == mBasePoints[2]->mId && pointDistance < 70.0f) {
                isSame = 1;
                mSameBaseCount++;
                mCurrentBasePoint = mBasePoints[2];
            } else {
                mSameBaseCount = 0;
                mCurrentBasePoint = mBasePoints[2];
            }
        }
        if (isSame) {
            move = 3;
        } else {
            move = 2;
        }
    } else {
        move = mMoveState == MOVE_STATE_AT_POINT;
    }

    int attack = 0;
    if (mMoveState == MOVE_STATE_STAY) {
        if (mActionTimer > mWaitTime && pointDistance < 20.0f) {
            if (targetDistance < 0.7f * db::GetSkill(db::SKILL_ID_GHOUL_ATTACK)->mEffect.mRadius) {
                attack = 1;
            } else if (atn::Fabs(targetAngle)) {  // BUG: the limit of the angle is missing.
                attack = 3;
            }
        }
    } else if (IsWallBeforePlayer()) {
        if (mTarget == leader) {
            if (leaderDistance < 40.0f && atn::Fabs(leaderAngle) < atn::math::DegreeToRadian(60.0f)) {
                attack = 2;
            }
        } else if (leaderDistance < 50.0f && atn::Fabs(leaderAngle) < atn::math::DegreeToRadian(60.0f)) {
            attack = 2;
        } else if (targetPointDistance < mBaseRadius) {
            if (targetDistance < 0.7f * db::GetSkill(db::SKILL_ID_GHOUL_ATTACK)->mEffect.mRadius &&
                atn::Fabs(targetAngle) < db::GetSkill(db::SKILL_ID_GHOUL_ATTACK)->mEffect.mAngle) {
                attack = 1;
            }
        } else if (atn::Fabs(targetAngle) < atn::math::DegreeToRadian(30.0f)) {
            attack = 3;
        }
    } else if (mActionTimer > mWaitTime) {
        if (targetPointDistance < mBaseRadius) {
            if (targetDistance < 0.7f * db::GetSkill(db::SKILL_ID_GHOUL_ATTACK)->mEffect.mRadius &&
                atn::Fabs(targetAngle) < db::GetSkill(db::SKILL_ID_GHOUL_ATTACK)->mEffect.mAngle) {
                attack = 1;
            }
        } else if (atn::Fabs(targetAngle) < atn::math::DegreeToRadian(30.0f)) {
            attack = 3;
        }
    }

    if (attack == 0 && (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE)) {
        if (move == 0) {
            mPointMove.Stop(0, 0, 0);
        } else if (move == 1) {
            MoveToChara(mTarget, -1.0f, 0);
        } else if (move == 2) {
            MoveToWarpPoint(mCurrentBasePoint->mId, 0);
        } else if (move == 3) {
            MoveToWarpPoint(mCurrentBasePoint->mId, 0);
        }
    }
    if (attack > 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    }
    if (attack == 1) {
        StartNormalAttack();
    } else if (attack == 2) {
        StartJumpAttack();
    } else if (attack == 3) {
        StartShake();
    }
}

void Em309Ghoul::StartNormalAttack() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_ATTACK;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS00, 0.0f, 0, 0, 0.1f, 1);
    wchar_t text[0x100];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_PUNCH), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em309Ghoul::StartShake() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_SHAKE;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    if (mTarget != 0) {
        mRotation = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition);
    }
}

void Em309Ghoul::StartJumpAttack() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_JUMP_ATTACK;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 0, 0, 0.1f, 1);
    wchar_t text[0x100];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_BRROW_OFF), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em309Ghoul::StartDamageRolling() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_DAMAGE_ROLLING;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
    mRollMove.Set(0.0f, 0.0f, mDamageRollingSpeed);
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRollRotation);
    mRollMove.Transform(matrix);
    mRotation = mRollRotation;
    mAttackRollingNext = 1;
    GameTask::instance_->SetLocalFlag(0xA4, 1);
    wchar_t text[0x100];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_ROLLING), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    if (mBoss) {
        GameTask::instance_->SetLocalFlag(0xA7, 1);
    }
    atn::eff::nbEffGroup(this, 0x190);
    atn::EffectManager::instance_->PlayEfp(mBs068Efp, &mModel, 1.0f);
}

void Em309Ghoul::StartAttackRolling() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_ATTACK_ROLLING;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
    mRollMove.Set(0.0f, 0.0f, 0.0f);
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    mRollMove.Transform(matrix);
    mRollRotation = mRotation;
    mAttackRollingNext = 0;
    mUnk15C4 = false;
    GameTask::instance_->SetLocalFlag(0xA4, 1);
    GameTask::instance_->SetLocalFlag(0xA5, 1);
    atn::eff::nbEffGroup(this, 0x190);
    atn::EffectManager::instance_->PlayEfp(mBs068Efp, &mModel, 1.0f);
}

void Em309Ghoul::StartFit() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_FIT;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    SetParam(mWeakParam);
    wchar_t text[0x100];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_FIT_DOOR), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_CHANCE), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    if (mBoss) {
        GameTask::instance_->SetLocalFlag(0xA8, 1);
    }
}

void Em309Ghoul::StartRollWait() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.ClearMotion(2, 0.0f);
    mActionMode = ACTION_MODE_ROLL_WAIT;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    GameTask::instance_->SetLocalFlag(0xA3, 1);
}

void Em309Ghoul::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mInactive = 1;
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 60) {
                atn::EffectManager::instance_->GroupClear(this, 0x12C, 1);
                if (db::GetSkill(db::SKILL_ID_CORPSE_BOMB) != 0) {
                    atn::eff::nbEffGroup(0, 0);
                    atn::EffectManager::instance_->PlayEfp(mUc027cEfp, &mModel, 1.0f);
                    atn::SE::Play("SE_EM309_001", mPosition, 1.0f, 0, -1);
                    BattleTask::instance_->GetHitId();  // the result is not used
                }
            } else if (mDeadTime == 50) {
                SetVisible(0);
            }
        } else {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF, 0, 0);
            atn::RenderConfig::instance_->SetFrameStep(1.0f);
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        atn::RenderConfig::instance_->SetFrameStep(0.5f);
        if (mDeadEfpWait > 0) {
            mDeadEfpWait--;
            if (mDeadEfpWait == 0) {
                atn::eff::nbEffGroup(this, 0x12C);
                atn::EffectManager::instance_->PlayEfp(mUc027aEfp, &mModel, 1.0f);
            }
        }
        if (mDeadKind) {
            if (mModel.GetMotionFrame(0) >= 16.0f && mModel.GetMotionFrame(0) < 17.0f) {
                atn::eff::nbEffGroup(this, 0x12D);
                atn::EffectManager::instance_->PlayEfp(mBu003Efp, mPosition, atn::constant::VEC3_ZERO, 1.0f);
            }
        } else {
            mPosition.z = -30.0f;
            mPosition.y = 0.0f;
            if (mPosition.x < 750.0f) {
                mRotation.y = (float)M_PI / 2.0f;
            } else if (mPosition.x > 880.0f) {
                mRotation.y = -(float)M_PI / 2.0f;
            } else if (atn::NormalizeAngle((float)M_PI / 2.0f - mRotation.y) <
                       atn::NormalizeAngle(-(float)M_PI / 2.0f - mRotation.y)) {
                mRotation.y = (float)M_PI / 2.0f;
            } else {
                mRotation.y = -(float)M_PI / 2.0f;
            }
            mRotation.x = 0.0f;
            mRotation.z = 0.0f;
            CalcBaseMatrix();
        }
    }

    // Camera of the scene, relative to the model.
    const atn::XSCameraAnimation* anim = mCameraFiles[mDeadKind].GetXsca()->GetInstance(0);
    atn::Camera camera(GameTask::Order()->GetCamera().mDrawCamera);
    atn::Matrix3x4 matrix;
    atn::Vector3 position;
    atn::Vector3 target;
    anim->GetKeyAnimVectorValue(position, atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_X,
                                atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_Y,
                                atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_Z, mCameraFrame);
    anim->GetKeyAnimVectorValue(target, atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_X,
                                atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_Y,
                                atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_Z, mCameraFrame);
    matrix = mModel.GetMatrix();
    if (mDeadKind) {
        matrix.RotateY((float)M_PI);
    }
    position.Transform(matrix);
    target.Transform(matrix);
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, target, position,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        position = entry.mContact;
    } else if (mModel.GetMotionFrame(0) > mModel.GetMotionFrame(0)) {  // BUG: never true, the camera is not slowed down
        float step = atn::RenderConfig::instance_->GetFrameStep();
        mCameraFrame += 0.5f * step;
    } else {
        float step = atn::RenderConfig::instance_->GetFrameStep();
        mCameraFrame += step;
    }
    camera.SetPosition(position);
    camera.SetTarget(target);
    float angle = atn::math::DegreeToRadian(
        anim->GetKeyAnim(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW, mCameraFrame));
    float aspectRate = camera.mAspectRate;
    camera.SetAngleOfView(2.0f * (float)atan((float)tan(0.5f * angle) / aspectRate));
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    atn::Vector3 rotation;
    anim->GetKeyAnimVectorValue(rotation, atn::XSCameraAnimation::ANIM_ELEMENT_ROTATION_X,
                                atn::XSCameraAnimation::ANIM_ELEMENT_ROTATION_Y,
                                atn::XSCameraAnimation::ANIM_ELEMENT_ROTATION_Z, mCameraFrame);
    up.Transform(atn::RotMatrix('z', atn::math::DegreeToRadian(rotation.z)));
    camera.SetUpVector(up);
    camera.CalcMatrix();
    atn::RenderManager::Order()->SetCamera(camera);
}

void Em309Ghoul::UpdateShake() {
    if (mActionState == 0) {
        if (mActionTimer > mChargeTime) {
            mActionTimer = 0;
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
            atn::eff::nbEffGroup(this, 0x12E);
            atn::EffectManager::instance_->PlayEfp(mSk030aEfp, &mModel, 1.0f);
            atn::eff::nbEffGroup(this, 0x140);
            atn::EffectManager::instance_->PlayEfp(mSk030bEfp, &mModel, 1.0f);
            wchar_t text[0x100];
            memset(text, 0, sizeof(text));
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GHOUL_SHOCK), mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        }
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_ACTION);
            mAttackCount++;
        }
        if (mActionTimer == 40) {
            mExplosionRowsActive = true;
        }
        if (mDebugDisp != 0) {
            atn::Vector3 left(0.0f, 0.0f, mShakeLength);
            left.Transform(atn::EulerMatrix(mRotation));
            left.Transform(atn::RotMatrix('y', atn::math::DegreeToRadian(-mShakeRot / 2.0f)));
            atn::Vector3 right(0.0f, 0.0f, mShakeLength);
            right.Transform(atn::EulerMatrix(mRotation));
            right.Transform(atn::RotMatrix('y', atn::math::DegreeToRadian(mShakeRot / 2.0f)));
            atn::DrawHelper::instance_->DrawLine(mPosition, left + mPosition, 100.0f,
                                                 atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb());
            atn::DrawHelper::instance_->DrawLine(mPosition, right + mPosition, 100.0f,
                                                 atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb());
        }
    }
}

void Em309Ghoul::UpdateAttackLong() {
    if (mActionState == 0) {
        if (mActionTimer > mChargeTime) {
            mActionTimer = 0;
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
        }
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
        }
    } else if (mActionState == 1) {
        atn::Vector3 direction(0.0f, 0.0f, 5.0f);
        atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
        direction.Transform(matrix);
        if ((float)mActionTimer > 30.0f) {
            mActionTimer = 0;
            atn::EffectManager::instance_->GroupClear(this, mEffectGroup, 0);
            mEffectGroup = 1000;
            mActionState = 0;
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mModel.ClearMotion(2, 0.0f);
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_ACTION);
            mAttackCount++;
        } else {
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, db::GetSkill(db::SKILL_ID_GHOUL_SHOCK_WAVE), battle->GetHitId(),
                            mPosition + direction * mActionTimer, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            atn::EffectManager::instance_->GroupClear(this, mEffectGroup, 0);
            atn::eff::nbEffGroup(this, ++mEffectGroup);
            atn::EffectManager::instance_->PlayEfp(mSk030bEfp, mPosition + direction * mActionTimer, mRotation, 1.0f);
        }
    }
}

void Em309Ghoul::UpdateJumpAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mActionState = 0;
        mActionTimer = 0;
        mHitId = BattleTask::instance_->GetHitId();
        mModel.ClearMotion(2, 0.0f);
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        mAttackCount++;
    }
    if (mModel.GetMotionFrame(0) >= 32.0f && mModel.GetMotionFrame(0) <= 45.0f) {
        atn::Vector3 hand = mModel.GetNodeMatrix("righthand")->GetTranslation();
        hand.y -= mJumpTgtOfsetY;
        atn::Vector3 difference = hand - PlayerManager::instance_->GetCharaTop()->GetPosition();
        float distance = difference.GetLengthXZ();
        atn::Vector3 rotation(PlayerManager::instance_->GetCharaTop()->GetRotation());
        float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
        atn::Vector3 offset(0.0f, 0.0f, 0.0f);
        if (atn::Abs(angle) > (float)M_PI / 2.0f) {
            offset.x = 5.0f;
        } else {
            offset.x = -5.0f;
        }
        offset.Transform(atn::RotMatrixZXY(rotation));
        if (distance < 20.0f) {
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, db::GetSkill(db::SKILL_ID_GHOUL_BLOW_OFF), 1000,
                            PlayerManager::instance_->GetCharaTop()->mPosition + offset, mRotation, 0.0f, 0, 30, -1, -1,
                            1.0f);
        }
        mRotation.y += atn::math::DegreeToRadian(180.0f / 28.0f);
        if (mDebugDisp != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(hand, 10.0f, 10000.0f, 0xFFFF0000);
        }
    }
}

void Em309Ghoul::UpdateDamageRolling() {
    int isHoming = 1;
    GameTask::instance_->SetCameraTarget(this);
    float rollingRot = mDamageRollingRot;
    float speed = 0.0f;
    if (mAttackRollingNext != 0) {
        rollingRot = mDamageRollingRot;
    }
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mRotation = mRollRotation;
            mRollMove.x = 0.0f;
            mRollMove.y = 0.0f;
            mRollMove.z = speed;
            atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
            mRollMove.Transform(matrix);
            mActionState = 0;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 0, 0.1f, 1);
            mActionTimer = 0;
        }
        float rate = 1.0f;
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK04A) {
            // The start of the roll: turns, rises and gets faster.
            float angle = atn::NormalizeAngle(mRollRotation.y - mRotation.y);
            if (angle > 0.0f) {
                mRotation.y -= angle / mModel.GetMotionEndFrame(0);
            } else {
                mRotation.y += angle / mModel.GetMotionEndFrame(0);
            }
            if (mRotation.y < angle / mModel.GetMotionEndFrame(0) &&
                mRotation.y > -1.0f * (angle / mModel.GetMotionEndFrame(0))) {
                mRotation.y = mRollRotation.y;
            }
            if (mModel.GetMotionFrame(0) >= 7.99999f) {
                rate = (mModel.GetMotionFrame(0) - 8.0f) / (mModel.GetMotionEndFrame(0) - 8.0f);
            } else {
                rate = 0.0f;
            }
            if (speed < 10.0f) {
                speed += 10.0f / mModel.GetMotionEndFrame(0);
            } else {
                speed = 10.0f;
            }
        } else {
            speed = 10.0f;
        }
        mRollMove.x = 0.0f;
        mRollMove.y = 0.0f;
        mRollMove.z = speed;
        atn::Vector3 rotation;
        rotation.x = 0.0f;
        rotation.y = mRotation.y;
        rotation.z = 0.0f;
        atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
        mRollMove.Transform(matrix);

        int isHit = 0;
        atn::ColliResult entry;
        atn::Sphere sphere;
        sphere.mCenter = mPosition;
        sphere.mCenter.y += 16.0f * (1.0f - rate);
        sphere.mRadius = mColliRadius;
        if (atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, mRollMove, sphere.mRadius,
                                                     atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0) &&
            (entry.mFlags & atn::ColliResult::HIT_WALL) == atn::ColliResult::HIT_WALL) {
            // Bounces off a wall, more and more towards the centre.
            atn::SE::Play("SE_EM309_016", entry.mPosition, 1.0f, 0, -1);
            atn::Vector3 direction;
            atn::Vector3 end = sphere.mCenter + mRollMove.GetNormalize() * 50.0f;
            atn::ColliResult wall;
            if (atn::ColliList::instance_->FindSegmentHit(&wall, sphere.mCenter, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0)) {
                direction = mRollMove;
                direction.y = 0.0f;
                direction.Transform(atn::RotMatrix(wall.mNormal, (float)M_PI));
                direction = -direction;
                direction.Normalize();
            } else {
                atn::Vector3 next = sphere.mCenter + mRollMove;
                direction = entry.mPosition - next;
                direction.y = 0.0f;
                direction.Normalize();
            }
            mPosition = entry.mPosition;
            mPosition.y -= 16.0f * (1.0f - rate);
            isHit = 1;
            atn::Vector3 homing = mCenterPosition - mPosition;
            homing.y = 0.0f;
            homing.Normalize();
            if (mRollHitCount >= 5) {
                float dot = homing.Dot(direction);
                if (dot > 0.9659258f) {
                    direction = homing;
                } else if (dot < 0.0f) {
                    direction = atn::Lerp(direction, -homing, (mRollHitCount - 5) / 5.0f);
                } else {
                    direction = atn::Lerp(direction, homing, (mRollHitCount - 5) / 5.0f);
                }
            }
            mRollRotation.y = atn::GetRotationFromDirection(direction).y;
            mRotation = mRollRotation;
            mRollRotation.y = mRotation.y;
            atn::Vector3 rotation;
            rotation.x = 0.0f;
            rotation.y = mRotation.y;
            rotation.z = 0.0f;
            atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
            mRollMove.x = 0.0f;
            mRollMove.y = 0.0f;
            mRollMove.z = 25.0f + speed;
            mRollMove.Transform(matrix);
            mHitPosition = entry.mPosition;
            mHitRollMove = mRollMove;
            GameTask::Order()->GetCamera().SetShake(1, 0.5f, 0.5f);
            mRollHitCount++;
        }
        if (mRollHitCount > 5 && isHoming) {
            atn::Vector3 difference = mCenterPosition - mPosition;
            float distance = difference.GetLengthXZ();
            if (distance < 30.0f) {
                mActionTimer = 0;
                atn::Vector3 target;
                target = mCenterPosition;
                atn::Vector3 targetRotation(0.0f, 0.0f, 0.0f);
                if (mCenterPoint != 0) {
                    targetRotation.x = 0.0f;
                    targetRotation.y = (float)M_PI + targetRotation.y;
                    targetRotation.z = 0.0f;
                }
                mRollRotation = targetRotation - mRotation;
                mRollRotation.y = atn::NormalizeAngle(mRollRotation.y);
                mRollMove = (target - mPosition) / 21.0f;
                mRollMove.y = 0.0f;
                mActionState = 1;
                GameTask::Order()->GetCamera().SetShake(30, 1.0f, 0.8f);
                mActionTimer = 0;
                mRollHitCount = 0;
            } else {
                if (!isHit) {
                    mPosition += mRollMove;
                }
                mRotation.x += atn::math::DegreeToRadian(rollingRot);
            }
        } else {
            if (!isHit) {
                mPosition += mRollMove;
            }
            mRotation.x += atn::math::DegreeToRadian(rollingRot);
        }
        mPosition.y = 16.0f * rate;
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK04A) {
            mRotation.x = 0.0f;
        }
        if (mActionTimer > mNoHitFrame) {
            atn::Vector3 hips = mModel.GetNodeMatrix("hips")->GetTranslation();
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, db::GetSkill(db::SKILL_ID_GHOUL_ROLL), 1000, hips, mRotation, 0.0f, 0, mHitLag, -1,
                            -1, 1.0f);
        }
    } else if (mActionState == 1) {
        mRotation.y = (float)M_PI + mCenterPoint->mRotationY;
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mPosition = mCenterPosition;
        mPosition.y += 16.0f;
        StartFit();
        atn::EffectManager::instance_->GroupClear(this, 0x190, 1);
        atn::eff::nbEffGroup(this, 0x130);
        atn::EffectManager::instance_->PlayEfp(mBu002Efp, mGimmick2058->GetCurrentModel(), 1.0f);
        GameTask::instance_->SetLocalFlag(0xA4, 0);
    }
}

void Em309Ghoul::UpdateAttackRolling() {
    float rollingRot = mAttackRollingRot;
    atn::Vector3 target(0.0f, 0.0f, 0.0f);
    if (mPoint1104 != 0) {
        target = mPoint1104->mPosition;
    }
    atn::Vector3 toTarget = atn::GetRotationFromDirection((target - mCenterPosition).GetNormalize());
    atn::Vector3 toCenter = atn::GetRotationFromDirection((mCenterPosition - target).GetNormalize());
    if (mActionState == 0) {
        mRotation.y = mCenterPoint->mRotationY;
        float rate;
        if (mModel.GetMotionFrame(0) >= 7.99999f) {
            rate = (mModel.GetMotionFrame(0) - 8.0f) / (mModel.GetMotionEndFrame(0) - 8.0f);
        } else {
            rate = 0.0f;
        }
        mPosition.y += 16.0f * rate;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 0, 0.1f, 1);
            atn::Vector3 rotation1 = atn::GetRotationFromDirection((target - mPosition).GetNormalize());
            atn::Vector3 rotation2 = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize());
            mRollGoal = ROLL_GOAL_TARGET;
            mRotation.y = rotation1.y;
            atn::Vector3 rotation(mRotation);
            rotation.x = 0.0f;
            mRollMove.Set(0.0f, 0.0f, mAttackRollingSpeed);
            atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
            mRollMove.Transform(matrix);
            mCurrentBasePoint = mBasePoints[mBaseIndex];
            if (mBaseIndex == 1) {
                mBaseIndex = 2;
            } else {
                mBaseIndex = 1;
            }
            mPosition.y = 16.0f;
            mActionState = 1;
            GameTask::Order()->GetCamera().SetShake(1, 0.5f, 0.5f);
        }
    } else if (mActionState == 1) {
        int isHit = 0;
        mPosition += mRollMove;
        mPosition.y = 16.0f;
        mRotation.x += atn::math::DegreeToRadian(rollingRot);
        if (mRollGoal == ROLL_GOAL_BASE_POINT) {
            atn::Vector3 difference = mCurrentBasePoint->mPosition - mPosition;
            if (difference.GetLengthXZ() < 20.0f) {
                mPosition = mCurrentBasePoint->mPosition;
                mRotation.x = 0.0f;
                StartRollWait();
                atn::EffectManager::GetInstance()->GroupClear(this, 0x190, 1);
                GameTask::Order()->SetLocalFlag(0xA4, 0);
            }
        } else if (mRollGoal == ROLL_GOAL_CENTER) {
            atn::Vector3 difference = mCenterPosition - mPosition;
            if (difference.GetLengthXZ() < 20.0f) {
                mRotation.y = toTarget.y;
                mPosition = mCenterPosition;
                mRollGoal = ROLL_GOAL_TARGET;
                isHit = 1;
                mRollHitCount++;
            }
        } else if (mRollGoal == ROLL_GOAL_TARGET) {
            atn::Vector3 difference = target - mPosition;
            if (difference.GetLengthXZ() < 20.0f) {
                mRotation.y = toCenter.y;
                mPosition = target;
                mRollGoal = ROLL_GOAL_CENTER;
                isHit = 1;
                mRollHitCount++;
            }
        }
        if (mRollHitCount > 2) {
            atn::Vector3 difference = mCurrentBasePoint->mPosition - mPosition;
            mRotation.y = atn::GetRotationFromDirection(difference.GetNormalize()).y;
            isHit = 1;
            mRollGoal = ROLL_GOAL_BASE_POINT;
            mRollHitCount = 0;
        }
        if (isHit) {
            atn::SE::Play("SE_EM309_016", mPosition, 1.0f, 0, -1);
            atn::Vector3 rotation(mRotation);
            rotation.x = 0.0f;
            mRollMove.Set(0.0f, 0.0f, mAttackRollingSpeed);
            atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
            mRollMove.Transform(matrix);
            mRollMove.y = 0.0f;
            GameTask::Order()->GetCamera().SetShake(1, 0.5f, 0.5f);
        }
        atn::Vector3 hips = mModel.GetNodeMatrix("hips")->GetTranslation();
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_GHOUL_ROLL);
        BattleTask::Order()->Explode(this, skill, 1000, hips, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em309Ghoul::UpdateFit() {
    if (mActionState == 0) {
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK05A) {
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK05B, 0.0f, 1, 0, 0.1f, 1);
                atn::eff::nbEffGroup(this, 0x131);
                atn::EffectManager::instance_->PlayEfp(mBu004Efp, mGimmick2058->GetCurrentModel(), 1.0f);
                return;
            }
            if (mModel.GetMotionFrame(0) <= 10.0f) {
                mPosition.y -= 18.0f / 11.0f;
            }
        }
        if (mActionTimer > mFitTime * 30) {
            SetParam(mNormalParam);
            StartAttackRolling();
            atn::EffectManager::instance_->GroupClear(this, 0x131, 1);
            GameTask::instance_->SetLocalFlag(0xA2, 1);
            mActionTimer = 0;
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mPosition.y = 0.0f;
            if (mAttackRollingNext == 1) {
                StartAttackRolling();
                mMoveState = MOVE_STATE_AT_POINT;
                mUnk15EC = 0;
            } else {
                StartAttackRolling();
            }
            mAttackCount = 1;
        }
        if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) < 20.0f) {
            atn::EffectManager::instance_->GroupClear(this, 0x131, 1);
            atn::eff::nbEffGroup(this, 0x132);
            atn::EffectManager::instance_->PlayEfp(mBu003Efp, mGimmick2058->GetCurrentModel(), 1.0f);
            SetParam(db::GetCharaParam("em_dg010Boss"));
            UpdateStatus();
        }
        if (mModel.GetMotionFrame(0) >= 25.0f && mModel.GetMotionFrame(0) < 26.0f) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
        }
        mRotation.y += 2.0f * (float)M_PI / (1.0f + mModel.GetMotionEndFrame(0));
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        atn::Vector3 move(0.0f, 0.0f, 50.0f / mModel.GetMotionEndFrame(0));
        move.Transform(atn::RotMatrix('y', scene->FindPoint(901)->mRotationY));
        mPosition -= move;
    }
}

bool Em309Ghoul::IsWallBeforePlayer() {
    CharaTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector2 own(mPosition.x, mPosition.z);
    atn::Vector2 target(0.0f, 0.0f);
    if (player == 0) {
        return false;
    }
    target.Set(player->GetPosition().x, player->GetPosition().z);
    for (int i = 0; i < 2; i++) {
        if ((mWallEnds[i][1] - mWallEnds[i][0]).Cross(target - mWallEnds[i][0]) *
                    (mWallEnds[i][1] - mWallEnds[i][0]).Cross(own - mWallEnds[i][0]) <
                0.0f &&
            (target - own).Cross(mWallEnds[i][0] - own) * (target - own).Cross(mWallEnds[i][1] - own) < 0.0f) {
            mPlayerBehindWall = player;
            return true;
        }
        if (mDebugDisp != 0) {
            atn::Vector3 lines[2][2];
            for (int j = 0; j < 2; j++) {
                lines[j][0].Set(mWallEnds[j][0].x, 30.0f, mWallEnds[j][0].y);
                lines[j][1].Set(mWallEnds[j][1].x, 30.0f, mWallEnds[j][1].y);
                atn::DrawHelper::instance_->DrawLine(lines[j][0], lines[j][1], 5000.0f,
                                                     atn::Color(255.0f, 0.0f, 0.0f, 255.0f).ToArgb());
                atn::DrawHelper::instance_->DrawLine(player->GetPosition(), mPosition, 1000.0f,
                                                     atn::Color(0.0f, 0.0f, 255.0f, 255.0f).ToArgb());
            }
        }
    }
    return false;
}

void Em309Ghoul::UpdateExplosionRows() {
    if (mExplosionRowsTimer > 90) {
        mExplosionRowsTimer = 0;
        mExplosionRowsActive = false;
        for (int i = 1000; i < mEffectGroup; i++) {
            atn::EffectManager::instance_->GroupClear(this, i, 0);
        }
        atn::EffectManager::instance_->GroupClear(this, 0x66, 0);
        mEffectGroup = 1000;
    } else {
        atn::Vector3 center(0.0f, 0.0f, 10.0f);
        atn::Vector3 left(0.0f, 0.0f, 10.0f);
        atn::Vector3 right(0.0f, 0.0f, 10.0f);
        atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
        center.Transform(matrix);
        atn::Vector3 leftRotation(mRotation);
        leftRotation.y += (float)M_PI / 24.0f;
        atn::Matrix3x4 leftMatrix = atn::EulerMatrix(leftRotation);
        left.Transform(leftMatrix);
        atn::Vector3 rightRotation(mRotation);
        rightRotation.y += -(float)M_PI / 24.0f;
        atn::Matrix3x4 rightMatrix = atn::EulerMatrix(rightRotation);
        right.Transform(rightMatrix);
        center = center * mExplosionRowsTimer;
        // BUG: left and right were meant, their own directions are lost.
        left = center * mExplosionRowsTimer;
        right = center * mExplosionRowsTimer;
        center.y = 10.0f;
        left.y = 10.0f;
        right.y = 10.0f;
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_GHOUL_SHOCK_WAVE), 2000, mPosition + center,
                                     mRotation, 0.0f, 0, 30, -1,
                                       -1, 1.0f);
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_GHOUL_SHOCK_WAVE), 2000, mPosition + left,
                                     leftRotation, 0.0f, 0, 30, -1,
                                       -1, 1.0f);
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_GHOUL_SHOCK_WAVE), 2000, mPosition + right,
                                     rightRotation, 0.0f, 0, 30,
                                       -1, -1, 1.0f);
        if (mExplosionRowsTimer % 2 == 0) {
            atn::EffectManager::instance_->GroupClear(this, mEffectGroup - 3, 1);
        }
        mExplosionRowsTimer++;
    }
}

void Em309Ghoul::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em309_ghoul");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("WaitTime", &mWaitTime, 0, 3000, 30, 0, 0);
    folder->AddInt("StayTime", &mStayTime, 0, 299970, 30, 0, 0);
    folder->AddFloat("BaseRadius", &mBaseRadius, 10.0f, 1000.0f, 10.0f, 0, 0);
    folder->AddInt("ChargeTime", &mChargeTime, 0, 3000, 30, 0, 0);
    folder->AddFloat("ShakeRot", &mShakeRot, 0.0f, 180.0f, 10.0f, 0, 0);
    folder->AddFloat("ShakeGap", &mShakeGap, 0.0f, 180.0f, 10.0f, 0, 0);
    folder->AddFloat("ShakeLength", &mShakeLength, 0.0f, 300.0f, 10.0f, 0, 0);
    folder->AddInt("AllDirCharaNum", &mAllDirCharaNum, 0, 5, 1, 0, 0);
    folder->AddInt("AllDirCharaNum", &mAllDirCharaNum, 0, 5, 1, 0, 0);  // added twice
    folder->AddFloat("AttackLenge", &mAttackLenge, 0.0f, 100.0f, 0.1f, 0, 0);
    folder->AddFloat("DamageRollingSpeed", &mDamageRollingSpeed, 0.0f, 100.0f, 0.1f, 0, 0);
    folder->AddFloat("DamageRollingRot", &mDamageRollingRot, 0.0f, 180.0f, 0.1f, 0, 0);
    folder->AddFloat("AttackRollingSpeed", &mAttackRollingSpeed, 0.0f, 100.0f, 0.1f, 0, 0);
    folder->AddFloat("AttackRollingRot", &mAttackRollingRot, 0.0f, 180.0f, 0.1f, 0, 0);
    folder->AddBool("AttackKey", &mAttackKey, 0, 0);
    folder->AddInt("RollTime", &mRollTime, 0, 9999, 1, 0, 0);
    folder->AddInt("AttackTime", &mAttackTime, 0, 9999, 1, 0, 0);
    folder->AddInt("RollWait", &mRollWait, 0, 9999, 1, 0, 0);
    folder->AddInt("FitTime", &mFitTime, 0, 99, 1, 0, 0);
    folder->AddFloat("ColliRadius", &mColliRadius, 0.0f, 100.0f, 0.1f, 0, 0);
    folder->AddInt("NoHitFrame", &mNoHitFrame, 0, 9999, 1, 0, 0);
    folder->AddInt("HitLag", &mHitLag, 0, 9999, 1, 0, 0);
    folder->AddFloat("headSpeareRadius", &mHeadSpeareRadius, 0.0f, 100.0f, 0.1f, 0, 0);
    folder->AddFloat("headSpeareOfs", &mHeadSpeareOfs, 0.0f, 100.0f, 0.1f, 0, 0);
    folder->AddFloat("JumpTgtOfsetY", &mJumpTgtOfsetY, 0.0f, 100.0f, 0.1f, 0, 0);
}

void Em309Ghoul::Draw() {
    BattleCharaTask::Draw();
    if (mDebugDisp != 0) {
        atn::Vector3 end = mRollMove * 100.0f + mPosition;
        atn::DrawHelper::instance_->DrawArrow(mPosition, end, 1000.0f, -1.0f, 0xFF0000FF);
        atn::DrawHelper::instance_->DrawLineSphere(mCenterPosition, mColliRadius, 1000.0f, 0xFFFFFFFF);
    }
}
