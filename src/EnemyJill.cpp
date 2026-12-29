#include "EnemyJill.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "GameMessageWindow.h"
#include "GameTextMessageWindow.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "chr/ControlAttack.h"
#include "chr/ControlBase.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

EnemyJill::EnemyJill(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mUnk14B8(0),
      mActionTimer(0),
      mCameraActive(0),
      mNormalAttack(0),
      mGuardCounter(0),
      mHighJumpAttack(0),
      mSonicBoom(0),
      mEventDamageSkill(0),
      mEventPlayIndex(-1),
      mLastEventStarted(0),
      mWaitFrame(40),
      mAttackChanceFrame(9.0f),
      mAttackBonusRate(0.3f),
      mGuardBonusRate(0.0f),
      mGuardDown(0),
      mGuardDownTimer(0),
      mCatchNext(0),
      mUnk159C(0),
      mAttackWaitTimer(0),
      mUnk15A4(0),
      mLastAttackMode(ACTION_MODE_DEFAULT),
      mStopTalking(0),
      mDebugDisp(0),
      mDebugLog(0),
      mAttackTest(0),
      mCurrentColMat(0),
      mDamagedCount(0),
      mSwapAttackNext(0),
      mStartWithHighJump(1) {
    mBoss = 1;
    mParamFile.LoadRequest("database/chara/special/db_enemy_jill.csv");
    atn::MindowsFolder* folder = mMindows.CreateFolder("EnemyJill");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddBool("DebugLog", &mDebugLog, 0, 0);
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 1000000, 1, 0, 0);
    folder->AddFloat("AttackChanceFrame", &mAttackChanceFrame, 0.0f, 100000.0f, 1.0f, 0, 0);
    folder->AddFloat("AttackBonusRate", &mAttackBonusRate, 0.0f, 100000.0f, 1.0f, 0, 0);
    folder->AddInt("AttackTest", &mAttackTest, -1, 100, 1, 0, 0);
    folder->AddFloat("GuardBonusRate", &mGuardBonusRate, 0.0f, 100000.0f, 1.0f, 0, 0);
    folder->AddBool("StopTalking", &mStopTalking, 0, 0);
    folder->AddInt("ActionMode", &mActionMode, 0, 100000, 1, 0, 0);
    folder->AddVector3("Pos", &mPosition, -1000.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddInt("EventPlayIndex", &mEventPlayIndex, 0, 100, 1, 0, 0);
    folder->AddFloat("HP", &mStatus.mHP, 0.0f, 100000.0f, 1.0f, 0, 0);
    mVoiceQueue.clear();
    mRecentVoices.clear();
    mVoice.clear();
    mEv114Efp.LoadRequest("ef_ev114.efp");
    mEv107a01Eff.LoadRequest("/effect/ef_ev107a_01.eff");
}

bool EnemyJill::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mEv114Efp.IsLoading() && !mEv107a01Eff.IsLoading()) {
        mActionMode = ACTION_MODE_DEFAULT;
        mColMat[0] = atn::RenderConfig::Order()->GetColorMatrix();
        mCurrentColMat = &mColMat[0];
        ReadParameter();
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
        return true;
    }
    return false;
}

