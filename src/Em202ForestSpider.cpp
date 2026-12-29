#include "Em202ForestSpider.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Em202SpiderBase.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "FriendManager.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlBase.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"
#include "gs/NpcSetPoint.h"

// Sound of the legs in a wall. The names are descriptive.
static const char* const LEG_SE = "SE_DG001_014";
static const char* const LEG_SE_GROUP = "GROUP_DG001";

Em202ForestSpider::Em202ForestSpider(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mReinforceCenter(0), mTarget(0), mActionTimer(0), mThreadWait(0),
      mAttackCount(0), mAfterTurnAction(ACTION_MODE_NORMAL), mTurnProgress(0), mTurnStartRotation(0.0f),
      mTurnEndRotation(0.0f),
      mIsFastMove(0), mReinforceTimer(1), mLegHitTimer(0), mAttackDist(30.0f),
      mAttackID(db::SKILL_ID_SPIDER_NEEDLE), mTackleID(db::SKILL_ID_SPIDER_NEEDLE),
      mStopDist(40.0f), mGuardTheta(180.0f), mAttackNum(2), mUnk151C(0), mTackleNum(3), mWaitTime(60),
      mThreadCutStart(5), mReinforceCount(150), mTargetMagicUser(0), mMagicHitCount(0), mThreadTarget(0),
      mCaughtChara(0), mCanCutThreads(0), mTurnStep(0.0f), mCheckThreadCut(1), mBodyColor(1.0f, 1.0f, 1.0f, 1.0f),
      mModelColor(1.0f, 1.0f, 1.0f, 1.0f), mDebugDisp(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mPullSpeedMax = 0.8f;
    mColliMask = atn::ColliList::QUERY_ONLY_CHARA;
    Event::String path("database/chara/special/");
    Event::String name("db_em202_02_00.csv");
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
    mCaughtCharas.clear();
    mReinforceChara.clear();
    mThreadPoint.clear();
    mBd003Efp.LoadRequest("/effect/ef_bd003.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSc00301bEfp.LoadRequest("/effect/ef_sc003_01b.efp");
    for (int i = 0; i < 4; i++) {
        mThreads[i].mBs006aEfp.LoadRequest("/effect/ef_bs006a.efp");
        mThreads[i].mBs006b01Eff.LoadRequest("/effect/ef_bs006b_01.eff");
        mThreads[i].mBs006cEfp.LoadRequest("/effect/ef_bs006c.efp");
        mThreads[i].mBs00901Eff.LoadRequest("/effect/ef_bs009_01.eff");
        mThreads[i].mBs01001Eff.LoadRequest("/effect/ef_bs010_01.eff");
        mThreads[i].mBs011Efp.LoadRequest("/effect/ef_bs011.efp");
        mThreads[i].mUc045Efp.LoadRequest("/effect/ef_uc045.efp");
        mThreads[i].mBs011dEfp.LoadRequest("/effect/ef_bs011d.efp");
    }
}

Em202ForestSpider::~Em202ForestSpider() {}

bool Em202ForestSpider::Query() {
    bool loading = false;
    for (int i = 0; i < 4; i++) {
        if (mThreads[i].mBs006aEfp.IsLoading() || mThreads[i].mBs006b01Eff.IsLoading() ||
            mThreads[i].mBs006cEfp.IsLoading() || mThreads[i].mBs00901Eff.IsLoading() ||
            mThreads[i].mBs01001Eff.IsLoading() || mThreads[i].mBs011Efp.IsLoading() ||
            mThreads[i].mUc045Efp.IsLoading() || mThreads[i].mBs011dEfp.IsLoading()) {
            loading = true;
            break;
        }
    }
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mBd003Efp.IsLoading() &&
        !mUc007Efp.IsLoading() && !mSc00301bEfp.IsLoading() && !mParamFile.IsLoading() && !loading) {
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "AttackDist") == 0) {
                    mAttackDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "StopDist") == 0) {
                    mStopDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "GuardTheta") == 0) {
                    mGuardTheta = atn::atof(csv.GetNextCell());
                    if (fabsf(mGuardTheta - 180.0f) < FLT_EPSILON) {
                        mGuardTheta = 179.0f;
                    }
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackleID = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackID") == 0) {
                    mAttackID = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackNum") == 0) {
                    mAttackNum = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "TackleNum") == 0) {
                    mTackleNum = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "WaitTime") == 0) {
                    mWaitTime = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ReinforceCount") == 0) {
                    mReinforceCount = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ReinforceCenter") == 0) {
                    mReinforceCenter = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThreadPoint") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* threadPoint = GameTask::instance_->FindPoint(id);
                        if (threadPoint != 0) {
                            mThreadPoint.push_back(threadPoint);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "ReinforceChara") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        CharaTask* chara = EnemyManager::instance_->FindByScriptId(id);
                        if (chara != 0) {
                            mReinforceChara.push_back(chara);
                        }
                    } while (id != 0);
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em202ForestSpider::Execute() {
    UpdateTarget();
    if (mStatus.IsSilence()) {
        PlayerTask* player = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_MANAMIA);
        if (player != 0 && player->IsLiving()) {
            mStatus.SetConditionWithTime(CharaStatus::COND_SILENCE, 10, 0);
        }
    }
    if (mCanCutThreads > 0) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player != 0 && player->GetSkill() != 0) {
            if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_CHARGE_ATTACK) {
                chr::ControlBase* control = player->mControl.get();
                if (control != 0 && control->IsHitDone() != 0 && mCheckThreadCut != 0) {
                    mCheckThreadCut = 0;
                    bool hit = false;
                    for (int i = 0; i < 4; i++) {
                        if (mThreads[i].mActive != 0) {
                            float radius = 0.7f * player->GetSkill()->mEffect.mRadius;
                            atn::Segment segment;
                            atn::Vector3 start =
                                mThreads[i].mChara->GetModel()->GetNodeMatrix("spine")->GetTranslation();
                            atn::Vector3 end = mModel.GetNodeMatrix("head")->GetTranslation();
                            atn::Vector3 position(player->GetPosition());
                            start.y = 0.0f;
                            end.y = 0.0f;
                            position.y = 0.0f;
                            atn::Sphere sphere;
                            segment.mStart = start;
                            segment.mEnd = end;
                            sphere.mCenter = position;
                            sphere.mRadius = radius;
                            if (atn::IsOverlap(segment, sphere)) {
                                hit = true;
                            }
                        }
                    }
                    if (hit) {
                        mCanCutThreads = 0;
                        if (mCaughtChara != 0) {
                            mCaughtChara->StartThreadRelease();
                        }
                        mCaughtChara = 0;
                        mThreadWait = 600;
                        EndAllThreads();
                        StartThreadCut();
                    }
                }
            } else {
                mCheckThreadCut = 1;
            }
        }
    } else {
        mCheckThreadCut = 1;
    }
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        mActionMode = ACTION_MODE_WAIT;
        UpdateMove();
    } else {
        if (mActionMode == ACTION_MODE_NORMAL) {
            mActionMode = ACTION_MODE_WAIT;
        }
        switch (mActionMode) {
            case ACTION_MODE_NORMAL_ATTACK:
                UpdateAttack();
                break;
            case ACTION_MODE_TACKLE:
                UpdateTackle();
                break;
            case ACTION_MODE_THREAD:
                UpdateThread();
                break;
            case ACTION_MODE_PULL:
                UpdatePull();
                break;
            case ACTION_MODE_SWALLOW:
                UpdateSwallow();
                break;
            case ACTION_MODE_THREAD_CUT:
                UpdateThreadCut();
                break;
            case ACTION_MODE_TURN:
                UpdateTurn();
                break;
            case ACTION_MODE_REINFORCE:
                UpdateReinforce();
                break;
            case ACTION_MODE_MOVE_REINFORCE:
                UpdateMoveReinforce();
                break;
            case ACTION_MODE_MOVE_THREAD:
                UpdateMoveThread();
                break;
            case ACTION_MODE_DEAD:
                ControlDead();
                break;
            case ACTION_MODE_GUARDED:
                UpdateGuardedAction();
                break;
            case ACTION_MODE_STOP:
                UpdateStop();
                break;
            default:
                UpdateIdle();
                if (mActionMode == ACTION_MODE_WAIT) {
                    SelectAction();
                }
                break;
        }
    }
    UpdateStatus();
    Update();
    UpdateThreads();
    mActionTimer++;
    if (mThreadWait > 0) {
        mThreadWait--;
    }
    atn::Vector3 start(mPosition);
    atn::Vector3 end;
    end = start;
    end.y = mPosition.y + mCollisionRadius;
    mColliCapsule.Set(start, end, mCollisionRadius);
    mLegHitTimer++;
    if (mLegHitTimer > 10 && (mActionMode == ACTION_MODE_WAIT || mActionMode == ACTION_MODE_TURN)) {
        PlayLegHits();
        mLegHitTimer = 0;
    }
    SpecialEnemyBase::DamageGimmicks(mPosition, GetDirection(), 1000, 1.2f * mCollisionRadius, PI);
}

