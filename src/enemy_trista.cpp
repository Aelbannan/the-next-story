#include "EnemyTrista.h"

#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlAttack.h"
#include "chr/ControlBase.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static const char* const sShinganSounds[] = {"SE_BTCOM_026", "SE_BTCOM_040"};
static const char* const sShinganEfp = "/effect/ef_sp007a.efp";
static const char* const sShinganLoopEfp = "/effect/ef_sp007d.efp";
static const char* const sShinganEndEfp = "/effect/ef_sp007e.efp";

namespace {

// Prepares for a time in which nothing hits the owner.
// The name is in the RTTI at 0x80789B80, those of the members are descriptive.
class ControlShingan : public chr::ControlBase {
public:
    ControlShingan(CharaTask* owner, int time);
    virtual int Execute();

private:
    float mTimer;  // +0x08, frames until the end of the motion
    int mTime;     // +0x0C, time for SetShinganActive
};

}  // namespace

inline void EnemyTrista::PlayEfpOnModel(const atn::EfpFile& efp) {
    atn::EffectManager::instance_->PlayEfp(efp, &mModel, 1.0f);
}

namespace {

ControlShingan::ControlShingan(CharaTask* owner, int time) : chr::ControlBase(owner), mTime(time) {
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_ATTRACT_HATE);
    atn::Model* model = mOwner->GetModel();
    mOwner->ClearAiAction(0, 1, 1, 1);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SKS01A, 0.0f, 0, 0, 0.1f, 1);
    mTimer = model->GetMotionEndFrame(0);
    mOwner->StopMove();
    atn::SE::Play(sShinganSounds[0], mOwner->GetPosition(), 1.0f, 0, -1);
    EnemyTrista* trista = static_cast<EnemyTrista*>(mOwner);
    atn::eff::nbEffGroup(0, 0);
    trista->PlayEfpOnModel(trista->mShinganEfp);
}

int ControlShingan::Execute() {
    int result = 0;
    mTimer -= atn::RenderConfig::instance_->GetFrameStep();
    if (mTimer <= 0.0f) {
        atn::SE::Play(sShinganSounds[1], mOwner->GetPosition(), 1.0f, 0, -1);
        static_cast<EnemyTrista*>(mOwner)->SetShinganActive(1, mTime);
        result = 1;
    }
    return result;
}

}  // namespace

EnemyTrista::EnemyTrista(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mActionTimer(0),
      mDiveNext(0),
      mUseShingan(0),
      mCurrentEventIndex(-1),
      mLastEventIndex(-1),
      mCameraActive(0),
      mShinganBroken(0),
      mShinganActive(0),
      mShinganTimer(0.0f),
      mNormalAttack(0),
      mGuardCounter(0),
      mHighJumpAttack(0),
      mEventDamageSkill(0),
      mWaitFrame(120),
      mDamageSubtractWait(30),
      mAttackChanceFrame(9.0f),
      mChaseCancelFrame(300) {
    mBoss = 1;
    mParamFile.LoadRequest("database/chara/special/db_enemy_trista.csv");
    atn::MindowsFolder* folder = mMindows.CreateFolder("EnemyTrista");
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 1000000, 1, 0, 0);
    folder->AddInt("DamageSubtractWait", &mDamageSubtractWait, 0, 1000000, 1, 0, 0);
    folder->AddFloat("AttackChanceFrame", &mAttackChanceFrame, 0.0f, 100000.0f, 1.0f, 0, 0);
    folder->AddInt("ChaseCancelFrame", &mChaseCancelFrame, 0, 1000000, 1, 0, 0);
    mShinganEfp.LoadRequest(sShinganEfp);
    mShinganLoopEfp.LoadRequest(sShinganLoopEfp);
    mShinganEndEfp.LoadRequest(sShinganEndEfp);
    mAvoidSkills.push_back(db::GetSkill(db::SKILL_ID_MELEE));
}