void EnemyJill::ReadParameter() {
    atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '\0') {
            continue;
        }
        if (strcmp(cell, "NormalAttack") == 0) {
            mNormalAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "GuardCounter") == 0) {
            mGuardCounter = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "SonicBoom") == 0) {
            mSonicBoom = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "HighJumpAttack") == 0) {
            mHighJumpAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "ChaosAttackSkill") == 0) {
            mChaosAttackSkill = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "AbsorbHPSkill") == 0) {
            mAbsorbHPSkill = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "EventDamageSkillID") == 0) {
            mEventDamageSkill = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackChanceFrame") == 0) {
            mAttackChanceFrame = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "AttackBonusRate") == 0) {
            mAttackBonusRate = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "GuardBonusRate") == 0) {
            mGuardBonusRate = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "Event") == 0) {
            EventParam event;
            event.mStartFlag = atoi(csv.GetNextCell());
            event.mResultFlag = atoi(csv.GetNextCell());
            event.mHpRate = atn::atof(csv.GetNextCell());
            event.mColMatIndex = atoi(csv.GetNextCell());
            mEvent.push_back(event);
        } else if (strcmp(cell, "Voice") == 0) {
            if (mVoice.size() < 5) {
                Event::String voice(csv.GetNextCell());
                mVoice.push_back(voice);
            }
        } else if (strcmp(cell, "ColMat") == 0) {
            int index = atoi(csv.GetNextCell());
            if (index < 4) {
                mColMat[index].mEnabled = 1;
                mColMat[index].mRow[0].x = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[0].y = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[0].z = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[1].x = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[1].y = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[1].z = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[2].x = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[2].y = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[2].z = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[3].x = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[3].y = atn::atof(csv.GetNextCell());
                mColMat[index].mRow[3].z = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

inline void EnemyJill::EndCamera(GameCamera* camera) {
    if (mCameraActive) {
        camera->SetTargetChara(0);
        camera->GetActionParamChange()->End();
        camera->StopAttention(0);
        mCameraActive = 0;
    }
}

void EnemyJill::Execute() {
    if (mLastEventStarted == 0) {
        if (mCtrlMode == CONTROL_MODE_AI) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        if (mGuardDown) {
            mGuardDownTimer--;
            if (mGuardDownTimer < 0) {
                mGuardDown = 0;
                mGuardDownTimer = 0;
            }
        } else {
            mGuardDownTimer = 0;
        }
        if (mAIData.mBattleMode != 0) {
            mActionTimer++;
            mAttackWaitTimer++;
            PlayNextVoice();
            if (mAIData.mTarget == 0) {
                mAIData.mTarget = PlayerManager::Order()->GetLeader();
            }
            if (IsTargetDefeated()) {
                StartTargetDefeated();
            }
            if (mEventPlayIndex >= 0) {
                const EventParam& event = mEvent[mEventPlayIndex];
                if (GameTask::Order()->GetLocalFlag(event.mStartFlag) != 1) {
                    if (GameTask::Order()->GetLocalFlag(event.mResultFlag) == 1) {
                        mColMatIndex = event.mColMatIndex;
                        StartColorChange();
                        mCatchNext = 1;
                    } else {
                        mStatus.mHP = mStatus.mBaseParam.mMaxHP * (0.05f + event.mHpRate);
                        if (mEventDamageSkill != 0) {
                            BattleTask::Order()->Explode(
                                this, mEventDamageSkill, BattleTask::Order()->GetHitId(),
                                mAIData.mTarget->GetPosition() + mAIData.mTarget->GetDirection(), GetRotation(), 0.0f,
                                0, 30, -1, -1, 1.0f);
                        }
                    }
                    mEventPlayIndex = -1;
                }
            }
            if (mActionMode != ACTION_MODE_HIGH_JUMP_ATTACK) {
                GameCamera* camera = &GameTask::Order()->GetCamera();
                if (mCameraActive) {
                    camera->SetTargetChara(0);
                    camera->GetActionParamChange()->End();
                    camera->StopAttention(0);
                    mCameraActive = 0;
                }
            }
            switch (mActionMode) {
                case ACTION_MODE_APPROACH:
                    UpdateApproach();
                    break;
                case ACTION_MODE_NORMAL_ATTACK:
                    UpdateAttack();
                    break;
                case ACTION_MODE_HIGH_JUMP_ATTACK:
                    UpdateHighJumpAttack();
                    break;
                case ACTION_MODE_MOVE_AWAY:
                    UpdateMoveAway();
                    break;
                case ACTION_MODE_SPECIAL_ATTACK:
                    UpdateSpecialAttack();
                    break;
                case ACTION_MODE_TARGET_DEFEATED:
                    UpdateTargetDefeated();
                    break;
                case ACTION_MODE_CATCH:
                    UpdateCatch();
                    break;
                case ACTION_MODE_ABSORB:
                    UpdateAbsorb();
                    break;
                case ACTION_MODE_ABSORB_END:
                    UpdateAbsorbEnd();
                    break;
                case ACTION_MODE_COLOR_CHANGE:
                    UpdateColorChange();
                    break;
                default:
                    UpdateWait();
                    SelectAction();
                    break;
            }
        }
        ControlAction();
        UpdateStatus();
        Update();
        if (IsEventAttack()) {
            StartNextEvent();
        }
        if (mDebugLog && atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'C')) {
            StartSpecialAttack();
        }
    }
}

void EnemyJill::Draw() {
    EnemyTask::Draw();
}

int EnemyJill::GetOverrideAttackBonus(int kind, const CharaTask* target) const {
    int result = ATTACK_BONUS_NONE;
    switch (kind) {
        case 0:
            if (RANDOM_RATE() < mAttackBonusRate) {
                result = ATTACK_BONUS_MULTI;
            }
            break;
        case 1:
            if (RANDOM_RATE() < mGuardBonusRate) {
                result = ATTACK_BONUS_GUARD_COUNTER;
            }
            break;
    }
    return result;
}

inline void EnemyJill::SetAction(int mode) {
    mUnk14B8 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mRestHitNum = 1;
    mHitCount = 0;
    if (mActionMode != ACTION_MODE_DEFAULT && mActionMode != ACTION_MODE_APPROACH &&
        mActionMode != ACTION_MODE_TARGET_DEFEATED) {
        mLastAttackMode = mActionMode;
    }
    mActionMode = mode;
}

void EnemyJill::Damaged(AttackInfo& info, int unused) {
    switch (mActionMode) {
        case ACTION_MODE_NO_FORCE:
        case ACTION_MODE_CATCH:
        case ACTION_MODE_COLOR_CHANGE:
            info.mForce *= 0.0f;
            break;
        case ACTION_MODE_SPECIAL_ATTACK:
            if (mModel.GetMotionFrame(0) < 10.0f) {
                info.mForce *= 0.0f;
            }
            break;
    }
    EnemyTask::Damaged(info, unused);
    mGuardDown = 0;
    mDamagedCount++;
    if (mCtrlMode == CONTROL_MODE_PROGRAM &&
        (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_GUARD)) {
        StartDefaultAction();
    }
}

void EnemyJill::SetDead() {
    mStatus.ClearCondition(CharaStatus::COND_DEAD);
}

void EnemyJill::SelectAction() {
    if (mCtrlMode == CONTROL_MODE_ACTION) {
        if (mAIData.mTarget != 0) {
            if (mStartWithHighJump) {
                if (mAttackWaitTimer >= mWaitFrame) {
                    StartHighJump();
                    mStartWithHighJump = 0;
                }
            } else if (!StartAttackByDistance()) {
                SetAction(ACTION_MODE_APPROACH);
                MoveToChara(mAIData.mTarget, 30.0f, 0);
            }
        } else {
            StartDefaultAction();
        }
    }
}

bool EnemyJill::StartAttackByDistance() {
    float distance = (mAIData.mTarget->GetPosition() - mPosition).GetLength();
    if (distance < 30.0f) {
        if (mAttackWaitTimer >= mWaitFrame) {
            if (mCatchNext) {
                mCatchNext = 0;
                StartCatch();
            } else if (rand() % 4 == 0) {
                StartSpecialAttack();
            } else {
                StartAttackAction();
            }
        } else {
            if (mActionMode != ACTION_MODE_DEFAULT) {
                StartDefaultAction();
            }
            return true;
        }
    } else if (distance > 80.0f && IsTargetFar() && mLastAttackMode != ACTION_MODE_HIGH_JUMP_ATTACK) {
        StartHighJump();
    }
    return mActionMode != ACTION_MODE_DEFAULT;
}

bool EnemyJill::IsTargetFar() {
    if (mAIData.mTarget == 0) {
        return false;
    }
    bool result = false;
    atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
    if (difference.GetLength() > 45.0f) {
        atn::Vector3 start = mPosition;
        atn::Vector3 end = mAIData.mTarget->GetPosition();
        start.y += 10.0f;
        end.y += 10.0f;
        if (!IsWall(start, end)) {
            result = true;
        }
    }
    return result;
}

bool EnemyJill::FindMovePosition() {
    if (mAIData.mTarget == 0) {
        return false;
    }
    bool result = false;
    atn::ColliResult entry;
    float angle = RANDOM_RATE() * (2 * (float)M_PI) + -(float)M_PI;
    atn::Vector3 toTarget = mAIData.mTarget->GetPosition() - mPosition;
    if (toTarget.GetSquareLength() < 0.0001f) {
        toTarget.x = 0.0f;
        toTarget.y = 0.0f;
        toTarget.z = 1.0f;
    } else {
        toTarget.Normalize();
    }
    for (unsigned int i = 0; i < 8; i++) {
        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
        direction.Transform(atn::RotMatrix('y', (float)M_PI / 4 * i + angle));
        if (direction.Dot(toTarget) > 0.8660254f) {
            continue;
        }
        atn::Vector3 start = mPosition;
        atn::Vector3 end = mPosition + direction * 50.0f;
        start.y += 10.0f;
        end.y += 10.0f;
        if (!atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                           GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            mBackStepPosition = end;
            mBackStepPosition.y -= 10.0f;
            result = true;
            break;
        }
    }
    return result;
}

// Angle between two angles, the short way round.
float EnemyJill::LerpAngle(float from, float to, float rate) {
    float difference = to - from;
    if (difference > (float)M_PI) {
        return rate * (difference - 2 * (float)M_PI) + from;
    } else if (difference < -(float)M_PI) {
        return rate * (2 * (float)M_PI + difference) + from;
    }
    return rate * difference + from;
}

void EnemyJill::TurnToTarget(float rate) {
    if (mAIData.mTarget == 0) {
        return;
    }
    atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
    if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
        direction.Normalize();
    }
    float target = atn::GetRotationFromDirection(direction).y;
    float angle = LerpAngle(mRotation.y, target, rate);
    // The game computes this and does not use it. That it is in degrees follows from the constant order.
    float step = atn::RadToDeg(atn::NormalizeAngle(angle - mRotation.y));
    mRotation.y = angle;
    // BUG: the result is not stored, so the angle is not normalized.
    atn::NormalizeAngle(mRotation.y);
}

