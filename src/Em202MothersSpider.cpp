#include "Em202MothersSpider.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlBase.h"
#include "db/CharaParam.h"
#include "db/Skill.h"

Em202MothersSpider::Em202MothersSpider(atn::Task* parent, const gs::NpcSetPoint* point)
    : Em202ForestSpider(parent, point), mSpitOutPoint(0), mDamageRate(0.05f), mSpitOutNum(5), mSpitOutTime(300) {
    mMustSpitOut = 0;
    mPullSpeedMax = 3.0f;
    mColliMask = 0;
    mInnerHitCount = 0;
    mModelColor = atn::Color(0.945098f, 0.7137255f, 0.3176471f, 1.0f);
    mThreadWait = 450;
    mSk002dEfp.LoadRequest("/effect/ef_sk002d.efp");
}

Em202MothersSpider::~Em202MothersSpider() {}

bool Em202MothersSpider::Query() {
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
        !mUc007Efp.IsLoading() && !mSk002dEfp.IsLoading() && !mParamFile.IsLoading() && !loading) {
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
                } else if (strcmp(cell, "DamageRate") == 0) {
                    mDamageRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "SpitOutNum") == 0) {
                    mSpitOutNum = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "SpitOutTime") == 0) {
                    mSpitOutTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ReinforceCount") == 0) {
                    mReinforceCount = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ReinforceCenter") == 0) {
                    mReinforceCenter = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "SpitOutPoint") == 0) {
                    mSpitOutPoint = GameTask::instance_->FindPoint(atn::atoi(csv.GetNextCell()));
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
        mIsHomingTarget = 1;
        CreateMindows();
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em202MothersSpider::Execute() {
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
                        mThreadWait = 450;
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
            case ACTION_MODE_MOVE_SPIT_OUT:
                UpdateMoveSpitOut();
                break;
            case ACTION_MODE_SPIT_OUT:
                UpdateSpitOut();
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
    for (unsigned int i = 0; i < mCaughtCharas.size(); i++) {
        if (!mCaughtCharas[i]->HasBufferedSkill(db::SKILL_ID_DIFFUSE_HOLY_WEAK, 0) &&
            !mCaughtCharas[i]->HasBufferedSkill(db::SKILL_ID_DIFFUSE_SHINING_WEAK, 0)) {
            mCaughtCharas[i]->GetStatus()->mBaseParam.mHPRecovery -= mDamageRate;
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
    mSwallowMatrix = atn::RotMatrix('y', mRotation.y);
    atn::Vector3 translation(mPosition);
    atn::Vector3 offset(0.0f, 24.0f, -2.0f);
    offset.Transform(mSwallowMatrix);
    translation += offset;
    mSwallowMatrix.SetTranslation(translation);
}

void Em202MothersSpider::Damaged(AttackInfo& info, int unused) {
    if (IsAttackMagic(info.mSkill) && info.mAttacker->IsFriend() && !IsCaught(info.mAttacker) &&
        info.mSkill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.0f) {
        info.mResult.mAmount = 0;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mIsPopupShown = 0;
        return;
    }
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
    if (info.mAttacker != 0 && info.mAttacker->mSwallowed) {
        info.mIsGuarded = 0;
        info.mFlags |= AttackInfo::FLAG_NO_DEFENSE;
        info.mFlags |= AttackInfo::FLAG_NO_ATTRIBUTE;
        if (info.mSkill->mType == db::Skill::TYPE_MAGIC) {
            info.mForce = atn::constant::VEC3_ZERO;
        }
    }
    float squareLength = info.mForce.GetSquareLength();
    if (!(fabsf(squareLength) < FLT_EPSILON) && squareLength >= 25.0f) {
        info.mForce.Normalize();
        info.mForce *= 4.9f;
    }
    if (mActionMode == ACTION_MODE_MOVE_SPIT_OUT || mActionMode == ACTION_MODE_SPIT_OUT) {
        info.mForce *= 0.0f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em202MothersSpider::DamagedSub(AttackInfo& info) {
    if (!mCaughtCharas.empty()) {
        if (info.mAttacker != 0 && info.mAttacker->mSwallowed) {
            mInnerHitCount++;
            if (mMustSpitOut == 0 && mInnerHitCount > mSpitOutNum) {
                atn::Vector3 direction = GetDirection();
                direction.Transform(atn::RotMatrix('y', PI));
                StartDamageReaction(direction, -1);
                mMustSpitOut = 1;
            }
        }
        if (info.mSkill->mType == db::Skill::TYPE_MAGIC) {
            atn::Vector3 direction = GetDirection();
            direction.Transform(atn::RotMatrix('y', PI));
            StartDamageReaction(direction, -1);
            mMustSpitOut = 1;
        }
    }
    if (mActionMode == ACTION_MODE_STOP) {
        info.mForce *= 0.0f;
    }
    if (IsDead()) {
        StartDead();
        mSoundHandle.Stop(0, 0);
    }
}

int Em202MothersSpider::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                          const atn::Vector3& direction) const {
    if (IsAttackMagic(skill) && attacker->IsFriend() && !IsCaught(attacker) &&
        skill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.0f) {
        return 3;
    }
    return 0;
}

void Em202MothersSpider::UpdateTarget() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode >= ACTION_MODE_THREAD && mActionMode <= ACTION_MODE_SWALLOW) {
        mTargetMode = TARGET_MODE_NONE;
        mTarget = mThreadTarget;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    if (mTarget == 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->mSwallowed) {
                mTarget = player;
            }
        }
    }
    mAIData.mTarget = mTarget;
}

void Em202MothersSpider::UpdateMove() {
    float distance = 0.0f;
    float rate = 1.0f;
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
        // The initial value is not used, but its constant stands at this place in .sdata2 (0x8088391C).
        float targetDistance = 1.0e16f;
        targetDistance = move.GetLength();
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

void Em202MothersSpider::SelectAction() {
    if (!mCaughtCharas.empty()) {
        if (mCaughtCharas[0]->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            mMustSpitOut = 1;
        }
        if (mMustSpitOut != 0) {
            StartMoveSpitOut();
            mMustSpitOut = 0;
            return;
        }
    }
    if (mTarget != 0 && mActionTimer >= mWaitTime) {
        if (mThreadWait <= 0 && !mStatus.IsSilence() &&
            mCaughtCharas.empty()) {
            StartMoveThread();
        } else if ((mTarget->GetPosition() - mPosition).GetLengthXZ() <= mAttackDist) {
            if (mAttackCount % 5 == 0) {
                StartAttack();
            } else {
                StartTackle();
            }
        }
    }
}

void Em202MothersSpider::StartSwallow() {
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
        id = -1;
        if (!GameTask::instance_->GetLocalFlag(230)) {
            GameTask::instance_->SetLocalFlag(230, 1);
        } else {
            GameTask::instance_->SetLocalFlag(234, 1);
        }
    } else {
        id = mCaughtChara->GetScriptId();
        if (!GameTask::instance_->GetLocalFlag(231)) {
            GameTask::instance_->SetLocalFlag(231, 1);
        } else {
            GameTask::instance_->SetLocalFlag(235, 1);
        }
    }
    GameTask::instance_->SetLocalFlag(121, id);
}

void Em202MothersSpider::UpdateSwallow() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mThreadWait = 450;
        mCaughtCharas.push_back(mCaughtChara);
        mCaughtChara->ResetControl(0, 0, 0);
        mCaughtChara->mSwallowed = 1;
        mCaughtChara->SetAttachMatrix(&mSwallowMatrix);
        mCaughtChara->ClearAiAction(0, 1, 1, 1);
        mCaughtChara = 0;
        EndAllThreads();
        StartIdle();
        mMustSpitOut = 0;
        mInnerHitCount = 0;
    }
}