bool EnemyTrista::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mParamFile.IsLoading()) {
        result = false;
    }
    if (mShinganEfp.IsLoading()) {
        result = false;
    }
    if (mShinganLoopEfp.IsLoading()) {
        result = false;
    }
    if (mShinganEndEfp.IsLoading()) {
        result = false;
    }
    if (result) {
        mActionMode = ACTION_MODE_WAIT;
        ReadParameter();
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        return true;
    }
    return false;
}

void EnemyTrista::ReadParameter() {
    atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '\0') {
            continue;
        }
        if (strcmp(cell, "NormalAttackID") == 0) {
            mNormalAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "GuardCounterID") == 0) {
            mGuardCounter = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "HighJumpAttackID") == 0) {
            mHighJumpAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "EventDamageSkillID") == 0) {
            mEventDamageSkill = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackChanceFrame") == 0) {
            mAttackChanceFrame = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "DamageSubtractWait") == 0) {
            mDamageSubtractWait = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ChaseCancelFrame") == 0) {
            mChaseCancelFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "Event") == 0) {
            EventParam event;
            event.mStartFlag = atoi(csv.GetNextCell());
            event.mResultFlag = atoi(csv.GetNextCell());
            event.mHpRate = atn::atof(csv.GetNextCell());
            mEvent.push_back(event);
        }
    } while (csv.NextLine());
}

inline void EnemyTrista::SetAction(int mode, int timer) {
    mActionMode = mode;
    mActionTimer = timer;
}

inline void EnemyTrista::EndCamera(GameCamera* camera) {
    if (mCameraActive) {
        camera->SetTargetChara(0);
        camera->GetActionParamChange()->End();
        camera->StopAttention(0);
        mCameraActive = 0;
    }
}

inline void EnemyTrista::StartEvent() {
    for (unsigned int i = 0; i < mEvent.size(); i++) {
        const EventParam& event = mEvent[i];
        if (GameTask::instance_->GetLocalFlag(event.mStartFlag) == 0) {
            GameTask::instance_->SetLocalFlag(event.mStartFlag, 1);
            mCurrentEventIndex = i;
            break;
        }
    }
}

void EnemyTrista::Execute() {
    if (mCtrlMode == CONTROL_MODE_AI) {
        SetControlMode(CONTROL_MODE_ACTION);
    }
    if (mAIData.mBattleMode != 0) {
        mActionTimer++;
        if (mAIData.mTarget == 0) {
            mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
        }
        if (mCurrentEventIndex >= 0) {
            const EventParam& event = mEvent[mCurrentEventIndex];
          if (GameTask::instance_->GetLocalFlag(event.mStartFlag) != 1) {
            if (GameTask::instance_->GetLocalFlag(event.mResultFlag) == 0) {
                mLastEventIndex = mCurrentEventIndex;
                if (mLastEventIndex >= 1) {
                    mUseShingan = 1;
                    mActionTimer = mWaitFrame - 15;
                }
            } else {
                atn::Vector3 position = mAIData.mTarget->GetPosition() + mAIData.mTarget->GetDirection();
                BattleTask* battle = BattleTask::instance_;
                battle->ApplySkillInRange(this, mEventDamageSkill, battle->GetHitId(), position, 0, 30, -1, 1);
            }
            mCurrentEventIndex = -1;
          }
        }
        if (mActionMode != ACTION_MODE_HIGH_JUMP_ATTACK) {
            GameTask* game = GameTask::instance_;
            EndCamera(&game->GetCamera());
        }
        if (mShinganBroken &&
            !(mCtrlMode == CONTROL_MODE_PROGRAM && 0x14 <= mCtrlModeSub && mCtrlModeSub <= CTRL_SUB_KNOCKDOWN)) {
            mShinganBroken = 0;
        }
        if (mShinganActive) {
            mShinganTimer -= atn::RenderConfig::instance_->GetFrameStep();
            if (mShinganTimer <= 0.0f || IsDead()) {
                SetShinganActive(0, 0.0f);
            }
        }
        switch (mActionMode) {
            case ACTION_MODE_NORMAL_ATTACK:
                UpdateNormalAttack();
                break;
            case ACTION_MODE_HIGH_JUMP_ATTACK:
                UpdateHighJumpAttack();
                break;
            case ACTION_MODE_BACK_STEP:
                switch (mCtrlMode) {
                    case CONTROL_MODE_PROGRAM:
                        if (mCtrlModeSub != CTRL_SUB_DIVE) {
                            SetAction(ACTION_MODE_WAIT, mWaitFrame / 2);
                        }
                        break;
                    case CONTROL_MODE_POINT_MOVE:
                        break;
                    default:
                        SetAction(ACTION_MODE_WAIT, mWaitFrame / 2);
                        break;
                }
                break;
            case ACTION_MODE_SHINGAN:
                switch (mCtrlMode) {
                    case CONTROL_MODE_PROGRAM:
                        if (mCtrlModeSub != CTRL_SUB_ATTRACT_HATE) {
                            SetAction(ACTION_MODE_WAIT, 0);
                        }
                        break;
                    case CONTROL_MODE_POINT_MOVE:
                        break;
                    default:
                        SetAction(ACTION_MODE_WAIT, 0);
                        break;
                }
                break;
            case ACTION_MODE_EVENT:
                if (mAIData.mTarget != 0 && mAIData.mTarget->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                    mAIData.mTarget->IsAttackingFrame()) {
                    StartEvent();
                    SetControlMode(CONTROL_MODE_ACTION);
                    SetAction(ACTION_MODE_WAIT, 0);
                }
                break;
            default:
                UpdateWait();
                break;
        }
    }
    ControlAction();
    UpdateStatus();
    Update();
    if (IsEventAttack()) {
        StartEvent();
    }
}

