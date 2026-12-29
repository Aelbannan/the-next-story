#include "Em310Gargoyle.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "BattleTask.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "atn/Color.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/Keyboard.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static Em310Gargoyle::BattleParam sBattles[3] = {
    {901, 201, 204, 202, 209, 1001, 1002, 1003, 1004, 1005, {{1011, 1012}, {1021, 1022}, {1031, 1032}, {1041, 1042}}},
    {902, 202, 205, 203, 210, 1101, 1102, 1103, 1104, 1105, {{1111, 1112}, {1121, 1122}, {1131, 1132}, {1141, 1142}}},
    {903, 203, 206, 201, 211, 1201, 1202, 1203, 1204, 1205, {{1211, 1212}, {1221, 1222}, {1231, 1232}, {1241, 1242}}},
};

Em310Gargoyle::Em310Gargoyle(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mDiveState(0),
      mFrame(0),
      mUnk14B8(0),
      mFlySpeed(1.0f),
      mUnk14C8(0),
      mUnk14CC(0.0f),
      mShootTimer(0),
      mShotCount(0),
      mUnk14DC(0),
      mReloadTimer(0),
      mShooting(false),
      mUnk14EC(0),
      mUnk14F0(false),
      mIsShotDown(false),
      mRemoveRiders(true),
      mRoutePoint(0),
      mPrevRoutePoint(0),
      mTilt(0.0f),
      mDamageCalcMode(2),
      mShootStarted(false),
      mUnk15F1(false),
      mDebugDisp(0),
      mBulletRotX(1.3f),
      mBulletRotY(0.5f) {
    const GameScene* scene = GameTask::instance_->GetCurrentScene();
    mBattleIndex = point->mId - 901;
    mBattleParam = sBattles[mBattleIndex];
    for (int i = 0; i < 4; i++) {
        mBattleParam.mDiveDirections[i] = scene->FindPoint(mBattleParam.mDivePoints[i].mEnd)->mPosition -
                             scene->FindPoint(mBattleParam.mDivePoints[i].mStart)->mPosition;
    }
    for (int i = 0; i < 3; i++) {
        mRiders[i] = 0;
        mRide[i] = 0;
    }
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    while (true) {
        const char* cell = csv.GetNextCell();
        if (cell == 0 || strcmp(cell, "") == 0) {
            break;
        }
        if (strncmp(cell, "ride1", 5) == 0) {
            mRide[0] = atn::atoi(cell + 6);
        } else if (strncmp(cell, "ride2", 5) == 0) {
            mRide[1] = atn::atoi(cell + 6);
        } else if (strncmp(cell, "ride3", 5) == 0) {
            mRide[2] = atn::atoi(cell + 6);
        } else if (strncmp(cell, "sp", 2) == 0) {
            mBattleParam.mStartPointId = atn::atoi(cell + 3);
        } else if (strncmp(cell, "ep", 2) == 0) {
            mBattleParam.mEndPointId = atn::atoi(cell + 3);
        }
    }
    mRidersDropped = false;
    mUc037Efp.LoadRequest("ef_uc037.efp");
    mCm008Efp.LoadRequest("ef_cm008.efp");
}

Em310Gargoyle::~Em310Gargoyle() {}

bool Em310Gargoyle::Query() {
    if (!IsLoading() && !mUc037Efp.IsLoading() && !mCm008Efp.IsLoading()) {
        for (int i = 0; i < 3; i++) {
            mRiders[i] = EnemyManager::instance_->FindByScriptId(mRide[i]);
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        atn::MindowsFolder* folder = mMindows.CreateFolder("em310");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        folder->AddInt("DamageCalcMode", &mDamageCalcMode, 0, 2, 1, 0, 0);
        folder->AddFloat("BulletRotX", &mBulletRotX, -3.14f, 3.14f, 0.01f, 0, 0);
        folder->AddFloat("BulletRotY", &mBulletRotY, -3.14f, 3.14f, 0.01f, 0, 0);
        mPointMove.SetMovePointType(2);
        mTurnRate = 1.0f;
        mShowHateLine = 0;
        mActionMode = ACTION_MODE_WAIT;
        SetControlMode(CONTROL_MODE_ACTION);
        return true;
    }
    return false;
}

void Em310Gargoyle::Execute() {
    if (!GameTask::instance_->GetLocalFlag(mBattleParam.mAppearFlag)) {
        mAIData.mBattleMode = 0;
        return;
    }
    switch (mDamageCalcMode) {
    case 0:
        mInfoDistanceRate = 1.0f;
        mBoss = 0;
        break;
    case 1:
    case 2:
        mInfoDistanceRate = 0.003f;
        mBoss = 1;
        mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
        break;
    }
    mMotionSpeeds.x = 1.0f;
    mMotionSpeeds.y = 1.0f;
    mMotionSpeeds.z = 1.0f;
    mFrame++;
    mStatus.ClearCondition(CharaStatus::COND_DEAD);
    if (mRemoveRiders) {
        if (mRiders[0] != 0) {
            mRiders[0]->GetAIData()->mBattleMode = 0;
            mRiders[0]->Deactivate();
        }
        if (mRiders[1] != 0) {
            mRiders[1]->GetAIData()->mBattleMode = 0;
            mRiders[1]->Deactivate();
        }
        if (mRiders[2] != 0) {
            mRiders[2]->GetAIData()->mBattleMode = 0;
            mRiders[2]->Deactivate();
        }
    }
    mAIData.mBattleMode = 1;
    if (mAIData.mBattleMode == 0) {
        SetControlMode(CONTROL_MODE_ACTION);  // never reached; the game has the call without its arguments (0x8030A97C)
    } else {
        switch (mActionMode) {
        case ACTION_MODE_FLY_ROUND:
            UpdateFlyRound();
            break;
        case ACTION_MODE_DIVE_ATTACK:
            UpdateDiveAttack();
            break;
        default:
            StartFlyRound(1);
            break;
        }
    }
    Update();

    int riders = GameTask::instance_->GetLocalFlag(mBattleParam.mRiderCountFlag);
    if (riders == 1) {
        if (!mRidersDropped && mRiders[1] != 0 && mRiders[2] != 0) {
            mRiders[1]->GetAIData()->mBattleMode = 0;
            mRiders[1]->Deactivate();
            mRiders[2]->GetAIData()->mBattleMode = 0;
            mRiders[2]->Deactivate();
            mRiders[1]->mAttachMatrix = mModel.GetNodeMatrix("seatpoint_LF");
            mRiders[2]->mAttachMatrix = mModel.GetNodeMatrix("seatpoint_RF");
            for (int i = 1; i <= 2; i++) {
                mRiders[i]->GetModel()->SetMotion(0, MOTION_ID::CH_CRN00, 0.0f, 1, 0, 0.1f, 1);
                mRiders[i]->GetModel()->SetMotionSpeed(0, 0.0f);
                mRiders[i]->GetModel()->SetActiveSetNum(1);
                mRiders[i]->GetModel()->SetMotionWeight(0, 1.0f);
                mRiders[i]->mInWater = 1;
                mRiders[i]->Update();
            }
        }
    } else if (riders == 2) {
        if (!mRidersDropped && mRiders[0] != 0) {
            mRiders[0]->GetAIData()->mBattleMode = 0;
            mRiders[0]->Deactivate();
            mRiders[0]->mAttachMatrix = mModel.GetNodeMatrix("seatpoint_RF");
            mRiders[0]->GetModel()->SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
            mRiders[0]->GetModel()->SetMotionSpeed(0, 0.0f);
            mRiders[0]->GetModel()->SetActiveSetNum(1);
            mRiders[0]->GetModel()->SetMotionWeight(0, 1.0f);
            mRiders[0]->Update();
        }
    }

    if (mDebugDisp) {
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'K')) {
            StartFlyRound(1);
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'L')) {
            StartDiveAttack();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'M')) {
            GameTask::instance_->SetLocalFlag(102, 4);
        }
    }
}

