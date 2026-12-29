#include "CharaAIData.h"

#include <stdlib.h>
#include <string.h>

#include "AIManager.h"
#include "BattleCharaTask.h"
#include "CharaTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"

// 0x8011BD14
CharaAIData::CharaAIData()
    : mState(STATE_INIT),
      mStateTimer(0),
      mStartMovePoint(0),
      mAreaID(0),
      mBaseAreaID(0),
      mTime(0),
      mBattleMode(0),
      mTarget(0),
      mPrevTarget(0),
      mGuardTarget(0),
      mTargetGimmick(0),
      mTeamAI(0),
      mActionFlag(0),
      mSkillPack(0),
      mIsAssigned(0),
      mActEndFlg(0),
      mLoopMotion(0),
      mHoldBack(0),
      mDiveFromAttack(0),
      mDiveSide(0),
      mActMode(ACT_WAIT),
      mOldActMode(ACT_WAIT),
      mActModeSub(0),
      mActFrame(0),
      mActCount(0),
      mDestPosition(0.0f, 0.0f, 0.0f),
      mDistance(0.0f),
      mActTarget(0),
      mTargetEffect(0),
      mJob(0),
      mTargetType(0),
      mStuckCount(0),
      mDamageWait(0),
      mTargetEffectTime(0) {
    ClearScriptData();
    memset(mMotionIds, 0, sizeof(mMotionIds));
    mPointMove.Reset();
}

// 0x8011BE54
void CharaAIData::ClearScriptData() {
    mActionFlag &= ~(ACTION_FLAG_BASE_AREA | ACTION_FLAG_NEAR_HIDE);
    memset(mVar, 0, sizeof(mVar));
    memset(mChara, 0, sizeof(mChara));
    memset(mComment, 0, sizeof(mComment));
}

// 0x8011BEB8
void CharaAIData::ClearAction(int clearGimmick) {
    mState = STATE_INIT;
    if (clearGimmick != 0) {
        mTargetGimmick = 0;
    }
    mTime = 0;
    SetAction(ACT_WAIT);
    mPointMove.Reset();
    mActionFlag |= ACTION_FLAG_NEAR_HIDE;
}

// 0x8011BF3C
atn::Vector3 CharaAIData::GetTargetPosition(int kind) const {
    if (mTargetGimmick != 0) {
        return mTargetGimmick->GetCenterPosition();
    }
    if (mTarget != 0) {
        return mTarget->GetTargetPosition(kind);
    }
    return atn::constant::VEC3_ZERO;
}

// 0x8011BF94
void CharaAIData::Clear() {
    ClearAction(1);
    mAreaID = 0;
    mActionFlag &= ~ACTION_FLAG_NO_TARGET;
    mBaseAreaID = 0;
    mTargetType = 0;
    mStuckCount = 0;
    mTarget = 0;
    mPrevTarget = 0;
    mTargetGimmick = 0;
    mGuardTarget = 0;
    mTeamAI = 0;
    mSkillPack = 0;
    mBattleMode = 0;
}

// 0x8011C044
void CharaAIData::SetAction(int action) {
    mOldActMode = mActMode;
    mActMode = action;
    mActModeSub = 0;
    mActEndFlg = 0;
    mActFrame = 0;
    mActCount = 0;
    mPointMove.Reset();
}

// 0x8011C074
void CharaAIData::StartAction(CharaTask* chara, int action) {
    SetAction(action);
    if (mActMode == ACT_BATTLE_MOVE || (mActMode == ACT_WAIT && !AIManager::instance_->IsOutOfRecoverCircles(chara))) {
        chara->SetGuard(1);
        chara->SetLookTarget(mTarget);
    } else {
        chara->SetLookTarget(0);
        chara->SetGuard(0);
    }
    if (chara->GetHide()) {
        if (mActMode != ACT_WAIT && mActMode != ACT_FAR_ATTACK && mActMode != ACT_SKILL) {
            int side = chara->FindHideSide();
            if ((side == CharaPointMove::HIDE_SIDE_START || side == CharaPointMove::HIDE_SIDE_END) &&
                chara->HasSwordArms() && rand() % 100 < 50) {
                chara->StartDive(chara->FindHideSide() == CharaPointMove::HIDE_SIDE_START
                                 ? -chara->mHideDirection : chara->mHideDirection);
            }
            chara->EndHide();
        }
        if (!chara->IsHidingAtSide() && mActMode == ACT_FAR_ATTACK) {
            chara->StartHideSide();
        } else if (chara->IsHidingAtSide() && mOldActMode == ACT_FAR_ATTACK && mActMode != ACT_FAR_ATTACK) {
            chara->EndHideSide();
        }
    } else if (!chara->GetCrouch() && mActMode == ACT_FAR_ATTACK) {
        chara->SetCrouch(1);
    } else if (chara->GetCrouch() && mOldActMode == ACT_FAR_ATTACK && mActMode != ACT_FAR_ATTACK &&
               mActMode != ACT_WAIT) {
        chara->SetCrouch(0);
    }
}