void Em202ForestSpider::Draw() {
    atn::Color color(mModelColor);
    if (mStatus.IsDefenseDown()) {
        color = gGuardOffColor;
    }
    mBodyColor = Lerp(mBodyColor, color, 0.15f);
    mModel.FindMaterial("em202_body")->SetMatColor(atn::ToGXColor(mBodyColor));
    mModel.FindMaterial("em202_tail")->SetMatColor(atn::ToGXColor(mBodyColor));
    DrawRegister();
}

void Em202ForestSpider::Damaged(AttackInfo& info, int unused) {
    if (!mStatus.IsDefenseDown() && mActionMode != ACTION_MODE_GUARDED) {
        if (mActionMode != ACTION_MODE_WAIT) {
            info.mForce = atn::constant::VEC3_ZERO;
        }
        if (info.mSkill->mType != db::Skill::TYPE_MAGIC) {
            bool guard = false;
            float dot = (info.mHitPosition - mPosition).Dot(GetDirection());
            // BUG: the angle is in degrees, but cos takes radians.
            if (dot > (float)cos(mGuardTheta / 2.0f)) {
                guard = true;
            }
            if (guard) {
                info.mForce = atn::constant::VEC3_ZERO;
                info.mIsGuarded = 1;
            }
        } else {
            mMagicHitCount++;
            if (mMagicHitCount >= 2) {
                mTargetMagicUser = 1;
            }
        }
    }
    if (mActionMode == ACTION_MODE_STOP) {
        info.mForce *= 0.0f;
    }
    float squareLength = info.mForce.GetSquareLength();
    if (!(fabsf(squareLength) < FLT_EPSILON) && squareLength >= 25.0f) {
        info.mForce.Normalize();
        info.mForce *= 4.9f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em202ForestSpider::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartDead();
    } else if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        StartStop();
    }
}