void Em310Gargoyle::Draw() {
    if (!GameTask::Order()->GetLocalFlag(mBattleParam.mAppearFlag)) {
        return;
    }
    DrawRegister();
    int riders = GameTask::Order()->GetLocalFlag(mBattleParam.mRiderCountFlag);
    if (riders == 1) {
        if (!mRidersDropped && mRiders[1] != 0 && mRiders[2] != 0) {
            mRiders[1]->DrawRegister();
            mRiders[2]->DrawRegister();
        }
    } else if (riders == 2) {
        if (!mRidersDropped && mRiders[0] != 0) {
            mRiders[0]->DrawRegister();
        }
    }
    if (mDebugDisp) {
        for (int i = 0; i < 3; i++) {
            char text[8];  // room for one digit only (stack slots 0x08 and 0x10 of Em310Gargoyle::Draw)
            sprintf(text, "flag::%d", GameTask::Order()->GetLocalFlag(201 + i));
            atn::DrawHelper::GetInstance()->DrawFont(200.0f, 100.0f + i * 10, 10000.0f, 10.0f, 10.0f, text,
                                                     atn::Color(0.0f, 0.5f, 0.0f, 1.0f).ToArgb(), 1, 1, 0.0f, 0);
        }

        atn::Matrix3x4 frontMatrix = atn::EulerMatrix(mRotation);
        atn::Matrix3x4 leftMatrix = atn::EulerMatrix(mRotation);
        atn::Matrix3x4 rightMatrix = atn::EulerMatrix(mRotation);
        atn::Vector3 front(0.0f, 0.0f, 5000000.0f);
        atn::Vector3 left(0.0f, 0.0f, 5000000.0f);
        atn::Vector3 right(0.0f, 0.0f, 5000000.0f);
        front.Transform(frontMatrix);
        atn::DrawHelper::GetInstance()->DrawLine(mPosition, mPosition + front, 100.0f,
                                                 atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb());
        leftMatrix.RotateY(80.0f);
        left.Transform(leftMatrix);
        rightMatrix.RotateY(-80.0f);
        right.Transform(rightMatrix);
        atn::DrawHelper::GetInstance()->DrawLine(mPosition, mPosition + left, 100.0f,
                                                 atn::Color(1.0f, 0.0f, 0.0f, 1.0f).ToArgb());
        atn::DrawHelper::GetInstance()->DrawLine(mPosition, mPosition + right, 100.0f,
                                                 atn::Color(1.0f, 0.0f, 0.0f, 1.0f).ToArgb());

        for (int i = 0; i < 4; i++) {
            GameScene* scene = GameTask::Order()->GetCurrentScene();
            atn::Color color(0.0f, 0.0f, 0.0f, 0.0f);
            color.Set(0.25f * i, 0.25f * i, 0.25f * i, 1.0f);
            atn::Vector3 rotation = atn::GetRotationFromDirection(mBattleParam.mDiveDirections[i]).GetNormalize();
            rotation.x = 0.0f;
            rotation.z = 0.0f;
            atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
            atn::Vector3 direction(0.0f, 0.0f, 1000.0f);
            direction.Transform(matrix);
            atn::DrawHelper::GetInstance()->DrawLine(
                scene->FindPoint(mBattleParam.mDivePoints[i].mStart)->mPosition,
                scene->FindPoint(mBattleParam.mDivePoints[i].mStart)->mPosition + direction, 1000.0f, color.ToArgb());
            char text[32];
            sprintf(text, "rot[%d]%f", i,
                    atn::RadToDeg(
                        (atn::GetRotationFromDirection(mBattleParam.mDiveDirections[i]) - mRotation).GetNormalize().y));
            atn::DrawHelper::GetInstance()->DrawFont(300.0f, 100 + i * 10, 1000.0f, 20.0f, 10.0f, text, color.ToArgb(),
                                                     1, 1, 0.0f, 0);
        }
    }
}

