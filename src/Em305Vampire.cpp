#include "Em305Vampire.h"

#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MP/Manager2.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"
#include "gs/NpcSetPoint.h"

static inline void ShowMpNotice(int no, int enableAiTarget) {
    if (MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(no);
        MP::Manager2::instance_->SetComPlayerAiTargets(enableAiTarget);
    }
}

inline const Em305Vampire::DoorRoute* Em305Vampire::FindDoorRoute(int pointA, int pointB) {
    for (unsigned int i = 0; i < mDoorRoutes.size(); i++) {
        const DoorRoute& route = mDoorRoutes[i];
        if (pointA == route.mPointA && pointB == route.mPointB) {
            return &mDoorRoutes[i];
        }
        if (pointA == route.mPointB && pointB == route.mPointA) {
            return &mDoorRoutes[i];
        }
    }
    return 0;
}

inline void Em305Vampire::StartDoor(const atn::Vector3& position, const DoorRoute* route) {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_DOOR;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    mMoveStart = mPosition;
    mMoveEnd = position;
    mDoorRoute = route;
}

Em305Vampire::Em305Vampire(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mActionState(0),
      mActionTimer(0),
      mWeakened(0),
      mBlockedHitCount(0),
      mUnk1508(0),
      mTackleSkill(0),
      mShineSkill(0),
      mRollingSkill(0),
      mWeakenTimer(0),
      mWeakenType(WEAKEN_NONE),
      mXxxSpeed(0.0f),
      mXxxState(XXX_STATE_NONE),
      mXxxTime(0),
      mWeakenSpeedRate(1.0f),
      mSilverArrowHit(0),
      mSilverArrowHitCount(0),
      mMoveStart(0.0f, 0.0f, 0.0f),
      mMoveEnd(0.0f, 0.0f, 0.0f),
      mDoorRoute(0),
      mWeakenRouteIndex(0),
      mStunTime(450),
      mDebugDisp(0),
      mWeakenColor(0.1f, 0.1f, 0.1f, 1.0f),
      mNormalSpeedRate(1.0f),
      mSpeed1st(0.0f),
      mSpeed2nd(0.0f),
      mSpeed3rd(0.0f),
      mTime1st(0),
      mTime2nd(0),
      mTime3rd(0),
      mWeaken1to2(0.0f),
      mWeaken2to3(0.0f),
      mSpdUpRate(0.0f),
      mSpdUpTime(0),
      mSpdUpWait(0),
      mSilverArrowCount(1) {
    mBoss = 1;
    mNoMagicCircle = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mDoorRoutes.clear();
    mWeakenRoute.clear();
    Event::String path("database/chara/special/");
    Event::String name("db_em305_00_00.csv");
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    do {
        const char* cell = csv.GetNextCell();
        if (cell == 0 || strcmp(cell, "") == 0) {
            break;
        }
        if (strncmp(cell, "db_name=", 8) == 0) {
            name = cell + 8;
        }
    } while (csv.NextLine());
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mUc031Efp.LoadRequest("/effect/ef_uc031.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSk021aEfp.LoadRequest("/effect/ef_sk021a.efp");
    mSk025Efp.LoadRequest("/effect/ef_sk025.efp");
    mSc00301cEfp.LoadRequest("/effect/ef_sc003_01c.efp");
    mAction.mEnableControlMotion = 1;
}

Em305Vampire::~Em305Vampire() {
    mSoundEm305001.Stop(5, 0);
    mSoundEm305002.Stop(5, 0);
}

bool Em305Vampire::Query() {
    if (!mUc031Efp.IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mUc007Efp.IsLoading() &&
        !mSk021aEfp.IsLoading() && !mSk025Efp.IsLoading() && !mSc00301cEfp.IsLoading() &&
        !mParamFile.IsLoading() && !IsLoading()) {
        CreateMindows();
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "weaken_route") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mWeakenRoute.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "door_route") == 0) {
                    DoorRoute route;
                    route.mPointA = atn::atoi(csv.GetNextCell());
                    route.mPointB = atn::atoi(csv.GetNextCell());
                    route.mGimmickId = atn::atoi(csv.GetNextCell());
                    route.mGimmickNo = atn::atoi(csv.GetNextCell());
                    mDoorRoutes.push_back(route);
                }
                if (strcmp(cell, "weaken_time") == 0) {
                    mTime1st = atoi(csv.GetNextCell());
                    mTime2nd = atoi(csv.GetNextCell());
                    mTime3rd = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "weaken_speed") == 0) {
                    mSpeed1st = atof(csv.GetNextCell());
                    mSpeed2nd = atof(csv.GetNextCell());
                    mSpeed3rd = atof(csv.GetNextCell());
                } else if (strcmp(cell, "speed_up_value") == 0) {
                    mSpdUpRate = atof(csv.GetNextCell());
                } else if (strcmp(cell, "speed_up_time") == 0) {
                    mSpdUpTime = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "speed_up_wait") == 0) {
                    mSpdUpWait = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "weaken_1to2") == 0) {
                    mWeaken1to2 = atof(csv.GetNextCell());
                } else if (strcmp(cell, "weaken_2to3") == 0) {
                    mWeaken2to3 = atof(csv.GetNextCell());
                } else if (strcmp(cell, "normal_wait_time") == 0) {
                    mNormalWaitTime = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "through_wait_time") == 0) {
                    mThroughWaitTime = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "silver_arrow_count") == 0) {
                    mSilverArrowCount = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "stun_time") == 0) {
                    mStunTime = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "tackle_skill") == 0) {
                    mTackleSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "rolling_skill") == 0) {
                    mRollingSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "shine_skill") == 0) {
                    mShineSkill = db::GetSkill(atoi(csv.GetNextCell()));
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO | CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em305Vampire::Execute() {
    mTarget = mAIData.mTarget;
    if (mWeakenTimer > 0 && mActionMode != ACTION_MODE_STUN) {
        mWeakenTimer--;
    }
    if (mWeakenType != WEAKEN_NONE) {
        if (mXxxState == XXX_STATE_WAIT) {
            mXxxSpeed = 0.0f;
            mXxxTime++;
            if (mXxxTime >= mSpdUpWait * 30) {
                mXxxState = XXX_STATE_SPEED_UP;
                mXxxTime = 0;
            }
        } else if (mXxxState == XXX_STATE_SPEED_UP) {
            mXxxSpeed = mSpdUpRate;
            mXxxTime++;
            if (mXxxTime >= mSpdUpTime * 30) {
                mXxxState = XXX_STATE_NONE;
                mXxxTime = 0;
            }
        } else {
            mXxxSpeed = 0.0f;
        }
    }
    if (!mAIData.HasTarget()) {
        SetControlMode(CONTROL_MODE_ACTION);
        mSoundEm305001.Stop(5, 0);
        mSoundEm305002.Stop(5, 0);
    } else {
        if (!IsDead()) {
            if (mActionMode == ACTION_MODE_TACKLE && mActionState == 1) {
                mSoundEm305001.Stop(5, 0);
                if (!mSoundEm305002.IsAttachedSound()) {
                    mSoundEm305002 = atn::SE::Play("SE_EM305_002", mPosition, 1.0f, 0, -1);
                }
            } else {
                mSoundEm305002.Stop(5, 0);
                if (!mSoundEm305001.IsAttachedSound()) {
                    mSoundEm305001 = atn::SE::Play("SE_EM305_001", mPosition, 1.0f, 0, -1);
                }
            }
            mSoundEm305001.SetPosition(mPosition);
            mSoundEm305002.SetPosition(mPosition);
        }
        if (mTarget != 0) {
            switch (mActionMode) {
                case ACTION_MODE_SHINE:
                    UpdateShine();
                    break;
                case ACTION_MODE_TACKLE:
                    UpdateTackle();
                    break;
                case ACTION_MODE_DOOR:
                    UpdateDoor();
                    break;
                case ACTION_MODE_WEAKEN:
                    UpdateWeaken();
                    break;
                case ACTION_MODE_ROLLING:
                    UpdateRolling();
                    break;
                case ACTION_MODE_STUN:
                    UpdateStun();
                    break;
                case ACTION_MODE_DEAD:
                    ControlDead();
                    break;
                default:
                    UpdateNormal();
                    SelectAction();
                    break;
            }
        }
    }
    mActionTimer++;
    UpdateStatus();
    Update();
}

void Em305Vampire::Draw() {
    if (mWeakenType != WEAKEN_NONE) {
        mModel.SetColor(mWeakenColor);
        mModel.SetNodeVisible("op_02_cloud", 0);
    } else {
        mModel.SetColor(atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        mModel.SetNodeVisible("op_02_cloud", 1);
    }
    DrawRegister();
}

void Em305Vampire::Damaged(AttackInfo& info, int unused) {
    if (info.mSkill->mId == db::SKILL_ID_DEBUG_KILL) {
        ApplyDamage(info);
        DamagedSub(info);
    } else if (mWeakenTimer <= 0 && info.mSkill->mId != db::SKILL_ID_SILVER_ARROW) {
        info.mResult.mAmount = 0;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mIsPopupShown = 1;
        mBlockedHitCount++;
        if (mBlockedHitCount == 3) {
            GameTask::instance_->SetLocalFlag(4, 1);
        }
        if (mWeakenType == WEAKEN_NONE && mActionMode == ACTION_MODE_NORMAL) {
            StartTackle();
        }
    } else {
        if ((mActionMode >= ACTION_MODE_SHINE && mActionMode <= ACTION_MODE_DOOR) ||
            (mActionMode >= ACTION_MODE_ROLLING && mActionMode <= ACTION_MODE_STUN)) {
            info.mForce *= 0.0f;
        } else {
            info.mForce *= 0.1f;
        }
        if (mActionMode == ACTION_MODE_STUN) {
            info.mFlags |= AttackInfo::FLAG_CRITICAL;
        }
        if (info.mSkill->mId == db::SKILL_ID_SILVER_ARROW) {
            if (mSilverArrowHit == 0) {
                GameTask::instance_->SetLocalFlag(4, 2);
                mSilverArrowHit = 1;
            } else {
                GameTask::instance_->SetLocalFlag(4, 4);
            }
            info.mFlags |= AttackInfo::FLAG_NO_DEFENSE;
        }
        ApplyDamage(info);
        DamagedSub(info);
    }
}

void Em305Vampire::DamagedSub(AttackInfo& info) {
    if (info.mSkill->mId == db::SKILL_ID_SILVER_ARROW) {
        mSilverArrowHitCount++;
        if (mSilverArrowHitCount >= mSilverArrowCount) {
            StartWeaken();
        }
    } else if (info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        StartStun();
    } else if (mXxxState == XXX_STATE_NONE) {
        mXxxState = XXX_STATE_WAIT;
        mXxxTime = 0;
    }
    if (IsDead()) {
        StartDeath();
    }
}

void Em305Vampire::UpdateCollision() {
    mColliOffset.y = 3.0f;
    mCollisionRadius = 10.0f;
    mColliSphere.mRadius = mCollisionRadius * 0.5f;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Matrix3x4 center(*mModel.GetNodeMatrix("center_chara"));
    atn::Matrix3x4* matrix = &center;
    if (matrix != 0) {  // the game tests the address of the copy
        mCollisionRadius = 10.0f;
        atn::Vector3 startOffset(0.0f, -5.0f, 0.0f);
        atn::Vector3 start(matrix->GetTranslation());
        atn::Vector3 endOffset(0.0f, 5.0f, 0.0f);
        atn::Vector3 end(matrix->GetTranslation());
        matrix->ClearTranslation();
        startOffset.Transform(*matrix);
        endOffset.Transform(*matrix);
        start += startOffset;
        end += endOffset;
        mColliCapsule.Set(start, end, mCollisionRadius);
    }
    mColliCapsule.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_ENEMY);
}

void Em305Vampire::UpdateMove() {
    float distance = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation(mRotation);
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 direction;
        direction = mPointMove.GetMoveVector();
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0 && mPointMove.mNow > 0 &&
            mPointMove.mNext > 0) {
            const GameScene* scene = GameTask::instance_->GetCurrentScene();
            int pointA = scene->GetMovePointByNo(mPointMove.mNow)->mId;
            int pointB = scene->GetMovePointByNo(mPointMove.mNext)->mId;
            const DoorRoute* route = FindDoorRoute(pointA, pointB);
            if (route != 0) {
                const gs::MovePoint& to = *scene->GetMovePointByNo(mPointMove.mNext);
                atn::Vector3 position(to.mPosition);
                StartDoor(position, route);
                return;
            }
        }
        distance = direction.GetLength();
        if (distance < 0.0001f) {
            rotation = mRotation;
        } else {
            rotation = atn::GetRotationFromDirection(direction.GetNormalize());
        }
        if (mWeakenType == WEAKEN_1ST) {
            speed *= mWeakenSpeedRate * (mSpeed1st + mXxxSpeed);
        } else if (mWeakenType == WEAKEN_2ND) {
            speed *= mWeakenSpeedRate * (mSpeed2nd + mXxxSpeed);
        } else if (mWeakenType == WEAKEN_3RD) {
            speed *= mWeakenSpeedRate * (mSpeed3rd + mXxxSpeed);
        } else {
            speed *= mNormalSpeedRate;
        }
        if (mWeakenType != WEAKEN_NONE) {
            speed *= mStatus.GetMotionSpeedRate();
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(distance, rotation, speed * mMoveSpeed, 1);
}

void Em305Vampire::SelectAction() {
    if (mWeakened == 0 && mTarget != 0) {
        if (mActionTimer < mNormalWaitTime) {
            return;
        }
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 distance = target - mPosition;
        distance.y = 0.0f;
        if (distance.GetLength() < 40.0f) {
            StartShine();
        }
    }
    if (mWeakened == 1) {
        if (mWeakenTimer <= 0) {
            StartRolling();
        } else {
            atn::Vector3 distance = mPosition - mWeakenRoute[mWeakenRouteIndex]->mPosition;
            distance.y = 0.0f;
            if (distance.GetSquareLength() < 100.0f) {
                mWeakenRouteIndex++;
                if (mWeakenRouteIndex >= (int)mWeakenRoute.size()) {
                    mWeakenRouteIndex = 0;
                }
                MoveToWarpPoint(mWeakenRoute[mWeakenRouteIndex]->mId, 0);
            }
        }
    }
}

void Em305Vampire::UpdateNormal() {
    if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mWeakened == 1) {
            MoveToWarpPoint(mWeakenRoute[mWeakenRouteIndex]->mId, 0);
        } else {
            MoveToChara(mTarget, -1.0f, 0);
        }
    }
    UpdateMove();
}