void Em202ForestSpider::StartGuarded(int noPush) {
    StartGuardedAction();
}

void Em202ForestSpider::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        mDamageSpheres[0].mRadius = 1.5f * mCollisionRadius;
        mDamageSpheres[0].mPosition = mPosition + mColliOffset;
        mDamageSpheres[0].mPosition.y += 0.5f * mDamageSpheres[0].mRadius;
    }
}

void Em202ForestSpider::UpdateTarget() {
    mAIData.mPrevTarget = mAIData.mTarget;
    switch (mActionMode) {
        case ACTION_MODE_THREAD:
        case ACTION_MODE_PULL:
        case ACTION_MODE_SWALLOW:
            mTargetMode = TARGET_MODE_NONE;
            mTarget = mThreadTarget;
            break;
        case ACTION_MODE_MOVE_THREAD:
        case ACTION_MODE_TURN:
            mTargetMode = TARGET_MODE_NONE;
            break;
        default: {
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if (player->GetAttractHate()) {
                mTargetMode = TARGET_MODE_NONE;
                mTarget = player;
            } else {
                PlayerTask* target = 0;
                for (PlayerTask* chara = player; chara != 0; chara = chara->GetNext()) {
                    if (mTargetMagicUser != 0) {
                        if (chara->IsLiving() && chara->GetStatus()->IsJobMagic()) {
                            target = chara;
                            break;
                        }
                    } else {
                        if (chara->IsLiving() && chara->GetStatus()->IsJobHeal()) {
                            target = chara;
                            break;
                        }
                    }
                }
                if (target != 0) {
                    mTargetMode = TARGET_MODE_NONE;
                    mTarget = target;
                } else {
                    mTargetMode = TARGET_MODE_AUTO;
                    mTarget = mAIData.mTarget;
                }
            }
            break;
        }
    }
    mAIData.mTarget = mTarget;
}

void Em202ForestSpider::UpdateMove() {
    float distance = 0.0f;
    float rate = 1.5f;
    atn::Vector3 rotation(mRotation);
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move(mPointMove.GetMoveVector());
        distance = move.GetLength();
        if (distance > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
        move = mTarget->GetPosition() - mPosition;
        move.y = 0.0f;
        float targetDistance = move.GetLength();
        move.Normalize();
        atn::DirectionToRotation(move);
        mRotation.y = move.y;
        if (mIsFastMove != 0) {
            rate *= 2.5f;
        } else if (targetDistance < mStopDist) {
            rate = 0.0f;
        }
        MoveWithoutTurn(distance, rotation, mMoveSpeed * rate);
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
    } else {
        MoveWithTurn(distance, rotation, mMoveSpeed * rate, 0);
    }
}

void Em202ForestSpider::SelectAction() {
    if (mTarget != 0) {
        if (mReinforceTimer > 0) {
            mReinforceTimer--;
            if (mReinforceTimer == 0) {
                if (mReinforceCenter != 0) {
                    StartMoveReinforce();
                } else {
                    StartReinforce();
                }
                return;
            }
        } else if (IsReinforceFew()) {
            mReinforceTimer = mReinforceCount;
        }
        if (mActionTimer >= mWaitTime) {
            float distance = (mTarget->GetPosition() - mPosition).GetLengthXZ();
            if (mThreadWait <= 0 && !mStatus.IsSilence()) {
                StartMoveThread();
            } else if (distance <= mAttackDist) {
                if (mAttackCount % 5 == 0) {
                    StartAttack();
                } else {
                    StartTackle();
                }
            }
        }
    }
}

void Em202ForestSpider::UpdateIdle() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            if (mTarget != mPointMove.mTarget) {
                if (StartTurn(ACTION_MODE_WAIT)) {
                    return;
                }
                mActionMode = ACTION_MODE_WAIT;
                SetControlMode(CONTROL_MODE_ACTION);
            }
        } else {
            if (StartTurn(ACTION_MODE_WAIT)) {
                return;
            }
            mActionMode = ACTION_MODE_WAIT;
            SetControlMode(CONTROL_MODE_ACTION);
            MoveToChara(mTarget, -1.0f, 0);
        }
    }
    UpdateMove();
}

