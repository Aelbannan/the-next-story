#include "SpecialEnemyBase.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "EventHookList.h"
#include "GameEventScript.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/ColliSphere.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/Vector2.h"
#include "gs/NpcSetPoint.h"

static const char* const SE_LOCK_ON = "SE_UICOM_011";

SpecialEnemyBase::SpecialEnemyBase(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mSetPoint(point) {
    mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
    mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
    mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
    mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
}

SpecialEnemyBase::~SpecialEnemyBase() {}

int SpecialEnemyBase::GetDbName(char* name, const char* userData) {
    if (userData == 0 || userData[0] == '\0') {
        return 0;
    }
    const char* entry = strstr(userData, "db_name=");
    if (entry != 0) {
        Event::String text(entry + 8);
        std::string::size_type end = text.find(".csv");
        if (end != std::string::npos) {
            text = text.substr(0, end + 4);
        }
        if (name != 0) {
            sprintf(name, "%s\0", text.c_str());
        }
        return 1;
    }
    return 0;
}

bool SpecialEnemyBase::CanFight() {
    bool result = false;
    if (mAIData.mBattleMode != 0 && mAIData.mPick.IsNotSearching() && mAIData.mTarget != 0 &&
        mAIData.mTarget->mAIData.mBattleMode != 0) {
        result = true;
    }
    return result;
}

int SpecialEnemyBase::PreDamaged(AttackInfo& info) {
    if (mAction.mIgnoreDamage) {
        return false;
    }
    if (mAction.mNoForce) {
        info.mForce *= 0.0f;
    }
    return true;
}

void SpecialEnemyBase::Damaged(AttackInfo& info, int unused) {
    if (mActionMode != ACTION_MODE_DEAD && PreDamaged(info)) {
        ApplyDamage(info);
        if (!mRemote) {
            DamagedSub(info);
        } else {
            DamagedSubRemote(info);
        }
    }
}

void SpecialEnemyBase::UpdateDead() {
    if (!mInactive) {
        if ((mCtrlMode == CONTROL_MODE_AI && mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0) &&
             !mModel.IsMotionLoop(0)) ||
            (mCtrlMode == CONTROL_MODE_PROGRAM && !IsControlEnd())) {
            UpdateAction();
            mReviveTime = 0;
            return;
        }
    }
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mInactive = 1;
    UpdateDeadTime();
}

void SpecialEnemyBase::AlertByDamage(AttackInfo& info) {
    if (!mStatus.CheckCondition(CharaStatus::COND_STONE) && !mAIData.mPick.IsNotSearching()) {
        if (info.mAttacker != 0 && info.mAttacker->GetAttractHate()) {
            mAIData.mPick.SetState(this, PickData::STATE_FOUND);
        } else if (mAIData.mPick.mWarpPointId >= 0 && mAIData.mPick.mState >= PickData::STATE_WATCH) {
            if (info.mKind == AttackInfo::KIND_BULLET) {
                mAIData.mPick.SetState(this, PickData::STATE_APPROACH);
            } else {
                mAIData.mPick.SetState(this, PickData::STATE_FOUND);
            }
        }
    }
}

void SpecialEnemyBase::UpdateAutoMove() {
    float distance = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_AI) {
        if (HasPath() && CanMovePath()) {
            StartPathMove();
        }
    } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        distance = move.GetLength();
        if (distance > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        } else {
            rotation = mRotation;
        }
        if ((mAIData.mPick.mFlags & PickData::FLAG_SLOW_WALK) == PickData::FLAG_SLOW_WALK) {
            speed *= 0.3f;
        }
        if (HasPath() && IsOnPath()) {
            if (mPointMove.IsStopped() != 0) {
                StartPathMove();
            } else if (!CanMovePath()) {
                StopPointMove();
                ClearPathIndex();
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(distance, rotation, mMoveSpeed * speed, 0);
}

int SpecialEnemyBase::CountOpponentsInFront(float distance, float angle, float rotation) {
    int count = 0;
    atn::Vector3 direction = GetDirection();
    atn::Matrix3x4 matrix = atn::RotMatrix('y', rotation);
    direction.Transform(matrix);
    float limit = cos(0.017453292f * angle);
    if (PlayerManager::instance_ != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving() && !player->IsUntargetable() &&
                !player->IsSameSide(this, 1)) {
                atn::Vector3 diff = player->GetPosition() - mPosition;
                float squareLength = diff.GetSquareLength();
                if (squareLength > 0.0f) {
                    diff.Normalize();
                }
                if (squareLength > distance * distance) {
                    continue;
                }
                bool outside = direction.Dot(diff) < limit;
                if (!outside) {
                    count++;
                }
            }
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving() && !enemy->IsUntargetable() &&
                !enemy->IsSameSide(this, 1)) {
                atn::Vector3 diff = enemy->GetPosition() - mPosition;
                float squareLength = diff.GetSquareLength();
                if (squareLength > 0.0f) {
                    diff.Normalize();
                }
                if (squareLength > distance * distance) {
                    continue;
                }
                bool outside = direction.Dot(diff) < limit;
                if (!outside) {
                    count++;
                }
            }
        }
    }
    return count;
}

void SpecialEnemyBase::ReadEventFlag(EventFlag& flag, atn::CsvBase<char, ',', '\r', '"'>& csv) {
    flag.mType = csv.GetNextCell()[0] == 'G';
    flag.mFlagNo = atoi(csv.GetNextCell());
}