void Em202MothersSpider::StartMoveSpitOut() {
    ResetAction();
    mActionMode = ACTION_MODE_MOVE_SPIT_OUT;
    mIsFastMove = 1;
    if (mSpitOutPoint != 0) {
        MoveToWarpPoint(mSpitOutPoint->mId, CharaPointMove::FLAG_EXACT_POINT);
    } else {
        StartSpitOut();
    }
}

void Em202MothersSpider::UpdateMoveSpitOut() {
    atn::Vector3 difference = mPosition - mSpitOutPoint->mPosition;
    difference.y = 0.0f;
    if (difference.GetSquareLength() < 100.0f) {
        mIsFastMove = 0;
        StartSpitOut();
    } else {
        UpdateMove();
    }
}

void Em202MothersSpider::StartSpitOut() {
    ResetAction();
    mActionMode = ACTION_MODE_SPIT_OUT;
    SetControlMode(CONTROL_MODE_ACTION);
    mRotation = atn::Vector3(0.0f, mSpitOutPoint->mRotationY, 0.0f);
    mSpitOutTimer = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
}

// Tells the scripts that the player (232) or a friend (233) was spat out; returns whether it is the first time. The
// caller does not use the result: it is inferred from the code of Em202MothersSpider::UpdateSpitOut.
inline bool Em202MothersSpider::SetSpitOutFlag(const CharaTask* chara) {
    if (chara->IsPlayer()) {
        if (!GameTask::instance_->GetLocalFlag(232)) {
            GameTask::instance_->SetLocalFlag(232, 1);
            return true;
        }
    } else {
        if (!GameTask::instance_->GetLocalFlag(233)) {
            GameTask::instance_->SetLocalFlag(233, 1);
            return true;
        }
    }
    return false;
}