void Em310Gargoyle::Damaged(AttackInfo& info, int unused) {
    switch (mDamageCalcMode) {
    case 1:
        if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_BURST_ARROW) {
            info.mFlags |= AttackInfo::FLAG_CRITICAL | AttackInfo::FLAG_NO_DEFENSE;
        }
        EnemyTask::Damaged(info, unused);
        break;
    case 2:
    case 0:
        if (info.mSkill != 0 &&
            (info.mSkill->mId == db::SKILL_ID_BURST_ARROW || info.mSkill->mId == db::SKILL_ID_WEAPON_BURST_ARROW)) {
            info.mFlags |= AttackInfo::FLAG_NO_DEFENSE;
        } else {
            info.mResult.mAmount = 0;
            info.mIsPopupShown = 1;
            break;
        }
        if ((info.mHitPosition - mModel.GetNodeMatrix("head")->GetTranslation()).GetSquareLength() < 900.0f) {
            info.mFlags |= AttackInfo::FLAG_HEAD_SHOT;
        }
        ApplyDamage(info);
        DamagedSub(info);
        if (mDamageCalcMode == 0) {
            mStatus.mBaseParam.mDef = 1000.0f;
        }
        break;
    }
}

void Em310Gargoyle::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        if (!mIsShotDown) {
            mIsShotDown = true;
            GameTask::instance_->SetLocalFlag(207, 1);
            GameTask::instance_->SetLocalFlag(102, GameTask::instance_->GetLocalFlag(102) + 1);
            mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 0, 0.1f, 1);
            if (GameTask::instance_->GetLocalFlag(102) <= 3) {
                atn::eff::nbEffGroup(this, 100);
                atn::EffectManager::instance_->PlayEfp(mUc037Efp, &mModel, 1.0f);
            }
        }
    } else if (info.mResult.mAmount > mStatus.GetMaxHP() * 0.05f) {
        mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em310Gargoyle::MoveOnCurve(const atn::Vector3* points, float rate) {
    atn::Vector3 position =
        atn::CatmullRom(points[0], points[1], points[2], points[3], rate < 1.0f ? rate : 1.0f);
    atn::Vector3 direction = position - mPosition;
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    mPosition = position;

    atn::Vector3 before = points[1] - points[0];
    atn::Vector3 now = points[2] - points[1];
    atn::Vector3 after = points[3] - points[2];
    if (before.GetSquareLength() < 0.0001f) {
        before = now;
    }
    if (after.GetSquareLength() < 0.0001f) {
        after = now;
    }
    before.Normalize();
    now.Normalize();
    after.Normalize();
    float angleBefore = atn::GetRotationFromDirection(before).y;
    float angleNow = atn::GetRotationFromDirection(now).y;
    float angleAfter = atn::GetRotationFromDirection(after).y;
    float turnBefore = atn::NormalizeAngle(angleNow - angleBefore);
    float turnAfter = atn::NormalizeAngle(angleAfter - angleNow);
    float tilt = -atn::Lerp(turnBefore, turnAfter, rate);
    tilt *= 0.8f;
    tilt += mTilt;
    mTilt *= 0.8f;
    mRotation.x = rotation.x;
    mRotation.y = rotation.y;
    mRotation.z = 0.1f * (tilt - mRotation.z) + mRotation.z;
}

void Em310Gargoyle::FlyOnRoute() {
    mFlySpeed += (4.0f - mFlySpeed) * 0.2f;
    int first = GameTask::instance_->GetCurrentScene()->GetMovePointNo(mBattleParam.mStartPointId);
    int last = GameTask::instance_->GetCurrentScene()->GetMovePointNo(mBattleParam.mEndPointId);
    int route[4];
    route[0] = mPrevRoutePoint;
    route[1] = mRoutePoint;
    route[2] = GameTask::instance_->GetCurrentScene()->GetNextPoint(route[1], last);
    if (route[2] == 0) {
        route[2] = first;
    }
    route[3] = GameTask::instance_->GetCurrentScene()->GetNextPoint(route[2], last);
    if (route[3] == 0) {
        route[3] = first;
    }
    atn::Vector3 points[4];
    for (int i = 0; i < 4; i++) {
        points[i] = GameTask::instance_->GetCurrentScene()->GetMovePointByNo(route[i])->mPosition;
    }
    mRouteRate += mFlySpeed / (points[2] - points[1]).GetLength();
    MoveOnCurve(points, mRouteRate);
    if (mRouteRate >= 1.0f) {
        mPrevRoutePoint = mRoutePoint;
        mRoutePoint = route[2];
        mRouteRate = 0.0f;
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_WKN00) {
            atn::Vector3 now = points[2] - points[1];
            atn::Vector3 after = points[3] - points[2];
            if (now.GetSquareLength() > 0.001f && after.GetSquareLength() > 0.001f) {
                now.Normalize();
                after.Normalize();
                if (atn::GetRotationFromDirection(after).x - atn::GetRotationFromDirection(now).x < -0.2617994f &&
                    atn::GetRotationFromDirection(after).x < -0.17453292f) {
                    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
                }
            }
        }
    } else if (mModel.GetMotionNo(0) != MOTION_ID::CH_WKN00 &&
               mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mModel.SetMotion(0, mIsShotDown ? MOTION_ID::CH_DDA00A : MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    }
}

void Em310Gargoyle::DropRider(CharaTask* rider, const atn::Vector3& direction) {
    rider->mAttachMatrix = 0;
    rider->SetDeadDone(0);
    rider->Activate();
    rider->ResumeTask();
    rider->mInertia = 2.0f;
    rider->GetStatus()->ResetHpMp();
    rider->StoreActionMode(ACTION_MODE_NORMAL);
    rider->ClearAiAction(0, 1, 1, 1);
    rider->SetRotation(atn::Vector3(0.0f, atn::GetRotationFromDirection(direction.GetNormalize()).y, 0.0f));
    rider->Update();
    rider->GetAIData()->mBattleMode = 1;
    rider->mInWater = 0;
    rider->StartDropDown(atn::constant::VEC3_ZERO);
}

void Em310Gargoyle::UpdateFlyRound() {
    GameScene* scene = GameTask::Order()->GetCurrentScene();
    SetControlMode(CONTROL_MODE_ACTION);
    FlyOnRoute();
    if (mIsShotDown) {
        // Dives through the nearest pair of points in front of it.
        float minLength = 1e16f;
        int index = -1;
        for (int i = 0; i < 4; i++) {
            GameScene* scene = GameTask::Order()->GetCurrentScene();
            atn::Vector3 position = mPosition + GetDirection() * 150.0f;
            atn::Vector3 distance = scene->FindPoint(mBattleParam.mDivePoints[i].mStart)->mPosition - position;
            float length = distance.GetLength();
            float angle = atn::NormalizeDegree(atn::RadToDeg(atn::GetRotationFromDirection(distance).y - mRotation.y));
            if (angle < 80.0f && angle > -80.0f && length < minLength) {
                minLength = length;
                index = i;
            }
        }
        if (index != -1) {
            mDivePointIndex = index;
            StartDiveAttack();
        }
        return;
    }

    atn::Vector3 shootPosition(scene->FindPoint(mBattleParam.mShootPoint)->mPosition);
    atn::Vector3 shootDistance = shootPosition - mPosition;
    if (shootDistance.GetLengthXZ() < 20.0f && !mShootStarted) {
        mUnk14B8 = 1;
        mShooting = true;
        mShootStarted = true;
        GameTask::Order()->SetLocalFlag(208, 1);
    }
    if (mReloadTimer > 60) {
        mShotCount = 0;
        mReloadTimer = 0;
    }
    if (mShootTimer > 20 && mShooting && mShotCount < 4) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_GARGOYLE_BOMB);
        const atn::Matrix3x4* seat = mModel.GetNodeMatrix(mShotCount % 2 == 0 ? "seatpoint_LF" : "seatpoint_RF");
        if (seat == 0) {
            seat = &mModel.GetMatrix();
        }
        atn::Matrix3x4 matrix(*seat);
        atn::Vector3 position = matrix.GetTranslation();
        matrix.ClearTranslation();
        atn::Vector3 direction(0.0f, -1.0f, 1.0f);
        direction.Transform(matrix);
        BattleTask::Order()->Throw(this, skill, position, direction, 0, 0, 0, 0.0f, 1.0f);
        mShootTimer = 0;
        mShotCount++;
    }
    mShootTimer++;
    if (mShotCount == 4) {
        mReloadTimer++;
    }

    if (!mRidersDropped) {
        atn::Vector3 dropPosition(scene->FindPoint(mBattleParam.mDropPoint)->mPosition);
        atn::Vector3 dropDistance = dropPosition - mPosition;
        if (dropDistance.GetLengthXZ() < 20.0f) {
            atn::Vector3 rotation(mRotation.x, mRotation.y + 45.0f, mRotation.z);  // not used
            atn::Matrix3x4 matrix = atn::RotMatrixZXY(mRotation);
            // Fewer riders get down when many other enemies fight.
            int count = -3;
            for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (enemy->IsLiving() && enemy->GetAIData()->mBattleMode) {
                    count++;
                }
            }
            // BUG: 45 degrees are converted with the function for radians.
            if (GameTask::Order()->GetLocalFlag(mBattleParam.mRiderCountFlag) == 1) {
                if (mRiders[1] != 0 && mRiders[2] != 0) {
                    atn::Matrix3x4 leftMatrix(matrix);
                    atn::Matrix3x4 rightMatrix(matrix);
                    atn::Vector3 left(0.0f, 0.0f, 1.0f);
                    atn::Vector3 right(0.0f, 0.0f, 1.0f);
                    leftMatrix.RotateY(atn::RadToDeg(45.0f));
                    rightMatrix.RotateY(atn::RadToDeg(-45.0f));
                    left.Transform(leftMatrix);
                    right.Transform(rightMatrix);
                    if (count < 4) {
                        DropRider(mRiders[1], left);
                    }
                    if (count < 3) {
                        DropRider(mRiders[2], right);
                    }
                }
            } else if (GameTask::Order()->GetLocalFlag(mBattleParam.mRiderCountFlag) == 2) {
                if (mRiders[0] != 0) {
                    atn::Matrix3x4 leftMatrix(matrix);
                    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                    leftMatrix.RotateY(atn::RadToDeg(45.0f));
                    direction.Transform(matrix);  // BUG: leftMatrix was meant
                    DropRider(mRiders[0], direction);
                }
            }
            mRidersDropped = true;
            GameTask::Order()->SetLocalFlag(mBattleParam.mRidersDownFlag, 1);
            mShooting = false;
            mUnk14B8 = 0;
        }
    }

    int last = GameTask::Order()->GetCurrentScene()->GetMovePointNo(mBattleParam.mEndPointId);
    atn::Vector3 lastPosition(scene->GetMovePointByNo(last)->mPosition);
    atn::Vector3 lastDistance = lastPosition - mPosition;
    if (lastDistance.GetLengthXZ() < 20.0f) {
        StartFlyRound(0);
        mShootStarted = false;
    }
}