// Is the target far away, with nothing between.
inline bool EnemyTrista::IsHighJumpAttack() const {
    if (mAIData.mTarget == 0) {
        return false;
    }
    bool result = false;
    atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
    if (difference.GetLength() > 65.0f) {
        atn::Vector3 start = mPosition;
        atn::Vector3 end = mAIData.mTarget->GetPosition();
        start.y += 9.5f;
        end.y += 9.5f;
        if (!IsWall(start, end)) {
            result = true;
        }
    }
    return result;
}

void EnemyTrista::UpdateWait() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
                SetAction(ACTION_MODE_NORMAL_ATTACK, 0);
                mHitId = BattleTask::instance_->GetHitId();
                mHitCount = 0;
                mIsMultiAttack = 0;
                mIsAttackNext = 0;
                mRestHitNum = 1;
                mIsGuardCounter = 1;
                SetSkill(mGuardCounter);
                static_cast<chr::ControlGuardCounter*>(mControl.get())->SetGuarded(1);
            } else if (mCtrlModeSub == CTRL_SUB_ONE_MOTION) {
                mActionTimer = 0;
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            SetControlMode(CONTROL_MODE_ACTION);
            if (mDiveNext) {
                StartDive(GetDirection());
                mDiveNext = 0;
                mActionTimer += 500;
            }
            break;
        default:
            mLookTarget = mAIData.mTarget;
            mGuard = 1;
            if (mAIData.mTarget != 0 && mAIData.mTarget->IsDead()) {
                SetAction(ACTION_MODE_WAIT, 0);
                StartOneMotionTarget(MOTION_ID::CH_SK02A, &mAIData.mTarget->GetModel()->GetMatrix(), 0);
                mGuard = 0;
            } else if (mDiveNext) {
                atn::Vector3 side = GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
                atn::Vector3 start = mPosition;
                start.y += 5.0f;
                atn::Vector3 end = start + side * 10.0f;
                if (!IsWall(start, end)) {
                    StartDive(side);
                } else {
                    side = GetDirection().Cross(atn::Vector3(0.0f, -1.0f, 0.0f));
                    end = start + side * 10.0f;
                    if (!IsWall(start, end)) {
                        StartDive(side);
                    }
                }
                mDiveNext = 0;
                mActionTimer += 100;
            } else if (mActionTimer > mWaitFrame) {
                if (mAIData.mTarget != 0) {
                    if (mUseShingan) {
                        mUseShingan = 0;
                        SetAction(ACTION_MODE_SHINGAN, 0);
                        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) ControlShingan(this, 900000));
                        GameTask::instance_->SetLocalFlag(103, 1);
                    } else if (IsHighJumpAttack()) {
                        SetAction(ACTION_MODE_HIGH_JUMP_ATTACK, 0);
                        mHitId = BattleTask::instance_->GetHitId();
                        mRestHitNum = 1;
                        mHitCount = 0;
                        mGuard = 0;
                        StartCharge(mHighJumpAttack, 0, 0);
                    } else {
                        StartNormalAttack();
                    }
                } else {
                    SetAction(ACTION_MODE_WAIT, 0);
                }
            }
            break;
    }
}