void Em202ForestSpider::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
        } else {
            for (unsigned int i = 0; i < mCaughtCharas.size(); i++) {
                CharaTask* chara = mCaughtCharas[i];
                chara->Activate();
                chara->SetPosition(mPosition);
                chara->SetAttachMatrix(0);
                chara->mSwallowed = 0;
                chara->GetModel()->SetMotion(0, MOTION_ID::CH_DDA00B02, 1.0f, 1, 0, 0.1f, 1);
                chara->StartRevival(10);
            }
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
            AddDefeatExp();
        }
    } else {
        mDeadTime = 5;
    }
}

void Em202ForestSpider::UpdateAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartIdle();
    } else if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) <= 22.0f) {
        BattleTask::instance_->Attack(this, db::GetSkill(mAttackID), mHitId, 0.0f, 30, -1);
    }
}

void Em202ForestSpider::UpdateTackle() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartIdle();
    }
    if (mModel.GetMotionFrame(0) >= 12.0f && mModel.GetMotionFrame(0) <= 17.0f) {
        BattleTask::instance_->Attack(this, db::GetSkill(mTackleID), mHitId, 0.0f, 30, -1);
    }
}

void Em202ForestSpider::UpdateThread() {
    if (mActionState == 0) {
        atn::Vector3 direction = mThreadTarget->GetPosition() - mPosition;
        direction.Normalize();
        mRotation = atn::GetRotationFromDirection(direction);
        if (mActionTimer > 30) {
            mModel.ClearMotion(0, 0.0f);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 0, 0, 0.1f, 1);
            mActionTimer = 0;
            mActionState = 1;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mThreads[0].mHit != 0) {
            mCaughtChara = mThreads[0].mChara;
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            const db::CharaIdTable* table = mCaughtChara->GetCharaIdTable();
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_SPIDER_CATCHE), table->mName);
            BattleTask::instance_->AddLogMessage(text);
            GameTask::instance_->SetLocalFlag(110, mCaughtChara->IsPlayer() ? 10 : mCaughtChara->GetScriptId());
            StartPull();
        } else {
            mThreadWait = 600;
            EndAllThreads();
            StartIdle();
        }
    } else if (mActionTimer == 15) {
        // The first thread is for the target.
        int next = 1;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->IsFreezeTask() && (player->IsAlive() || player->GetStatus()->mLife > 0)) {
                int index = next;
                int isTarget = 0;
                if (player == mThreadTarget) {
                    index = 0;
                    isTarget = 1;
                }
                if (player->IsDead()) {
                    HitThread(player, index, isTarget);
                } else {
                    CreateThread(player, index, isTarget);
                    atn::eff::nbEffGroup(&mThreads[index], 100);
                    atn::EffectManager::instance_->PlayEx(&mThreads[index].mBs006b01Eff, -1, 5,
                                                          &mThreads[index].mHeadMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
                }
                if (player != mThreadTarget) {
                    next++;
                }
            }
        }
    }
}

void Em202ForestSpider::UpdatePull() {
    bool caught = false;
    if (mCaughtChara->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
        if (mCaughtChara->GetCtrlModeSub() == CTRL_SUB_THREAD_CATCH) {
            mActionTimer = 0;
            atn::Vector3 direction = mCaughtChara->GetPosition() - mPosition;
            direction.y = 0.0f;
            float angle = PI / 2.0f + mCaughtChara->GetRotation().y;
            mTurnStep = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - angle) / 10.0f;
            caught = true;
        } else if (mCaughtChara->GetCtrlModeSub() == CTRL_SUB_THREAD_CATCH_2) {
            atn::Vector3 direction = mCaughtChara->GetPosition() - mPosition;
            direction.y = 0.0f;
            float distance = direction.GetLength();
            if (mActionTimer <= 10) {
                float speed = distance - 40.0f;
                atn::Vector3 position(mCaughtChara->GetPosition());
                speed = speed < 1.5f ? speed : 1.5f;
                speed = speed > -1.5f ? speed : -1.5f;
                atn::Vector3 move = (-direction).GetNormalize() * speed;
                mCaughtChara->SetPosition(move + position);
                atn::Vector3 rotation(mCaughtChara->GetRotation());
                rotation.y += mTurnStep;
                mCaughtChara->SetRotation(rotation);
            } else if (distance <= 45.0f) {
                StartSwallow();
                return;
            } else {
                float speed = distance - 40.0f;
                atn::Vector3 position(mCaughtChara->GetPosition());
                speed = speed < mPullSpeedMax ? speed : mPullSpeedMax;
                atn::Vector3 move = (-direction).GetNormalize() * speed;
                mCaughtChara->SetPosition(move + position);
            }
            caught = true;
        }
    }
    if (!caught) {
        mCaughtChara->StartThreadRelease();
        mCaughtChara = 0;
        mThreadWait = 600;
        EndAllThreads();
        StartThreadCut();
    }
}

void Em202ForestSpider::UpdateSwallow() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const db::CharaIdTable* table = mCaughtChara->GetCharaIdTable();
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_SPIDER_EATEN), table->mName);
        BattleTask::instance_->AddLogMessage(text);
        mThreadWait = 600;
        mCaughtCharas.push_back(mCaughtChara);
        mCaughtChara->Deactivate();
        mCaughtChara = 0;
        EndAllThreads();
        StartIdle();
    }
}