// 0x8011C2D4
void CharaAIData::StartWait(CharaTask* chara, int time) {
    StartAction(chara, ACT_WAIT);
    mTime = time;
}

// 0x8011C314
void CharaAIData::StartMoveToMovePoint(CharaTask* chara, int no) {
    StartAction(chara, ACT_MOVE_TO_POINT);
    mPointMove.SetPoint(no, chara->GetPosition(), 0);
    mPointMove.Start();
}

// 0x8011C378
void CharaAIData::StartMoveToHidePoint(CharaTask* chara, int no) {
    StartAction(chara, ACT_MOVE_TO_HIDE);
    if ((mActionFlag & ACTION_FLAG_NEAR_HIDE) == ACTION_FLAG_NEAR_HIDE) {
        mActionFlag &= ~ACTION_FLAG_NEAR_HIDE;
    }
    mPointMove.SetHidePoint(no, chara->GetPosition(), 0);
    mPointMove.Start();
}

// 0x8011C3F4
void CharaAIData::StartMoveToChara(CharaTask* chara, CharaTask* target, float distance) {
    StartAction(chara, ACT_MOVE_TO_CHARA);
    mDistance = distance;
    mPointMove.SetTarget(target, chara->GetPosition(), 0);
    mPointMove.mGoalDistance = distance;
    mPointMove.Start();
}

// 0x8011C46C
void CharaAIData::StartBattleMove(CharaTask* chara, int time) {
    StartAction(chara, ACT_BATTLE_MOVE);
    mTime = time;
}