void Em305Vampire::UpdateShine() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
        return;
    }
    float frame = mModel.GetMotionFrame(0);
    if (31.0f <= frame && frame <= 33.0f) {
        BattleTask::instance_->Attack(this, mShineSkill, mHitId, 0.0f, 60, 5);
    }
    if (mTarget != 0) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        mRotation.y = atn::GetRotationFromDirection(direction.GetNormalize()).y;
    }
}

void Em305Vampire::UpdateTackle() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 1, 0, 0.1f, 1);
            mActionState = 1;
            mActionTimer = 0;
            atn::eff::nbEffGroup(this, 101);
            atn::EffectManager::instance_->PlayEfp(mSk021aEfp, &mModel, 1.0f);
        }
    } else if (mActionState == 1) {
        bool isHit = false;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSphereHit(&entry, mColliSphere.mCenter, mTackleMove, mColliSphere.mRadius,
                                                     atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0)) {
            isHit = true;
        }
        CalcBaseMatrix();
        if (BattleTask::instance_->Attack(0, 0, this, mTackleSkill, mHitId, 0.0f, 10, 5)) {
            isHit = true;
        }
        if (isHit) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01C, 0.0f, 0, 0, 0.1f, 1);
            mActionState = 2;
            mActionTimer = 0;
            atn::EffectManager::instance_->GroupClear(this, 101, 1);
        } else {
            mPosition += mTackleMove;
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartNormal();
        }
    }
}