void Em202ForestSpider::UpdateThreadCut() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartIdle();
    }
}

void Em202ForestSpider::UpdateTurn() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mTarget = mTurnTarget;
        switch (mAfterTurnAction) {
            case ACTION_MODE_NORMAL_ATTACK:
                StartAttack();
                break;
            case ACTION_MODE_TACKLE:
                StartTackle();
                break;
            case ACTION_MODE_THREAD:
                StartThread();
                break;
            default:
                StartIdle();
                break;
        }
    } else if (5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 16.0f) {
        mTurnProgress += 2;
        float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
        mRotation.y = atn::NormalizeAngle(mTurnStartRotation + mTurnProgress * angle / 12.0f);
    }
}

void Em202ForestSpider::UpdateReinforce() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ReviveCharas();
        StartIdle();
    }
}

void Em202ForestSpider::UpdateMoveReinforce() {
    const gs::WarpPoint* point = GameTask::instance_->FindPoint(mReinforceCenter);
    atn::Vector3 difference = mPosition - point->mPosition;
    difference.y = 0.0f;
    if (difference.GetSquareLength() < 100.0f) {
        mIsFastMove = 0;
        mRotation.y = point->mRotationY;
        StartReinforce();
    } else {
        UpdateMove();
    }
}

void Em202ForestSpider::UpdateMoveThread() {
    atn::Vector3 difference = mPosition - mGoalPoint->mPosition;
    difference.y = 0.0f;
    if (difference.GetSquareLength() < 100.0f) {
        mIsFastMove = 0;
        if (!StartTurn(ACTION_MODE_THREAD)) {
            StartThread();
        }
    } else {
        UpdateMove();
    }
}

void Em202ForestSpider::UpdateStop() {
    if (mActionTimer >= 450) {
        StartIdle();
    }
}

void Em202ForestSpider::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

void Em202ForestSpider::StartIdle() {
    ResetAction();
    mActionMode = ACTION_MODE_WAIT;
    SetControlMode(CONTROL_MODE_ACTION);
    mCanCutThreads = 0;
    mIsFastMove = 0;
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
}

void Em202ForestSpider::StartDead() {
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    if (mCaughtChara != 0) {
        mCaughtChara->StartThreadRelease();
        mCaughtChara = 0;
        EndAllThreads();
    }
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBd003Efp, &mModel, 1.0f);
    StopModelEfp(1);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
}

void Em202ForestSpider::StartTackle() {
    if (!StartTurn(ACTION_MODE_TACKLE)) {
        ResetAction();
        mActionMode = ACTION_MODE_TACKLE;
        mAttackCount++;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202ForestSpider::StartAttack() {
    if (!StartTurn(ACTION_MODE_NORMAL_ATTACK)) {
        ResetAction();
        mActionMode = ACTION_MODE_NORMAL_ATTACK;
        mAttackCount++;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202ForestSpider::StartThread() {
    ResetAction();
    mActionMode = ACTION_MODE_THREAD;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, mModel.GetMotionEndFrame(0) / 60.0f);
    mThreadTarget = FindThreadTarget();
}

CharaTask* Em202ForestSpider::FindThreadTarget() {
    if (GameTask::instance_ != 0 && GameTask::instance_->mIsDungeonFinished != 0) {
        return mTarget;
    }
    // Numbers of the members in the order of preference.
    int members[] = {5, 2, 4, 0, -1};
    CharaTask* target = 0;
    for (int* member = members; target == 0 && *member >= 0; member++) {
        target = PlayerManager::instance_->GetPlayerByType(*member);
        if (target == 0 || !target->IsRunning()) {
            target = 0;
        }
    }
    if (target == 0) {
        target = mTarget;
    }
    return target;
}

void Em202ForestSpider::StartPull() {
    ResetAction();
    mActionMode = ACTION_MODE_PULL;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 1, 0, 0.1f, 1);
    mCanCutThreads = mThreadCutStart;
}

void Em202ForestSpider::StartSwallow() {
    ResetAction();
    mActionMode = ACTION_MODE_SWALLOW;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03D, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 direction = mCaughtChara->GetPosition() - mPosition;
    direction.Normalize();
    mRotation = atn::GetRotationFromDirection(direction);
    mCanCutThreads = 0;
    atn::EffectManager::instance_->GroupClear(&mThreads[0], 103, 1);
    mCaughtChara->SetPosition(mPosition + direction * 45.0f);
    mCaughtChara->SetRotation(atn::GetRotationFromDirection(direction));
    mCaughtChara->StartThreadDead(this);
    int id;
    if (mCaughtChara->IsPlayer()) {
        id = 10;
    } else {
        id = mCaughtChara->GetScriptId();
    }
    GameTask::instance_->SetLocalFlag(121, id);
    if (mCaughtChara->IsPlayer()) {
        GameTask::instance_->RequestGameOver();
    }
}

void Em202ForestSpider::StartThreadCut() {
    ResetAction();
    mActionMode = ACTION_MODE_THREAD_CUT;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 0, 0.1f, 1);
}

bool Em202ForestSpider::StartTurn(int mode) {
    if (mTarget == 0) {
        return false;
    }
    if (mActionMode == ACTION_MODE_TURN) {
        return false;
    }
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
    float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
    if (-PI / 8.0f < angle && angle < PI / 8.0f) {
        return false;
    }
    mTurnProgress = 0;
    mAfterTurnAction = mode;
    mTurnTarget = mTarget;
    ResetAction();
    mActionMode = ACTION_MODE_TURN;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    return true;
}

void Em202ForestSpider::StartReinforce() {
    ResetAction();
    mActionMode = ACTION_MODE_REINFORCE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.5f);
}