// 0x8011C4AC
void CharaAIData::StartMeleeAttack(CharaTask* chara) {
    if (chara->IsFriend() && !chara->IsMainChara() && chara->GetStatus()->mTension >= 1.0f &&
        chara->GetStatus()->mSkillPacks[3].mSkillIds[0] > 0) {
        if (mTarget != 0 && mTarget->HasAttacker(chara)) {
            mTarget->RemoveAttacker(chara);
        }
        StartUseSkillPack(chara, 3, mTarget);
        return;
    }
    StartAction(chara, ACT_NEAR_ATTACK);
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 from = chara->GetColliCapsule()->GetEnd();
    atn::Vector3 to = mTarget->GetColliCapsule()->GetEnd();
    if (atn::ColliList::instance_->FindSegmentHitPosition(0, from, to, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mActModeSub = 0;
        mPointMove.SetTarget(mTarget, chara->GetPosition(), 0);
        mPointMove.Start();
    } else {
        mActModeSub = 1;
    }
}

// 0x8011C610
void CharaAIData::StartRangedAttack(CharaTask* chara, int count) {
    StartAction(chara, ACT_FAR_ATTACK);
    mActCount = count;
}

// 0x8011C650
void CharaAIData::StartUseSkillPack(CharaTask* chara, unsigned int no, CharaTask* target) {
    StartAction(chara, ACT_SKILL);
    mActTarget = target;
    if (no < chara->GetStatus()->mSkillPacks.size()) {
        mSkillPack = &chara->GetStatus()->mSkillPacks[no];
    }
}

// 0x8011C6C4
void CharaAIData::StartGuardPoint(CharaTask* chara, int pointId, float distance) {
    StartAction(chara, ACT_GUARD_POINT);
    mWarpPointId = pointId;
    mDistance = distance;
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(pointId) : 0;
    if (point != 0) {
        mDestPosition = point->mPosition;
    } else {
        mDestPosition = chara->GetPosition();
    }
}

// 0x8011C7C0
void CharaAIData::StartGuardChara(CharaTask* chara, CharaTask* target, float distance) {
    StartAction(chara, ACT_GUARD_CHARA);
    mGuardTarget = target;
    mDistance = distance;
    if (target != 0) {
        mDestPosition = target->GetPosition();
    } else {
        mDestPosition = chara->GetPosition();
    }
}

// 0x8011C850
void CharaAIData::StartGuardHealCircle(CharaTask* chara) {
    StartAction(chara, ACT_GUARD_CIRCLE);
    atn::Vector3 position;
    float radius;
    if (AIManager::instance_->FindNearestRecoverCircle(chara, &position, &radius)) {
        mDestPosition = position;
        mDistance = 0.75f * radius;
    } else {
        mActModeSub = -1;
        mActEndFlg = 1;
    }
}

// 0x8011C8E4
void CharaAIData::StartDive(CharaTask* chara) { StartAction(chara, ACT_DIVE); }

// 0x8011C8EC
void CharaAIData::StartWarp(CharaTask* chara, int warpPointId) {
    StartAction(chara, ACT_WARP);
    mWarpPointId = warpPointId;
}

// 0x8011C92C
void CharaAIData::StartMoveToWarpPoint(CharaTask* chara, int warpPointId, float distance) {
    StartAction(chara, ACT_MOVE_TO_WARP_POINT);
    mWarpPointId = warpPointId;
    mDistance = distance;
}

// 0x8011C97C
void CharaAIData::StartTrackChara(CharaTask* chara, CharaTask* target, float distance) {
    StartAction(chara, ACT_CHASE_CHARA);
    mActTarget = target;
    mDistance = distance;
    chara->GetAIData()->mPointMove.SetTarget(target, chara->GetPosition(), 0);
    chara->GetAIData()->mPointMove.mGoalDistance = distance;
    chara->GetAIData()->mPointMove.Start();
}

// 0x8011C9F8
void CharaAIData::StartMoveToHealCircle(CharaTask* chara) { StartAction(chara, ACT_MOVE_TO_CIRCLE); }

// 0x8011CA00
void CharaAIData::StartMoveToBaseArea(CharaTask* chara) { StartAction(chara, ACT_MOVE_TO_BASE_AREA); }

// 0x8011CA08
void CharaAIData::StartGuardStance(CharaTask* chara, CharaTask* target, float distance) {
    StartAction(chara, ACT_GUARD);
    mGuardTarget = target;
    mActTarget = target;
    mDistance = distance;
}

// 0x8011CA5C
void CharaAIData::StartMoveToCharaRot(CharaTask* chara, CharaTask* target, float distance, float rotationY) {
    StartAction(chara, ACT_MOVE_TO_CHARA_ROT);
    mDistance = distance;
    mPointMove.SetTargetAngle(target, chara->GetPosition(), rotationY, 0);
    mPointMove.mGoalDistance = distance;
    mPointMove.Start();
}

// 0x8011CAE4
void CharaAIData::StartReturnToSetPoint(CharaTask* chara, float distance) {
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return;
    }
    const atn::SimpleArray<gs::NpcSetPoint>* points = 0;
    if (chara->IsNpc()) {
        points = &scene->mNpcSetPointList;
    } else if (chara->IsEnemy()) {
        points = &scene->GetEnemySetPointList();
    } else if (chara->IsFriend()) {
        points = &scene->mFriendSetPointList;
    }
    if (points == 0) {
        return;
    }
    const gs::NpcSetPoint* point = 0;
    for (unsigned int i = 0; i < points->size(); i++) {
        if ((*points)[i].mId == chara->GetScriptId()) {
            point = &(*points)[i];
            break;
        }
    }
    if (point != 0) {
        StartAction(chara, ACT_RETURN);
        mDistance = distance;
        mPointMove.SetPosition(point->mPosition, chara->GetPosition(), point->mRotationY, 0);
        mPointMove.mGoalDistance = distance;
        mPointMove.Start();
    }
}

// 0x8011CC30
void CharaAIData::StartMotion(CharaTask* chara, int motion, int loop) {
    StartAction(chara, ACT_MOTION_1);
    mMotionIds[0] = motion;
    mMotionIds[1] = mMotionIds[2] = mMotionIds[3] = -1;
    mLoopMotion = loop;
    mActCount = 1;
}

// 0x8011CCA0
void CharaAIData::StartMotion(CharaTask* chara, int motion0, int motion1, int loop) {
    StartAction(chara, ACT_MOTION_2);
    mMotionIds[0] = motion0;
    mMotionIds[1] = motion1;
    mMotionIds[2] = mMotionIds[3] = -1;
    mLoopMotion = loop;
    mActCount = 2;
}