void Em305Vampire::UpdateDoor() {
    atn::Vector3 distance = mMoveEnd - mMoveStart;
    if (mActionState == 0) {
        if (mActionTimer > mThroughWaitTime) {
            mActionTimer = 0;
            mActionState = 1;
            for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                 gimmick = gimmick->GetNext()) {
                if (mDoorRoute->mGimmickId == gimmick->GetId() && mDoorRoute->mGimmickNo == gimmick->GetNo()) {
                    gmk::ScriptParam param(4);
                    gimmick->ScriptTrigger(&param);
                    break;
                }
            }
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
        } else {
            mRotation.y += (atn::GetRotationFromDirection(distance.GetNormalize()).y - mRotation.y) * 0.2f;
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartNormal();
        }
        float speed = distance.GetLength() / mModel.GetMotionEndFrame(0);
        mPosition += distance.GetNormalize() * speed;
    }
}

// The name is descriptive.
inline unsigned int Em305Vampire::GetNearestWeakenRoute() const {
    unsigned int nearest = 0;
    float minDistance = 1e16f;
    for (unsigned int i = 0; i < mWeakenRoute.size(); i++) {
        atn::Vector3 distance;
        distance = mPosition - mWeakenRoute[i]->mPosition;
        if (distance.GetSquareLength() < minDistance) {
            minDistance = distance.GetSquareLength();
            nearest = i;
        }
    }
    return nearest;
}