bool EnemyJill::IsTargetDefeated() {
    float distance = (mAIData.mTarget->GetPosition() - mPosition).GetLength();
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        return false;
    }
    if (mAIData.mTarget != 0 && mAIData.mTarget->IsDead()) {
        return true;
    }
    return false;
}

void EnemyJill::PlayNextVoice() {
    if (mVoiceQueue.empty()) {
        SelectNextVoice();
    }
    bool play = true;
    if (mStopTalking) {
        play = false;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_PLAY) {
        play = false;
    }
    if (GameUI::instance_ != 0) {
        if (GameUI::instance_->GetMessageWindow() != 0 && !GameUI::instance_->GetMessageWindow()->IsClosed()) {
            play = false;
        }
        if (GameUI::instance_->GetTextMessageWindow() != 0 && GameUI::instance_->GetTextMessageWindow()->mState != 0) {
            play = false;
        }
    }
    if (play && (mVoiceHandle.GetCore() == 0 || !mVoiceHandle.IsAttachedSound())) {
        mVoiceHandle = GameVoice::instance_->PlayCharaVoice(this, mVoice[mVoiceQueue[0]].c_str(), 0, 1, 0, 1.0f);
        mVoiceQueue.pop_front();
    }
}

inline void EnemyJill::AddVoice(int voice) {
    mVoiceQueue.push_back(voice);
    if (mRecentVoices.full()) {
        mRecentVoices.pop_front();
    }
    mRecentVoices.push_back(voice);
}