void Em202MothersSpider::UpdateSpitOut() {
    // The result of this loop is not used.
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    while (player != 0) {
        player = player->GetNext();
    }
    switch (mActionState) {
        case 0:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mActionState++;
                atn::eff::nbEffGroup(this, 100);
                atn::EffectManager::instance_->PlayEfp(mSk002dEfp, &mModel, 1.0f);
                mSoundHandle = atn::SE::Play("SE_EM202_008", mPosition, 1.0f, 0, -1);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        case 1:
            mSpitOutTimer++;
            if (mSpitOutTimer >= 5) {
                mActionState++;
                mSpitOutTimer = 0;
                atn::EffectManager::instance_->GroupClear(this, 100, 1);
                mSoundHandle.Stop(0, 0);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
            }
            break;
        case 2:
            if (mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) <= 15.0f) {
                atn::Vector3 direction = GetDirection();
                atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
                position += direction * 10.0f;
                if (!mCaughtCharas.empty()) {
                    for (unsigned int i = 0; i < mCaughtCharas.size(); i++) {
                        mCaughtCharas[i]->mSwallowed = 0;
                        mCaughtCharas[i]->SetAttachMatrix(0);
                        mCaughtCharas[i]->SetPosition(position);
                        mCaughtCharas[i]->GetStatus()->SetConditionChange(CharaStatus::COND_BETOBETO, 300, 0, 0, 0, 0,
                                                                          1);
                        mCaughtCharas[i]->ResetControl(0, 0, 0);
                        mCaughtCharas[i]->StartKnockdown(direction * 25.0f, -1, 0);
                        SetSpitOutFlag(mCaughtCharas[i]);
                    }
                    mCaughtCharas.clear();
                }
                mThreadWait = 450;
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                StartIdle();
            }
            break;
    }
}

const gs::WarpPoint* Em202MothersSpider::FindThreadPoint() {
    // Looks for the nearest point.
    atn::Vector3 center;
    GetPlayersCenter(center);
    const gs::WarpPoint* nearest = 0;
    float minLength = 1.0e16f;
    for (unsigned int i = 0; i < mThreadPoint.size(); i++) {
        float squareLength = (center - mThreadPoint[i]->mPosition).GetSquareLength();
        if (minLength > squareLength) {
            minLength = squareLength;
            nearest = mThreadPoint[i];
        }
    }
    return nearest;
}

CharaTask* Em202MothersSpider::FindThreadTarget() {
    CharaTask* target = mTarget;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (CanSeeChara(player)) {
            if (target == 0 || rand() % 100 < 70) {
                target = player;
            }
        }
    }
    return target;
}