void Em310Gargoyle::UpdateDiveAttack() {
    atn::Vector3 points[4];
    switch (mDiveState) {
    case 0:
        mRouteRate += mFlySpeed / (mDiveCurvePoints[2] - mDiveCurvePoints[1]).GetLength();
        points[0] = mDiveCurvePoints[0];
        points[1] = mDiveCurvePoints[1];
        points[2] = mDiveCurvePoints[2];
        points[3] = mDiveCurvePoints[3];
        break;
    case 1:
        mRouteRate += mFlySpeed / (mDiveCurvePoints[3] - mDiveCurvePoints[2]).GetLength();
        points[0] = mDiveCurvePoints[1];
        points[1] = mDiveCurvePoints[2];
        points[2] = mDiveCurvePoints[3];
        points[3] = mDiveCurvePoints[4];
        break;
    case 2:
        mRouteRate += mFlySpeed / (mDiveCurvePoints[4] - mDiveCurvePoints[3]).GetLength();
        points[0] = mDiveCurvePoints[2];
        points[1] = mDiveCurvePoints[3];
        points[2] = mDiveCurvePoints[4];
        points[3] = mDiveCurvePoints[4];
        break;
    }
    MoveOnCurve(points, mRouteRate);
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_DMA00 && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 1, 0, 0.1f, 1);
    }
    if (mRouteRate >= 1.0f) {
        mDiveState++;
        mRouteRate = 0.0f;
        if (mDiveState == 3) {
            mActionMode = ACTION_MODE_WAIT;
            SetControlMode(CONTROL_MODE_ACTION);
            mUnk14F0 = false;
            mIsShotDown = false;
            mUnk14EC = 0;
            mShootStarted = false;
            mDivePointIndex = -1;
            mStatus.ResetHpMp();
            GameTask::instance_->SetLocalFlag(mBattleParam.mAppearFlag, 0);
            atn::EffectManager::instance_->GroupClear(this, 100, 0);
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
    atn::Vector3 position = mModel.GetNodeMatrix("neck")->GetTranslation();
    BattleTask::instance_->PlaySplash(mPrevNeckPosition, position, mCollisionRadius);
    mPrevNeckPosition = position;
}

void Em310Gargoyle::StartFlyRound(int start) {
    mActionMode = ACTION_MODE_FLY_ROUND;
    if (start) {
        int first = GameTask::instance_->GetCurrentScene()->GetMovePointNo(mBattleParam.mStartPointId);
        int last = GameTask::instance_->GetCurrentScene()->GetMovePointNo(mBattleParam.mEndPointId);
        mPrevRoutePoint = last;
        mRoutePoint = first;
        mRouteRate = 0.0f;
        mPosition = GameTask::instance_->GetCurrentScene()->GetMovePointByNo(first)->mPosition;
        mTilt = 0.0f;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotionBlend(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    }
    int riders = 1;
    if (mRiders[1] != 0 && mRiders[2] != 0 &&
        !((mRiders[1]->IsFreezeTask() || mRiders[1]->IsDead()) &&
          (mRiders[2]->IsFreezeTask() || mRiders[2]->IsDead()))) {
        riders = 0;
    }
    GameTask::instance_->SetLocalFlag(mBattleParam.mRiderCountFlag, riders);
    mRemoveRiders = false;
    mUnk14EC = 0;
    mRidersDropped = false;
}

void Em310Gargoyle::StartDiveAttack() {
    mActionMode = ACTION_MODE_DIVE_ATTACK;
    SetControlMode(CONTROL_MODE_ACTION);
    const GameScene* scene = GameTask::instance_->GetCurrentScene();
    mDiveCurvePoints[0] = scene->GetMovePointByNo(mPrevRoutePoint)->mPosition;
    mDiveCurvePoints[1] = mPosition;
    mDiveCurvePoints[2] = mPosition + GetDirection() * 150.0f;
    mDiveCurvePoints[2].y += 20.0f;
    mDiveCurvePoints[3] = scene->FindPoint(mBattleParam.mDivePoints[mDivePointIndex].mStart)->mPosition;
    mDiveCurvePoints[4] = scene->FindPoint(mBattleParam.mDivePoints[mDivePointIndex].mEnd)->mPosition;
    mRouteRate = 0.0f;
    mDiveState = 0;
    mPrevNeckPosition = mModel.GetNodeMatrix("neck")->GetTranslation();
    AddDefeatExp();
}

void Em310Gargoyle::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mModel.GetNodeMatrix("hips")->GetTranslation();
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end(0.0f, 0.0f, 1.0f);
    atn::Matrix3x4 matrix = atn::EulerMatrixYXZ(mRotation);
    end.Transform(matrix);
    end += start;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

void Em310Gargoyle::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mPosition = mColliSphere.mCenter;
    sphere.mRadius = mColliSphere.mRadius;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em310Gargoyle::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        DamageSphere& sphere = mDamageSpheres[0];
        sphere.mPosition = mColliSphere.mCenter;
        sphere.mRadius = mColliSphere.mRadius;
    }
}