void EnemyTrista::StartNormalAttack() {
    SetAction(ACTION_MODE_NORMAL_ATTACK, 0);
    mHitId = BattleTask::instance_->GetHitId();
    mRestHitNum = 1;
    mHitCount = 0;
    atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
    float distance = difference.GetLength();
    if (distance < 25.0f) {
        mGuard = 0;
        int bonus = GetAttackBonus(0, this, mAIData.mTarget);
        if (bonus == ATTACK_BONUS_MULTI) {
            StartMultiAttack(mNormalAttack, mAIData.mTarget->GetPosition(), 3.0f);
        } else {
            StartAttackTo(mNormalAttack, mAIData.mTarget->GetPosition(), 0, 3.0f, 0, 0, 0);
        }
    } else {
        MoveToChara(mAIData.mTarget, 20.0f, 0);
    }
}

void EnemyTrista::UpdateNormalAttack() {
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
                SetAction(ACTION_MODE_WAIT, 0);
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            if (mPointMove.IsStopped() != 0) {
                StartAttackTo(mNormalAttack, mAIData.mTarget->GetPosition(), 0, 3.0f, 0, 0, 0);
            } else {
                atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
                if (difference.GetLength() < 25.0f) {
                    if (GetAttackBonus(0, this, mAIData.mTarget) == ATTACK_BONUS_MULTI) {
                        StartMultiAttack(mNormalAttack, mAIData.mTarget->GetPosition(), 3.0f);
                    } else {
                        StartAttackTo(mNormalAttack, mAIData.mTarget->GetPosition(), 0, 3.0f, 0, 0, 0);
                    }
                } else if (mActionTimer > mChaseCancelFrame) {
                    SetAction(ACTION_MODE_WAIT, 0);
                }
            }
            break;
        default:
            SetAction(ACTION_MODE_WAIT, 0);
            break;
    }
}

void EnemyTrista::UpdateHighJumpAttack() {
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
                SetAction(ACTION_MODE_WAIT, 0);
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            break;
        default:
            SetAction(ACTION_MODE_WAIT, 0);
            break;
    }
}