void Em202ForestSpider::StartMoveReinforce() {
    ResetAction();
    mActionMode = ACTION_MODE_MOVE_REINFORCE;
    mIsFastMove = 1;
    MoveToWarpPoint(mReinforceCenter, CharaPointMove::FLAG_EXACT_POINT);
}

void Em202ForestSpider::StartMoveThread() {
    ResetAction();
    mActionMode = ACTION_MODE_MOVE_THREAD;
    mIsFastMove = 1;
    mGoalPoint = FindThreadPoint();
    if (mGoalPoint != 0) {
        MoveToWarpPoint(mGoalPoint->mId, CharaPointMove::FLAG_EXACT_POINT);
    } else if (!StartTurn(ACTION_MODE_THREAD)) {
        StartThread();
    }
}

void Em202ForestSpider::StartStop() {
    ResetAction();
    mActionMode = ACTION_MODE_STOP;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 1, 0.1f, 1);
    atn::eff::nbEffGroup(this, 200);
    atn::EffectManager::instance_->PlayEfp(mSc00301bEfp, &mModel, 1.0f);
    BattleTask::Order()->PopupCondition(GetCapsuleCenter(), CharaStatus::COND_PARALYSIS);
}

void Em202ForestSpider::UpdateGuardedAction() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartIdle();
    }
}

void Em202ForestSpider::StartGuardedAction() {
    ResetAction();
    mActionMode = ACTION_MODE_GUARDED;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_DAMAGE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA12, 0.0f, 0, 0, 0.05f, 1);
}

int Em202ForestSpider::IsCaught(const CharaTask* chara) const {
    for (unsigned int i = 0; i < mCaughtCharas.size(); i++) {
        if (mCaughtCharas[i] == chara) {
            return 1;
        }
    }
    return 0;
}

void Em202ForestSpider::PlayLegHits() {
    static const char* sLegNodes[6] = {"leftbackarm2",  "leftmiddlearm2",  "leftfrontarm2",
                                       "rightbackarm2", "rightmiddlearm2", "rightfrontarm2"};
    bool played = false;
    for (int i = 0; i < 6; i++) {
        atn::Vector3 end;
        end = mModel.GetNodeMatrix(sLegNodes[i])->GetTranslation();
        end -= GetPosition();
        end.x *= 1.3f;
        end.z *= 1.3f;
        end += GetPosition();
        end.y = mPosition.y;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, GetPosition(), end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0)) {
            if (!played && atn::SE::IsLoadedBank(LEG_SE_GROUP)) {
                atn::SE::Play(LEG_SE, entry.mPosition, 1.0f, 0, -1);
                played = true;
            }
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mUc007Efp, entry.mPosition, atn::constant::VEC3_ZERO, 1.0f);
        }
    }
}

void Em202ForestSpider::ReviveCharas() {
    int count = 0;
    atn::Vector3 offset(0.0f, 0.0f, 40.0f);
    for (unsigned int i = 0; i < mReinforceChara.size(); i++) {
        CharaTask* chara = mReinforceChara[i];
        if (chara != 0 && (chara->IsDead() || chara->GetAIData()->mBattleMode == 0)) {
            offset.Transform(atn::RotMatrix('y', PI / 2.0f));
            atn::Vector3 position = mPosition + offset;
            atn::Vector3 rotation(0.0f, atn::GetRotationFromDirection(offset).y, 0.0f);
            chara->SetDeadDone(0);
            chara->MeltTask();
            chara->Activate();
            chara->ResumeTask();
            chara->GetStatus()->ResetHpMp();
            chara->StoreActionMode(ACTION_MODE_NORMAL);
            chara->ClearAiAction(0, 1, 1, 1);
            chara->SetPosition(position);
            chara->SetRotation(rotation);
            chara->Update();
            chara->GetAIData()->mBattleMode = 1;
            chara->StartAppear(position, offset);
            count++;
        }
    }
    if (count > 0) {
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_SPIDER_BRING), mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
}

bool Em202ForestSpider::IsReinforceFew() const {
    unsigned int count = 0;
    if (mReinforceChara.empty()) {
        return false;
    }
    unsigned int num = mReinforceChara.size();
    for (unsigned int i = 0; i < num; i++) {
        CharaTask* chara = mReinforceChara[i];
        if (chara != 0 && !chara->IsDead() && chara->GetAIData()->mBattleMode != 0) {
            count++;
        }
    }
    if (count <= 1) {
        return true;
    }
    return false;
}