void Em305Vampire::UpdateWeaken() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
        return;
    }
    float frame = mModel.GetMotionFrame(0);
    if (2.0f <= frame && frame <= 2.5f) {
        float hpRate = (float)mStatus.mHP / mStatus.GetMaxHP();
        if (hpRate < mWeaken2to3) {
            mWeakenType = WEAKEN_3RD;
        } else if (hpRate < mWeaken1to2) {
            mWeakenType = WEAKEN_2ND;
        } else {
            mWeakenType = WEAKEN_1ST;
        }
        if (mWeakenType == WEAKEN_1ST) {
            mWeakenTimer = mTime1st * 30;
        } else if (mWeakenType == WEAKEN_2ND) {
            mWeakenTimer = mTime2nd * 30;
        } else if (mWeakenType == WEAKEN_3RD) {
            mWeakenTimer = mTime3rd * 30;
        }
        mWeakenRouteIndex = GetNearestWeakenRoute();
        mWeakened = 1;
    }
}

void Em305Vampire::UpdateRolling() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mWeakened = 0;
        StartNormal();
    } else if (45.0f <= mModel.GetMotionFrame(0)) {
        BattleTask::instance_->Explode(this, mRollingSkill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
    if (mWeakenType != WEAKEN_NONE) {
        float frame = mModel.GetMotionFrame(0);
        if (80.0f <= frame && frame <= 83.0f) {
            BattleTask::Order()->Explode(this, mRollingSkill, BattleTask::Order()->GetHitId(), mPosition, mRotation,
                                               0.0f, 0, 30, -1, -1, 1.0f);
            GameTask::instance_->SetLocalFlag(5, 1);
            mWeakenType = WEAKEN_NONE;
            mSilverArrowHitCount = 0;
        }
    }
}

void Em305Vampire::UpdateStun() {
    if (mActionTimer >= mStunTime) {
        atn::EffectManager::instance_->GroupClear(this, 100, 0);
        StartNormal();
    }
}

void Em305Vampire::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        StopModelEfp(1);
        if (mDeadTime > 0) {
            mDeadTime--;
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 0;
    }
}