bool EnemyTrista::CalcKnockBackPosition(const AttackInfo& info) {
    if (mAIData.mTarget == 0) {
        return false;
    }
    atn::Vector3 direction = info.mDirection;
    direction.y = 0.0f;
    atn::Vector3 start = mPosition;
    atn::Vector3 end = mPosition + direction * 80.0f;
    start.y += 4.0f;
    end.y += 4.0f;
    atn::ColliResult entry;
    atn::ColliList* list = atn::ColliList::instance_;
    if (!list->FindSegmentHit(&entry, start, end, GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mBackStepPosition = end;
        mBackStepPosition.y -= 4.0f;
        return true;
    }
    atn::Vector3 difference = entry.mContact - start;
    if (difference.GetLength() > 10.0f) {
        mBackStepPosition = entry.mContact;
        mBackStepPosition.y -= 4.0f;
        return true;
    }
    mBackStepPosition = mPosition;
    return true;
}

int EnemyTrista::GetOverrideAttackBonus(int kind, const CharaTask* target) const {
    int result = ATTACK_BONUS_NONE;
    switch (kind) {
        case 0: {
            float rate = 0.5f;
            if (mShinganActive) {
                rate = 1.0f;
            }
            if (RANDOM_RATE() < rate) {
                result = ATTACK_BONUS_MULTI;
            }
            break;
        }
        case 1: {
            float rate = 0.0f;
            if (RANDOM_RATE() < rate) {
                result = ATTACK_BONUS_GUARD_COUNTER;
            }
            break;
        }
    }
    return result;
}

inline bool EnemyTrista::IsInvalidSkill(const db::Skill* skill) {
    for (unsigned int i = 0; i < mAvoidSkills.size(); i++) {
        if (mAvoidSkills[i] == skill) {
            return true;
        }
    }
    return false;
}

// The HP cannot fall below the value of the next event.
inline void EnemyTrista::KeepEventHp() {
    int next = mLastEventIndex + 1;
    if (next < (int)mEvent.size()) {
        float hp = mStatus.GetMaxHP() * (mEvent[next].mHpRate - 0.01f);
        if (mStatus.mHP < hp) {
            mStatus.mHP = hp;
        }
    }
}

void EnemyTrista::Damaged(AttackInfo& info, int unused) {
    if (info.mKind == AttackInfo::KIND_BULLET) {
        info.mFlags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_NO_DAMAGE;
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHARGE_ATTACK) {
            return;
        }
    } else if (mShinganActive) {
        if (IsInvalidSkill(info.mSkill)) {
            GameTask::instance_->SetLocalFlag(109, 1);
            if (CalcKnockBackPosition(info)) {
                SetAction(ACTION_MODE_BACK_STEP, 0);
                mGuard = 0;
                StartBackStep(mBackStepPosition, 0);
                mDamageInfos.push_back(DamageInfo(info.mHitId, info.mTime));
                info.mHitEffectType = -1;
                return;
            }
            info.mFlags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_NO_DAMAGE;
        } else {
            mAvoidSkills.push_back(info.mSkill);
            SetShinganActive(0, 0.0f);
            GameTask::instance_->SetLocalFlag(118, 1);
            info.mIgnoreFlags |= AttackInfo::FLAG_GUARDED;
            mShinganBroken = 1;
        }
    }
    CharaTask::Damaged(info, unused);
    mActionTimer += mDamageSubtractWait;
    KeepEventHp();
}

void EnemyTrista::SetDead() {
    KeepEventHp();
    mStatus.ClearCondition(CharaStatus::COND_DEAD);
}

bool EnemyTrista::IsEventAttack() {
    if (mShinganActive || mShinganBroken) {
        return false;
    }
    if (mCurrentEventIndex >= 0) {
        return false;
    }
    if (mAIData.mTarget == 0) {
        return false;
    }
    if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM || !mAIData.mTarget->IsAttackingFrame()) {
        return false;
    }
    const db::Skill* skill = mAIData.mTarget->GetSkill();
    if (skill == 0) {
        return false;
    }
    float distance = (mAIData.mTarget->GetPosition() - mPosition).GetLength();
    float range =
        mAIData.mTarget->GetCtrlModeSub() == CTRL_SUB_CHARGE_ATTACK
        ? skill->mEffect.mRadius : skill->mEffect.mRange + mAIData.mTarget->GetStatus()->mBaseParam.mRange;
    if (distance > 8.0f + range) {
        return false;
    }
    float rate = mStatus.mHP / mStatus.GetMaxHP();
    for (unsigned int i = 0; i < mEvent.size(); i++) {
        const EventParam& event = mEvent[i];
        if (GameTask::instance_->GetLocalFlag(event.mStartFlag) == 0 && rate <= event.mHpRate) {
            return true;
        }
    }
    return false;
}

void EnemyTrista::SetShinganActive(int enable, float time) {
    int prev = mShinganActive;
    mShinganActive = enable;
    mShinganTimer = time;
    if (enable) {
        if (!prev) {
            atn::eff::nbEffGroup(this, 5);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
            PlayEfpOnModel(mShinganLoopEfp);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            atn::SE::Play("SE_PC006_001", mPosition, 1.0f, 0, -1);
        }
    } else if (prev) {
        atn::EffectManager::instance_->GroupClear(this, 5, 1);
        atn::eff::nbEffGroup(0, 0);
        PlayEfpOnModel(mShinganEndEfp);
        atn::SE::Play("SE_PC006_003", mPosition, 1.0f, 0, -1);
    }
}