void Em202ForestSpider::GetPlayersCenter(atn::Vector3& result) {
    int count = 1;
    result = atn::constant::VEC3_ZERO;
    result = PlayerManager::instance_->GetCharaTop()->GetPosition();
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        if (!chara->IsDead() && chara->GetAIData()->mBattleMode != 0) {
            count++;
            result += chara->GetPosition();
        }
    }
    float scale = 1.0f / count;
    result *= scale;
}

const gs::WarpPoint* Em202ForestSpider::FindThreadPoint() {
    // Looks for the farthest point.
    atn::Vector3 center;
    GetPlayersCenter(center);
    const gs::WarpPoint* farthest = 0;
    float maxLength = 0.0f;
    for (unsigned int i = 0; i < mThreadPoint.size(); i++) {
        float squareLength = (center - mThreadPoint[i]->mPosition).GetSquareLength();
        if (maxLength < squareLength) {
            maxLength = squareLength;
            farthest = mThreadPoint[i];
        }
    }
    return farthest;
}

int Em202ForestSpider::CanSeeChara(CharaTask* chara) {
    atn::Vector3 start = mModel.GetNodeMatrix("head")->GetTranslation();
    atn::Vector3 end = chara->GetModel()->GetNodeMatrix("waist")->GetTranslation();
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, &mColliCapsule,
                                                  0)) {
        return 0;
    }
    return 1;
}

void Em202ForestSpider::CreateThread(CharaTask* chara, int index, int isTarget) {
    Thread* thread = &mThreads[index];
    thread->mActive = 1;
    thread->mIsTarget = isTarget;
    atn::EffectManager::instance_->GroupClear(thread, 100, 1);
    atn::EffectManager::instance_->GroupClear(thread, 101, 1);
    atn::EffectManager::instance_->GroupClear(thread, 103, 0);
    thread->mHit = 0;
    thread->mFlightTimer = 30;
    atn::Vector3 start = mModel.GetNodeMatrix("head")->GetTranslation();
    atn::Vector3 end = chara->GetModel()->GetNodeMatrix("waist")->GetTranslation();
    thread->mChara = chara;
    thread->mMove = end - start;
    thread->mMove.Normalize();
    thread->mMove *= 60.0f;
    thread->mHeadMatrix.SetIdentity();
    thread->mHeadMatrix.Rotate(atn::GetRotationFromDirection(thread->mMove));
    thread->mHeadMatrix.SetTranslation(start);
    atn::Vector3 direction = thread->mMove.GetNormalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    float scale = direction.GetLength() / 50.0f;
    thread->mLineMatrix.SetIdentity();
    thread->mLineMatrix.SetTranslation(start);
    thread->mLineMatrix.Rotate(rotation);
    thread->mLineMatrix.Scale(1.0f, 1.0f, scale);
    atn::eff::nbEffGroup(thread, 101);
    atn::EffectManager::instance_->PlayEx(&thread->mBs00901Eff, -1, 5, &thread->mLineMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
}

void Em202ForestSpider::HitThread(CharaTask* player, int index, int isTarget) {
    CreateThread(player, index, isTarget);
    mThreads[index].mHeadMatrix.SetTranslation(player->GetModel()->GetNodeMatrix("waist")->GetTranslation());
    mThreads[index].mHit = 1;
    mThreads[index].mChara->StartThreadCatch(this, mThreads[index].mIsTarget);
    atn::SE::Play("SE_EM202_012", mThreads[index].mHeadMatrix.GetTranslation(), 1.0f, 0, -1);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mThreads[index].mBs006cEfp, 0,
                                           mThreads[index].mHeadMatrix.GetTranslation(),
                                           atn::GetRotationFromDirection(mThreads[index].mMove), 1.0f);
    atn::eff::nbEffGroup(&mThreads[index], 102);
    atn::EffectManager::instance_->PlayEfp(mThreads[index].mBs011Efp, mThreads[index].mChara->GetModel(), 1.0f);
    atn::eff::nbEffGroup(&mThreads[index], 103);
    atn::EffectManager::instance_->PlayEfp(mThreads[index].mUc045Efp, mThreads[index].mChara->GetModel(), 1.0f);
}

void Em202ForestSpider::EndAllThreads() {
    for (int i = 0; i < 4; i++) {
        EndThread(i);
    }
}

void Em202ForestSpider::EndThread(int index) {
    Thread* thread = &mThreads[index];
    thread->mActive = 0;
    thread->mIsTarget = 0;
    atn::EffectManager::instance_->GroupClear(thread, 100, 1);
    atn::EffectManager::instance_->GroupClear(thread, 101, 1);
    atn::EffectManager::instance_->GroupClear(thread, 102, 0);
    atn::EffectManager::instance_->GroupClear(thread, 103, 0);
    if (thread->mHit != 0 && thread->mChara != 0) {
        if (thread->mChara == PlayerManager::instance_->GetCharaTop()) {
            if (!GameTask::instance_->GetLocalFlag(115)) {
                GameTask::instance_->SetLocalFlag(115, 1);
            }
        }
        if (thread->mChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            (thread->mChara->GetCtrlModeSub() == CTRL_SUB_THREAD_CATCH ||
             thread->mChara->GetCtrlModeSub() == CTRL_SUB_THREAD_CATCH_2)) {
            thread->mChara->StartThreadRelease();
        }
        if (!thread->mChara->mSwallowed) {
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(thread->mBs011dEfp, thread->mChara->GetModel(), 1.0f);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEx(&thread->mBs01001Eff, -1, 5, &thread->mLineMatrix, 0, 0, 1.0f, 0, 0,
                                                  -1, 1);
        }
    }
    thread->mHit = 0;
    thread->mChara = 0;
}