int SpecialEnemyBase::GetEventFlag(const EventFlag& flag) const {
    if (GameTask::instance_ != 0) {
        if (flag.mType == GameEventScript::FLAG_LOCAL) {
            return GameTask::instance_->GetLocalFlag(flag.mFlagNo);
        }
        if (flag.mType == GameEventScript::FLAG_GLOBAL) {
            return GameTask::instance_->GetGlobalFlag(flag.mFlagNo);
        }
    }
    return -1;
}

void SpecialEnemyBase::SetEventFlag(const EventFlag& flag, int value) {
    if (GameTask::instance_ != 0) {
        if (flag.mType == GameEventScript::FLAG_LOCAL) {
            GameTask::instance_->SetLocalFlag(flag.mFlagNo, value);
        } else if (flag.mType == GameEventScript::FLAG_GLOBAL) {
            GameTask::instance_->SetGlobalFlag(flag.mFlagNo, value, 0);
        }
    }
}

bool SpecialEnemyBase::ShowTargetPoint(const TargetPoint& point) {
    if (point.mMatrix == 0 || point.mRadius <= 0.0f || !point.mEnable) {
        return false;
    }
    GameTask* game = GameTask::instance_;
    if (game->GetCamera().GetMode() == GameCamera::MODE_SHOOT ||
        game->GetCamera().GetMode() == GameCamera::MODE_CONTROL ||
        game->GetCamera().GetMode() == GameCamera::MODE_CROUCH) {
        atn::Segment line;
        line.mStart = game->GetCamera().mCamera.GetPosition();
        line.mEnd = game->GetCamera().mCamera.GetTarget();
        line.mEnd -= line.mStart;
        line.mEnd.Normalize();
        line.mEnd *= 800.0f;
        line.mEnd += line.mStart;
        atn::Sphere target;
        target.mCenter = atn::GetTranslation(*point.mMatrix) + point.mOffset;
        target.mRadius = point.mRadius;
        atn::Sphere sphere = target;
        float distance = sphere.mCenter.GetDistance(game->GetCamera().mCamera.GetPosition());
        atn::Vector3 corner0(-target.mRadius, -target.mRadius, 0.0f);
        atn::Vector3 corner1(target.mRadius, target.mRadius, 0.0f);
        atn::Matrix3x4 matrix = game->GetCamera().mCamera.mInverseViewMtx;
        matrix.m[0][3] = 0.0f;
        matrix.m[1][3] = 0.0f;
        matrix.m[2][3] = 0.0f;
        corner0.Transform(matrix);
        corner1.Transform(matrix);
        atn::Vector3 screen0 = target.mCenter + corner0;
        screen0 = atn::RenderManager::instance_->GetScreenPosition(screen0);
        atn::Vector3 screen1 = target.mCenter + corner1;
        screen1 = atn::RenderManager::instance_->GetScreenPosition(screen1);
        atn::Vector2 center((screen0.x + screen1.x) * 0.5f, (screen0.y + screen1.y) * 0.5f);
        atn::Vector2 size(fabsf(screen0.x - screen1.x) * 0.5f, fabsf(screen0.y - screen1.y) * 0.5f);
        size.x += 12.0f;
        size.y += 12.0f;
        if (atn::IsOverlap(line, sphere) && IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius)) {
            GameUI::instance_->StartAspectEvent(target.mCenter + corner0, target.mCenter + corner1);
            atn::SE::Play(SE_LOCK_ON, 1.0f, 0, -1);
            return true;
        }
        if (distance < 800.0f && IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius)) {
            atn::Vector3 screen(center.x, center.y, screen0.z);
            GameUI::instance_->AddTargetLock(target.mCenter, screen, size, distance);
        }
    }
    return false;
}

void SpecialEnemyBase::PlayMotion(int motionNo, float speed, float blend, int loop, int force) {
    mModel.SetMotionSpeed(0, speed);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, motionNo, blend, loop, force, 0.1f, 1);
}

void SpecialEnemyBase::GetSyncState(SyncState* state) {
    state->mActionMode = mActionMode;
    state->mActionState = mAction.mState;
}

void SpecialEnemyBase::SetSyncState(const SyncState* state) {
    mActionMode = state->mActionMode;
    mAction.mState = state->mActionState;
}

void SpecialEnemyBase::DamagedSubRemote(AttackInfo& info) {
    EventHookList::GetInstance()->Call(EventHookList::EVENT_SPECIAL_ENEMY_DAMAGED, this, &info);
    if (IsDead()) {
        SetDead();
    }
}

void SpecialEnemyBase::DamageGimmicks(atn::Vector3 position, atn::Vector3 direction, int damage, float distance,
                                      float angle) {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetKind() == GimmickCommon::KIND_FRAGILE_OBJECT) {
            atn::Vector3 target = gimmick->GetCenterPosition();
            atn::Vector3 diff(target.x - position.x, 0.0f, target.z - position.z);
            float length = diff.GetLength();
            const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(gimmick->GetDamageColli());
            if (colli != 0) {
                length -= colli->GetRadius();
            }
            if (length <= distance) {
                diff.Normalize();
                atn::Vector3 front = direction;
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

void SpecialEnemyBase::AddTransformMindows(atn::MindowsFolder* folder) {
    folder->AddVector3("position", &mPosition, -9999.0f, 9999.0f, 1.0f, 0, 0);
    folder->AddVector3Radian("rotation", &mRotation, -360.0f, 360.0f, 10.0f, 0, 0);
    folder->AddVector3("scale", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddFloat("moveSpeed", &mMoveSpeed, 0.0f, 9999.0f, 0.05f, 0, 0);
}