void EnemyJill::SelectNextVoice() {
    float rates[5];
    for (int i = 0; i < 5; i++) {
        rates[i] = 1.0f;
    }
    if (mRecentVoices.empty()) {
        for (int i = 0; i < 5; i++) {
            rates[i] *= 0.2f;
        }
    } else {
        float scale = 0.7f;
        for (int i = 0; i < mRecentVoices.size(); i++) {
            rates[mRecentVoices[i]] *= scale;
            scale *= 0.8f;
        }
        rates[mRecentVoices.back()] *= 0.001f;
    }
    int i;
    for (i = 0; i < 5; i++) {
        if (RANDOM_RATE() < rates[i]) {
            AddVoice(i);
            break;
        }
    }
    if (i == 5) {
        int best = 0;
        for (int j = 0; j < 5; j++) {
            if (j != best && rates[j] > rates[best]) {
                best = j;
            }
        }
        AddVoice(best);
    }
}

bool EnemyJill::IsEventAttack() {
    if (mEventPlayIndex >= 0) {
        return false;
    }
    if (mAIData.mTarget == 0) {
        return false;
    }
    if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM || !mAIData.mTarget->IsAttackingFrame()) {
        return false;
    }
    if (mAIData.mTarget->GetSkill() == 0) {
        return false;
    }
    float rate = mStatus.mHP / mStatus.GetMaxHP();
    for (int i = mEvent.size() - 1; i >= 0; i--) {
        if (GameTask::instance_->GetLocalFlag(mEvent[i].mStartFlag) == 0 && rate <= mEvent[i].mHpRate) {
            return true;
        }
    }
    return false;
}