void Em305Vampire::StartNormal() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
}

void Em305Vampire::StartShine() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_SHINE;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 1, 0.1f, 1);
}

void Em305Vampire::StartTackle() {
    if (mTarget != 0) {
        mActionState = 0;
        mActionTimer = 0;
        mHitId = BattleTask::instance_->GetHitId();
        mActionMode = ACTION_MODE_TACKLE;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
        mTackleMove = mTarget->GetPosition() - mPosition;
        mTackleMove.y = 0.0f;
        if (mTackleMove.IsZero()) {
            atn::Matrix3x4 matrix(atn::RotMatrix('y', mRotation.y));
            mTackleMove = atn::Vector3(0.0f, 0.0f, 1.0f) * matrix;
        }
        mTackleMove.Normalize();
        mRotation = atn::GetRotationFromDirection(mTackleMove);
        mTackleMove *= 5.0f;
    }
}

void Em305Vampire::StartWeaken() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_WEAKEN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.2f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    atn::EffectManager::instance_->GroupClear(this, 101, 1);
    StopModelEfp(0);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mSk025Efp, &mModel, 1.0f);
    ShowMpNotice(MP::NOTICE_BOSS_WEAK, 0);
}

void Em305Vampire::StartRolling() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_ROLLING;
    mXxxSpeed = 0.0f;
    mXxxState = XXX_STATE_NONE;
    mXxxTime = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 0, 0, 0.1f, 1);
    PlayModelEfp();
    ShowMpNotice(MP::NOTICE_BOSS_WARNING, 1);
}