// 0x8011CD1C
void CharaAIData::StartMotion(CharaTask* chara, int motion0, int motion1, int motion2, int loop) {
    StartAction(chara, ACT_MOTION_3);
    mMotionIds[0] = motion0;
    mMotionIds[1] = motion1;
    mMotionIds[2] = motion2;
    mMotionIds[3] = -1;
    mLoopMotion = loop;
    mActCount = 3;
}

// 0x8011CD84
void PickData::SetState(BattleCharaTask* chara, int state) {
    if (chara != 0 && chara->GetStatus()->CheckCondition(CharaStatus::COND_PARALYSIS)) {
        chara->SetNextAction(BattleCharaTask::NextActionCommand(BattleCharaTask::NextActionCommand::COMMAND_PICK_STATE,
                                                                state));
        return;
    }
    int oldState = mState;
    mState = state;
    mSightFrame = 0;
    mFoundFrame = 0;
    mFlags &= ~FLAG_SLOW_WALK;
    if (chara->IsOnPath()) {
        chara->StopPointMove();
        chara->ClearPathIndex();
    }
    switch (mState) {
        case STATE_NONE:
            chara->SetShowHateLine(1);
            mShownState = mState;
            break;
        case STATE_WATCH:
            if (oldState != STATE_NOTICE) {
                chara->StartLookAround(60);
            }
            mApproachCount = 0;
            break;
        case STATE_NOTICE:
            chara->StartLookAround(60);
            chara->mNoticeMarkTime = 10;
            break;
        case STATE_APPROACH: {
            PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
            if (player != 0) {
                if (mWarpPointId > 0) {
                    chara->MoveToWarpPoint(mWarpPointId, 0);
                } else {
                    float length = (player->GetPosition() - chara->GetPosition()).GetLength();
                    float nearest = 3.0f + (player->GetCollisionRadius() + chara->GetCollisionRadius());
                    float distance;
                    if (chara->GetAIData()->mPick.mSightRadius > 0.0f) {
                        if (mApproachCount < 1) {
                            distance = 0.2f * length > 30.0f ? 0.2f * length : 30.0f;
                        } else {
                            distance = nearest;
                        }
                    } else {
                        if (mApproachCount < 1) {
                            if (length < 60.0f) {
                                distance = 30.0f > nearest ? 30.0f : nearest;
                            } else {
                                distance = 0.4f * length > nearest ? 0.4f * length : nearest;
                            }
                        } else {
                            distance = nearest;
                        }
                    }
                    if (length < 90.0f) {
                        mFlags |= FLAG_SLOW_WALK;
                    }
                    chara->MoveToPosition(player->GetPosition(), CharaPointMove::FLAG_ANY_ROTATION, 0.0f, distance);
                }
                chara->mNoticeMarkTime = 10;
                mApproachCount++;
            } else {
                SetState(chara, STATE_NOTICE);
            }
            break;
        }
        case STATE_LOOK_AROUND:
            chara->StartLookAround(90);
            break;
        case STATE_RETURN: {
            if (chara->HasPath() && chara->CanMovePath()) {
                chara->StartPathMove();
                mState = STATE_WATCH;
                mApproachCount = 0;
                break;
            }
            GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
            if (scene != 0) {
                for (unsigned int i = 0; i < scene->mEnemySetPointList.size(); i++) {
                    const gs::NpcSetPoint& point = scene->mEnemySetPointList[i];
                    if (point.mId == chara->GetScriptId()) {
                        chara->MoveToPosition(point.mPosition, 0, point.mRotationY, -1.0f);
                        mFlags |= FLAG_SLOW_WALK;
                        break;
                    }
                }
            }
            break;
        }
        case STATE_FOUND:
            chara->StopPointMove();
            if (chara->GetStatus()->CheckCondition(CharaStatus::COND_SLEEP)) {
                chara->ResetControl(0, 0, 0);
                chara->StartRestoreSleep();
            } else if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_STONE)) {
                chara->ResetControl(0, 0, 0);
            }
            chara->SetShowHateLine(1);
            if ((GetFlags() & FLAG_SAFE) == FLAG_SAFE) {
                mFlags |= FLAG_FOUND_SAFE;
            } else {
                mFlags &= ~FLAG_FOUND_SAFE;
            }
            if ((mFlags & FLAG_FOUND_SAFE) != FLAG_FOUND_SAFE) {
                chara->mNoticeMarkTime = 10;
            }
            break;
    }
}

// 0x8011D1FC
bool PickData::HasState() const { return mState >= STATE_FOUND; }

// 0x8011D21C
bool PickData::IsNotSearching() const { return !HasState() || mState == STATE_FOUND; }