void EnemyJill::StartNextEvent() {
    for (unsigned int i = 0; i < mEvent.size(); i++) {
        const EventParam& event = mEvent[i];
        if (GameTask::instance_->GetLocalFlag(event.mStartFlag) == 0) {
            GameTask::instance_->SetLocalFlag(event.mStartFlag, 1);
            mEventPlayIndex = i;
            mVoiceHandle.Stop(20, 0);
            mVoiceQueue.clear();
            if (mEventPlayIndex + 1 == mEvent.size()) {
                mLastEventStarted = 1;
            }
            break;
        }
    }
}

void EnemyJill::UpdateWait() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
                SetAction(ACTION_MODE_NORMAL_ATTACK);
                mIsMultiAttack = 0;
                mIsAttackNext = 0;
                mIsGuardCounter = 1;
                SetSkill(mGuardCounter);
                static_cast<chr::ControlGuardCounter*>(mControl.get())->SetGuarded(1);
            } else if (mCtrlModeSub == CTRL_SUB_ONE_MOTION) {
                mActionTimer = 0;
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            SetControlMode(CONTROL_MODE_ACTION);
            break;
        default:
            if (mGuardDown == 0) {
                mGuard = 1;
            }
            mLookTarget = mAIData.mTarget;
            SetControlMode(CONTROL_MODE_ACTION);
            if (mDamagedCount > 5 && !mStatus.CheckCondition(CharaStatus::COND_STOP)) {
                if (rand() % 3 < 2 && FindMovePosition()) {
                    mAttackWaitTimer = 0;
                    SetAction(ACTION_MODE_MOVE_AWAY);
                    mGuard = 0;
                    StartBackStep(mBackStepPosition, 0);
                } else {
                    mAttackWaitTimer = mAttackWaitTimer > mWaitFrame + 1 ? mAttackWaitTimer : mWaitFrame + 1;
                    mSwapAttackNext = 1;
                }
                mDamagedCount = 0;
            }
            break;
    }
}

void EnemyJill::UpdateApproach() {
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        if (mAIData.mTarget->IsDead()) {
            StartDefaultAction();
        }
        if (mPointMove.IsStopped() != 0) {
            if (!StartAttackByDistance()) {
                StartDefaultAction();
            }
        } else if (mActionTimer > 120) {
            StartDefaultAction();
        }
    } else {
        StartDefaultAction();
    }
}

// An attack has hit. If the player guards, this enemy does not guard for 30 frames.
inline void EnemyJill::SetGuardDown() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (player != 0 && player->GetGuard()) {
        mGuardDown = 1;
        mGuardDownTimer = 30;
    } else {
        mGuardDown = 0;
    }
}

inline void EnemyJill::StartNormalAttack() {
    TurnToTarget(1.0f);
    int bonus = GetAttackBonus(0, this, mAIData.mTarget);
    if (mSwapAttackNext && mAIData.mTarget->CanSwap(this)) {
        bonus = ATTACK_BONUS_SWAP;
    }
    mSwapAttackNext = 0;
    if (bonus == ATTACK_BONUS_MULTI) {
        StartMultiAttack(mNormalAttack, mAIData.mTarget->GetPosition(), 3.0f);
    } else if (bonus == ATTACK_BONUS_SWAP) {
        StartSwapAttack(mNormalAttack, mAIData.mTarget);
    } else {
        StartAttackTo(mNormalAttack, mAIData.mTarget->GetPosition(), 0, 3.0f, 0, 0, 0);
    }
}

void EnemyJill::UpdateAttack() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (!IsAttackEnd()) {
                if ((mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_MULTI_ATTACK) &&
                    mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 6.0001f) {
                    mModel.SetMotionSpeed(0, 6.0f / (6.0f + mAttackChanceFrame));
                }
                if (BattleTask::instance_ != 0 && IsHitFrame()) {
                    if (mControl && mControl->GetHitIndex() > mHitCount) {
                        mHitCount = mControl->GetHitIndex();
                        mRestHitNum = 1;
                        mHitId = BattleTask::instance_->GetHitId();
                    }
                    if (mRestHitNum != 0) {
                        CalcBaseMatrix();
                        int hit = BattleTask::instance_->Attack(0, 0, this, mSkill, mHitId, 0.0f, 30, mRestHitNum);
                        if (hit != 0) {
                            SetGuardDown();
                        }
                        if (mRestHitNum > 0) {
                            mRestHitNum -= hit;
                        }
                    }
                }
            } else {
                if (mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_MULTI_ATTACK ||
                    mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
                    SetControlMode(CONTROL_MODE_ACTION);
                }
                StartDefaultAction();
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            if (mAIData.mTarget->IsDead()) {
                StartDefaultAction();
            }
            if (mPointMove.IsStopped() != 0) {
                StartNormalAttack();
            } else {
                atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
                if (difference.GetLength() < 25.0f) {
                    StartNormalAttack();
                } else if (mActionTimer > 120) {
                    StartDefaultAction();
                }
            }
            break;
        default:
            StartDefaultAction();
            break;
    }
}