void Em305Vampire::StartStun() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_STUN;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 1, 0.1f, 1);
    atn::eff::nbEffGroup(this, 100);
    atn::EffectManager::instance_->PlayEfp(mSc00301cEfp, &mModel, 1.0f);
    BattleTask::Order()->PopupCondition(GetCapsuleCenter(), CharaStatus::COND_PARALYSIS);
}

void Em305Vampire::StartDeath() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    atn::EffectManager::instance_->GroupClear(this, 101, 1);
    mSoundEm305001.Stop(5, 0);
    mSoundEm305002.Stop(5, 0);
    AddDefeatExp();
}

void Em305Vampire::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em305");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddColorRGB("WeakenColor", &mWeakenColor, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddFloat("Speed1st", &mSpeed1st, 0.1f, 10.0f, 0.1f, 0, 0);
    folder->AddInt("Time1st", &mTime1st, 0, 100, 1, 0, 0);
    folder->AddFloat("Speed2nd", &mSpeed2nd, 0.1f, 10.0f, 0.1f, 0, 0);
    folder->AddInt("Time2nd", &mTime2nd, 0, 100, 1, 0, 0);
    folder->AddFloat("Speed3rd", &mSpeed3rd, 0.1f, 10.0f, 0.1f, 0, 0);
    folder->AddInt("Time3rd", &mTime3rd, 0, 100, 1, 0, 0);
    folder->AddFloat("1stTo2nd", &mWeaken1to2, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("2ndTo3rd", &mWeaken2to3, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddInt("WeakenType", &mWeakenType, 0, 10, 1, 0, 0);
    folder->AddFloat("SpdUpRate", &mSpdUpRate, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddInt("SpdUpTime", &mSpdUpTime, 0, 100, 1, 0, 0);
    folder->AddInt("SpdUpWait", &mSpdUpWait, 0, 100, 1, 0, 0);
    folder->AddInt("xxxState", &mXxxState, 0, 100, 1, 0, 0);
    folder->AddInt("xxxTime", &mXxxTime, 0, 100, 1, 0, 0);
    folder->AddFloat("xxxSpeed", &mXxxSpeed, 0.0f, 100.0f, 1.0f, 0, 0);
}