void Em202ForestSpider::UpdateThreads() {
    for (int i = 0; i < 4; i++) {
        Thread* thread = &mThreads[i];
        if (thread->mActive != 0) {
            if (thread->mHit != 0) {
                if (thread->mChara != 0) {
                    atn::Matrix3x4 matrix(*thread->mChara->GetModel()->GetNodeMatrix("spine"));
                    thread->mHeadMatrix = matrix;
                    bool caught = false;
                    if (thread->mIsTarget == 0) {
                        if (thread->mChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                            (thread->mChara->GetCtrlModeSub() == CTRL_SUB_THREAD_CATCH ||
                             thread->mChara->GetCtrlModeSub() == CTRL_SUB_THREAD_CATCH_2)) {
                            caught = true;
                        }
                        if (!caught) {
                            EndThread(i);
                        }
                    }
                }
            } else {
                thread->mFlightTimer--;
                if (thread->mFlightTimer < 0) {
                    EndThread(i);
                    break;
                }
                atn::Vector3 start = thread->mHeadMatrix.GetTranslation();
                atn::Vector3 end = start + thread->mMove;
                // Fragile objects that the thread touches change their state.
                for (GimmickCommon* gimmick = GimmickManager::Order()->GetHead(); gimmick != 0;
                     gimmick = gimmick->GetNext()) {
                    if (gimmick->GetKind() == GimmickCommon::KIND_FRAGILE_OBJECT) {
                        atn::Vector3 flatStart(start);
                        flatStart.y = 0.0f;
                        atn::Vector3 flatEnd(end);
                        flatEnd.y = 0.0f;
                        atn::Vector3 position(gimmick->GetPosition());
                        position.y = 0.0f;
                        atn::Vector3 line = flatEnd - flatStart;
                        float squareLength = line.GetSquareLength();
                        float rate = -line.Dot(flatStart - position) / squareLength;
                        if (0.0f < rate && rate < 1.0f) {
                            atn::Vector3 nearest = flatStart + line * rate;
                            float radius = gimmick->GetRadius();
                            if ((nearest - position).GetLength() < radius && gimmick->IsDamageable()) {
                                gmk::ScriptParam param;
                                param.mState = 4;
                                gimmick->ScriptTrigger(&param);
                                atn::ColliList::GetInstance()->UpdateActives();
                            }
                        }
                    }
                }
                atn::ColliResult entry;
                if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, mColliMask, &mColliCapsule, 0)) {
                    if (entry.mOwner != 0 && entry.mOwner->IsCharaColli()) {
                        if (entry.mOwner->GetOwner() == thread->mChara) {
                            thread->mHeadMatrix.SetTranslation(entry.mPosition);
                            atn::EffectManager::GetInstance()->GroupClear(thread, 100, 1);
                            thread->mHit = 1;
                            thread->mChara->StartThreadCatch(this, thread->mIsTarget);
                            atn::SE::Play("SE_EM202_012", thread->mHeadMatrix.GetTranslation(), 1.0f, 0, -1);
                            atn::EffectManager::GetInstance()->SetGroup(0, 0);
                            atn::EffectManager::GetInstance()->PlayEfp(
                                thread->mBs006cEfp, 0, thread->mHeadMatrix.GetTranslation(),
                                atn::GetRotationFromDirection(thread->mMove), 1.0f);
                            atn::EffectManager::GetInstance()->SetGroup(thread, 102);
                            atn::EffectManager::GetInstance()->PlayEfp(thread->mBs011Efp, thread->mChara->GetModel(),
                                                                       1);
                            atn::EffectManager::GetInstance()->SetGroup(thread, 103);
                            atn::EffectManager::GetInstance()->PlayEfp(thread->mUc045Efp, thread->mChara->GetModel(),
                                                                       1);
                        } else {
                            thread->mHeadMatrix.SetTranslation(end);
                        }
                    } else {
                        thread->mChara = 0;
                        EndThread(i);
                    }
                } else {
                    thread->mHeadMatrix.SetTranslation(end);
                }
            }
            atn::Vector3 head = mModel.GetNodeMatrix("head")->GetTranslation();
            atn::Vector3 direction = thread->mHeadMatrix.GetTranslation() - head;
            atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
            float scale = direction.GetLength() / 50.0f;
            thread->mLineMatrix.SetIdentity();
            thread->mLineMatrix.SetTranslation(head);
            thread->mLineMatrix.Rotate(rotation);
            thread->mLineMatrix.Scale(1.0f, 1.0f, scale);
        }
    }
}

void Em202ForestSpider::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em202_FSpider");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}