void EnemyJill::UpdateHighJumpAttack() {
    GameTask* game = GameTask::instance_;
    GameCamera* camera = &game->GetCamera();
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (mCtrlModeSub == CTRL_SUB_CHARGE) {
                break;
            }
            if (mCtrlModeSub == CTRL_SUB_CHARGE_ATTACK) {
                atn::Vector3 position = mPosition;
                position.y += 15.0f;
                if (!mCameraActive) {
                    GameCamera::Param param = camera->GetDefaultParam();
                    param.mPitch = -0.43633232f;
                    param.mAngleOfView = 0.7853982f;
                    param.mLength = 15.0f;
                    param.mOffsetY = 8.0f;
                    camera->SetTargetChara(this);
                    camera->StartParamChange(param, 0.05f);
                    atn::Vector3 attention = mPosition;
                    attention.y += 25.0f;
                    camera->StartAttention(attention);
                    mCameraActive = 1;
                } else {
                    camera->SetTargetChara(this);
                    camera->GetAttention().mPosition = position;
                }
            } else {
                EndCamera(camera);
                StartDefaultAction();
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            break;
        default:
            StartDefaultAction();
            break;
    }
}

void EnemyJill::UpdateMoveAway() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (mCtrlModeSub != CTRL_SUB_DIVE) {
                StartDefaultAction();
                mActionTimer = mWaitFrame / 2;
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            break;
        default:
            if (rand() % 3 > 0 && IsTargetFar()) {
                StartHighJump();
            } else {
                StartDefaultAction();
                mActionTimer = mWaitFrame / 2;
            }
            break;
    }
}

void EnemyJill::UpdateSpecialAttack() {
    atn::Vector3 move(0.0f, 0.0f, 5.0f / mModel.GetMotionEndFrame(0));
    move.Transform(atn::EulerMatrix(mRotation));
    mPosition += move;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_DAMAGE) {
            StartDefaultAction();
            return;
        }
        if (mModel.GetMotionFrame(0) >= 15.0f && mModel.GetMotionFrame(0) <= 20.0f) {
            BattleTask::instance_->Attack(0, 0, this, mChaosAttackSkill, mHitId, 0.0f, 10, mRestHitNum);
        } else if (mModel.GetMotionFrame(0) >= 27.0f && mModel.GetMotionFrame(0) <= 32.0f) {
            BattleTask::instance_->Attack(0, 0, this, mChaosAttackSkill, mHitId, 0.0f, 10, mRestHitNum);
        } else if (mModel.GetMotionFrame(0) >= 46.0f && mModel.GetMotionFrame(0) <= 51.0f) {
            if (BattleTask::instance_->Attack(0, 0, this, mNormalAttack, mHitId, 0.0f, 10, mRestHitNum)) {
                SetGuardDown();
            }
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartDefaultAction();
        }
    } else {
        StartDefaultAction();
    }
}

void EnemyJill::UpdateTargetDefeated() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        StartDefaultAction();
    }
}

void EnemyJill::UpdateColorChange() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mModel.GetMotionFrame(0) >= 10.0f) {
            atn::RenderConfig::ColorMatrix param = atn::RenderConfig::Order()->GetColorMatrix();
            param.mRow[0] = atn::Lerp(param.mRow[0], mColMat[mColMatIndex].mRow[0], 0.1f);
            param.mRow[1] = atn::Lerp(param.mRow[1], mColMat[mColMatIndex].mRow[1], 0.1f);
            param.mRow[2] = atn::Lerp(param.mRow[2], mColMat[mColMatIndex].mRow[2], 0.1f);
            param.mRow[3] = atn::Lerp(param.mRow[3], mColMat[mColMatIndex].mRow[3], 0.1f);
            atn::RenderConfig::Order()->SetColorMatrix(param);
        }
    } else {
        atn::EffectManager::instance_->GroupClear(this, 1000, 1);
        StartDefaultAction();
    }
}

inline void EnemyJill::StartAbsorb() {
    SetAction(ACTION_MODE_ABSORB);
    mGuard = 0;
    StartOneMotion(MOTION_ID::CH_SK02B, 1, 0, -1.0f, -1.0f);
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mEv114Efp, &mModel, 1.0f);
}

inline void EnemyJill::EndAbsorb() {
    SetAction(ACTION_MODE_ABSORB_END);
    mGuard = 0;
    StartOneMotion(MOTION_ID::CH_SK02C, 0, 0, -1.0f, -1.0f);
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
}

void EnemyJill::UpdateCatch() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub != CTRL_SUB_ONE_MOTION) {
            if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
                mAIData.mTarget->GetCtrlModeSub() != CTRL_SUB_ABSORBED_HP) {
                StartDefaultAction();
            } else {
                StartAbsorb();
            }
        } else if (fabsf(mModel.GetMotionFrame(0) - 20.0f) < FLT_EPSILON) {
            atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
            atn::Vector3 rotation = atn::GetRotationFromDirection(difference.GetNormalize());
            float angle = atn::NormalizeDegree(atn::RadToDeg(rotation.y - mRotation.y));
            float distance = difference.GetLength();
            if (-25.0f < angle && angle < 25.0f && distance < 40.0f) {
                mAIData.mTarget->StartAbsorbedHP(this, mAbsorbHPSkill);
            }
        }
    } else if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
               mAIData.mTarget->GetCtrlModeSub() != CTRL_SUB_ABSORBED_HP) {
        StartDefaultAction();
    } else {
        StartAbsorb();
    }
}

void EnemyJill::UpdateAbsorb() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
            mAIData.mTarget->GetCtrlModeSub() != CTRL_SUB_ABSORBED_HP) {
            EndAbsorb();
        }
    } else {
        EndAbsorb();
    }
}

void EnemyJill::UpdateAbsorbEnd() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub != CTRL_SUB_ONE_MOTION) {
            StartDefaultAction();
        }
    } else {
        StartDefaultAction();
    }
}

void EnemyJill::StartDefaultAction() {
    if (mActionMode != ACTION_MODE_DEFAULT && mActionMode != ACTION_MODE_APPROACH) {
        mAttackWaitTimer = 0;
    }
    SetAction(ACTION_MODE_DEFAULT);
}

void EnemyJill::StartAttackAction() {
    SetAction(ACTION_MODE_NORMAL_ATTACK);
    if ((mAIData.mTarget->GetPosition() - mPosition).GetLength() < 25.0f) {
        mGuard = 0;
        StartNormalAttack();
    } else {
        MoveToChara(mAIData.mTarget, 30.0f, 0);
    }
}

void EnemyJill::StartHighJump() {
    SetAction(ACTION_MODE_HIGH_JUMP_ATTACK);
    mGuard = 0;
    StartCharge(mHighJumpAttack, 0, 0);
}

void EnemyJill::StartSpecialAttack() {
    TurnToTarget(1.0f);
    SetAction(ACTION_MODE_SPECIAL_ATTACK);
    mGuard = 0;
    StartOneMotion(MOTION_ID::CH_SK03A, 0, 0, -1.0f, -1.0f);
}

void EnemyJill::StartTargetDefeated() {
    SetAction(ACTION_MODE_TARGET_DEFEATED);
    mGuard = 0;
    StartOneMotion(MOTION_ID::CH_SK01B, 0, 0, -1.0f, -1.0f);
    mModel.SetMotionSpeed(0, 0.9f);
}

void EnemyJill::StartCatch() {
    TurnToTarget(1.0f);
    SetAction(ACTION_MODE_CATCH);
    mGuard = 0;
    StartOneMotion(MOTION_ID::CH_SK02A, 0, 0, -1.0f, -1.0f);
}

void EnemyJill::StartColorChange() {
    SetAction(ACTION_MODE_COLOR_CHANGE);
    mGuard = 0;
    StartOneMotion(MOTION_ID::CH_SK01B, 0, 0, -1.0f, -1.0f);
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mEv114Efp, &mModel, 1.0f);
}

