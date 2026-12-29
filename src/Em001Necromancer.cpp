#include "Em001Necromancer.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "BattleTask.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "atn/static_string.h"
#include "chr/ControlMagic.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em001Necromancer::ChangeAction(int action) {
    mUnk1514 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em001Necromancer::StartMotion(int motionNo, int loop, float blend) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, blend, 1);
}

inline void Em001Necromancer::StartDead() {
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    if (mNecroType == 2) {
        SetDead();
        mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 0, 0.1f, 1);
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
        AddDefeatExp();
    }
}

inline int Em001Necromancer::CountNearPlayers(float distance) const {
    if (mDamagedSinceWarp == 0 && mNecroType != 0) {
        return 0;
    }
    atn::Vector3 position = mPosition;
    int count = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
            (player->GetPosition() - position).GetSquareLength() < distance * distance) {
            count++;
        }
    }
    return count;
}

inline bool Em001Necromancer::IsEnableReinforce() {
    if (mReinforceChara.empty()) {
        return false;
    }
    unsigned int count = 0;
    for (unsigned int i = 0; i < mReinforceChara.size(); i++) {
        CharaTask* chara = mReinforceChara[i];
        if (chara != 0 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
            chara->GetAIData()->mBattleMode != 0) {
            count++;
        }
    }
    return count <= 1;
}

Em001Necromancer::Em001Necromancer(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mNecroType(0), mSummoner(0), mTarget(0), mUnk1514(0), mActionTimer(0),
      mUnk151C(0), mMagicSkillIndex(1), mSkillCount(0), mUnk154C(0), mSecondMagicTimer(0), mNearPlayerCount(0),
      mDamagedSinceWarp(0), mQueryStep(0), mIsDefeated(0), mUnk15C4(0) {
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
    mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
    mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
    mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
    mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
    mWarpCountDist = 1e16f;
    mWarpPoint.clear();
    mReinforcePoint.clear();
    mWarpCount = 0;
    Event::String path("database/chara/special/");
    Event::String name("db_em001_04_00.csv");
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
    mCm00200Efp.LoadRequest("/effect/cm002/cm002_00.efp");
    mSk026aEfp.LoadRequest("/effect/ef_sk026a.efp");
    mBs007aEfp.LoadRequest("/effect/ef_bs007a.efp");
    mEfp.reset(new (MEMORY_TAG_1, "", "", 0) atn::EfpFile);
    mEfp->LoadRequest("/effect/ef_bu013.efp");
    mUiPointSlash = atn::D2A_Task::SetTask(this, "ui_point_slash.d2a", 0);
    mUiPointSlash->SetTaskPause(1);
    mMagicSkill[0] = db::GetSkill(db::SKILL_ID_FLARE_ENEMY);
    mMagicSkill[1] = db::GetSkill(db::SKILL_ID_FLARE_ENEMY);
    mMagicSkill[2] = db::GetSkill(db::SKILL_ID_FLARE_ENEMY);
}

Em001Necromancer::~Em001Necromancer() {}

bool Em001Necromancer::Query() {
    if (mQueryStep == 0) {
        if (!mParamFile.IsLoading()) {
            atn::static_string<256, char> effectName("/effect/ef_sk036e.efp");
            if (mParamFile.GetBuffer() != 0 && GameTask::Order() != 0 && GameTask::Order()->GetCurrentScene() != 0) {
                atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
                do {
                    const char* cell = csv.GetNextCell();
                    if (strcmp(cell, "warp_count") == 0) {
                        mWarpCount = atn::atoi(csv.GetNextCell());
                    } else if (strcmp(cell, "warp_count_dist") == 0) {
                        mWarpCountDist = atn::atof(csv.GetNextCell());
                    } else if (strcmp(cell, "warp_point") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                            if (point != 0) {
                                mWarpPoint.push_back(point);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "reinforce_point") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                            if (point != 0) {
                                mReinforcePoint.push_back(point);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "reinforce_chara") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            CharaTask* chara = EnemyManager::Order()->FindByScriptId(id);
                            if (chara != 0) {
                                mReinforceChara.push_back(chara);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "appear_effect") == 0) {
                        effectName = csv.GetNextCell();
                    } else if (strcmp(cell, "necro_type") == 0) {
                        mNecroType = ::atoi(csv.GetNextCell());
                        if (mNecroType == 2) {
                            mBoss = 0;
                        }
                    } else if (strcmp(cell, "alter") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            Em001Necromancer* chara =
                                static_cast<Em001Necromancer*>(EnemyManager::Order()->FindByScriptId(id));
                            if (chara != 0) {
                                mAlter.push_back(chara);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "magic_skill") == 0) {
                        for (int i = 0; i < 3; i++) {
                            mMagicSkill[i] = db::GetSkill(atn::atoi(csv.GetNextCell()));
                        }
                    }
                } while (csv.NextLine());
            }
            mQueryStep = 1;
            mReinforceEfp.LoadRequest(effectName.c_str());
        }
    } else if (mQueryStep == 1) {
        if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mCm00200Efp.IsLoading() &&
            !mBs007aEfp.IsLoading() && !mReinforceEfp.IsLoading() && mUiPointSlash->IsQueriedTask()) {
            mUiPointSlash->SetTaskPause(0);
            mUiPointSlash->FreezeTask();
            mUiPointSlash->SetLoop(0);
            if (mGimmick != 0) {
                mGimmick->SetTaskPause(0);
                mGimmick->FreezeTask();
            }
            return true;
        }
    }
    return false;
}

void Em001Necromancer::Execute() {
    mTarget = mAIData.mTarget;
    mActionTimer++;
    if (mSecondMagicTimer >= 0) {
        mSecondMagicTimer--;
    }
    if (mActionMode != ACTION_MODE_WARP_OUT && mActionMode != ACTION_MODE_WARP_IN) {
        mNearPlayerCount += CountNearPlayers(mWarpCountDist);
    }
    if (mAIData.mBattleMode == 0) {
        if (mActionMode != ACTION_MODE_NORMAL && mActionMode != ACTION_MODE_DEAD) {
            return;
        }
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_PUSHED_DEAD:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mInactive = 1;
                mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                if (mDeadTime > 0) {
                    mDeadTime--;
                    if (mDeadTime == 40) {
                        BattleTask::instance_->PlayVanishEfp(&mModel);
                    }
                } else {
                    SetDead();
                    mDeadDone = 1;
                    Deactivate();
                    if (mNecroType != 2) {
                        NotifyDefeat();
                    }
                }
            }
            break;
        case ACTION_MODE_CHANT:
            UpdateChant();
            break;
        case ACTION_MODE_MAGIC:
            mSkill = mMagicSkill[mMagicSkillIndex];
            if (fabsf(mModel.GetMotionFrame(0) - 30.0f) < FLT_EPSILON) {
                SkillEffectManager::instance_->Play(mSkill, this, 0, mMagicPosition, mRotation, 1.0f,
                                                    0);
                if (mMagicSkillIndex == 1) {
                    mSecondMagicTimer = 900;
                }
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mChantFrame = 0.0f;
                ChangeAction(ACTION_MODE_NORMAL);
                SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMagicEnd(this));
            }
            break;
        case ACTION_MODE_REINFORCE:
            if (mReinforceCalled == 0 && mModel.GetMotionFrame(0) >= 0.0f) {
                CallReinforce();
                mReinforceCalled = 1;
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeAction(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_WARP_OUT:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                StartWarpIn();
            }
            break;
        case ACTION_MODE_WARP_IN:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeAction(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_RISE:
            mWarpFrame += atn::RenderConfig::instance_->GetFrameStep();
            if (mWarpFrame > 0.0f) {
                mPosition.y += 30.0f / mModel.GetMotionEndFrame(0);
                mRotation.y += 2 * (float)M_PI / mModel.GetMotionEndFrame(0);
                if (mWarpFrame >= mModel.GetMotionEndFrame(0)) {
                    StartWarpOut(0);
                }
            }
            break;
        case ACTION_MODE_DEFEATED:
            break;
        default:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SetControlMode(CONTROL_MODE_ACTION);
            }
            UpdateMove();
            if (mCtrlMode == CONTROL_MODE_ACTION) {
                SelectAction();
            }
            break;
        }
    }
    UpdateStatus();
    Update();
}

void Em001Necromancer::Draw() {
    DrawRegister();
    if (mUiPointSlash->IsFreezeTask()) {
        mUiPointSlash->SetTimer(0.0f);
    }
    mUiPointSlash->FreezeTask();
    if (!IsDead() && mIsDefeated != 0 &&
        mActionMode != ACTION_MODE_PUSHED_DEAD) {
        atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
        position.y += 2.0f;
        atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
        if (0.0f <= screenPosition.z && screenPosition.z <= 1.0f) {
            mUiPointSlash->MeltTask();
            mUiPointSlash->mData.mVars.SetVariablePos("base_point", screenPosition.x, 0);
            mUiPointSlash->mData.mVars.SetVariablePos("base_point", screenPosition.y, 1);
            const wchar_t* text = GameTextList::instance_->GetText(ID_POINT_UI_FINISH);
            if (text != 0) {
                mUiPointSlash->GetVars().SetVariableString("string0001(1)", text);
                mUiPointSlash->GetVars().SetVariableString("string0005(1)", text);
                mUiPointSlash->GetVars().SetVariableString("string0006(1)", text);
            }
        }
    }
}

void Em001Necromancer::Damaged(AttackInfo& info, int unused) {
    if (mIsDefeated != 0 || mActionMode == ACTION_MODE_REINFORCE || mActionMode == ACTION_MODE_WARP_OUT ||
        mActionMode == ACTION_MODE_WARP_IN || mActionMode == ACTION_MODE_RISE) {
        info.mIsPopupShown = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_HIT;
        info.mResult.mAmount = 0;
        info.mIsHateAdded = 0;
        return;
    }
    if (mActionMode == ACTION_MODE_NORMAL && mCtrlMode == CONTROL_MODE_PROGRAM &&
        (mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_GET_UP)) {
        info.mForce *= 0.0f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em001Necromancer::DamagedSub(AttackInfo& info) {
    if (mActionMode != ACTION_MODE_PUSHED_DEAD && mCtrlMode == CONTROL_MODE_PROGRAM &&
        (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_NORMAL;
        mUnk1514 = 0;
        mActionTimer = 0;
    }
    mDamagedSinceWarp = 1;
    if (mNecroType == 2) {
        if (info.mAttacker != 0 && (info.mAttacker->GetPosition() - mPosition).GetLength() < 30.0f) {
            atn::Vector3 position = mPosition;
            position.y += 8.0f;
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, db::GetSkill(db::SKILL_ID_NECROMANCER_POISON), battle->GetHitId(), mPosition,
                            mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            StartDead();
        }
    } else {
        for (unsigned int i = 0; i < mAlter.size(); i++) {
            Em001Necromancer* chara = mAlter[i];
            if (chara != 0 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
                chara->GetAIData()->mBattleMode != 0) {
                chara->StartDead();
            }
        }
        if (IsDead()) {
            mStatus.mHP = 1.0f;
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
            mIsDefeated = 1;
        }
    }
}

void Em001Necromancer::UpdateMove() {
    float speed = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation = mRotation;
    atn::Vector3 target = mTarget->GetPosition();
    atn::Vector3 diff = target - mPosition;
    float distance = diff.GetLength();
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        speed = move.GetLength();
        if (speed > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 1);
}

void Em001Necromancer::SelectAction() {
    if (mIsDefeated != 0) {
        ChangeAction(ACTION_MODE_DEFEATED);
        StartMotion(MOTION_ID::CH_CRN00, 1, 0.05f);
    } else if (mNearPlayerCount >= mWarpCount && mNecroType != 2) {
        mNearPlayerCount = 0;
        mDamagedSinceWarp = 0;
        StartWarpOut(1);
    } else if (IsEnableReinforce()) {
        ChangeAction(ACTION_MODE_REINFORCE);
        StartMotion(MOTION_ID::CH_SKM00_02, 0, 0.1f);
        mReinforceCalled = 0;
    } else if (mTarget != 0) {
        if (mSkillCount >= 2) {
            StartSkillAction(2);
            mSkillCount = 0;
        } else {
            StartSkillAction(0);
            mSkillCount++;
        }
    }
}

int Em001Necromancer::GetAttackedSpecialType(CharaTask* attacker) {
    if (mIsDefeated != 0 && mActionMode != ACTION_MODE_PUSHED_DEAD) {
        return 9;
    }
    return 0;
}

void Em001Necromancer::StartAttackedSpecialType(int type, CharaTask* attacker) {
    atn::Vector3 direction = mPosition - attacker->GetPosition();
    direction.y = 0.0f;
    direction.Normalize();
    if (type == 9) {
        StartPushedDead(direction);
    }
}

void Em001Necromancer::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mDeadDone = 1;
        Deactivate();
        if (mNecroType != 2) {
            NotifyDefeat();
        }
    }
}

void Em001Necromancer::UpdateChant() {
    int finished = 0;
    mSkill = mMagicSkill[mMagicSkillIndex];
    mChantTime = mSkill->mCastTime;
    if (mChantFrame < (float)mSkill->mCastTime) {
        float rate = BattleTask::instance_->CalcChantSpeed(this, 1.0f);
        mChantFrame += rate * rate * atn::RenderConfig::instance_->GetFrameStep();
        if (mChantFrame >= (float)mSkill->mCastTime) {
            finished = 1;
        }
    } else {
        finished = 1;
    }
    float maxHeight = 12.0f;
    if (mPosition.y - mRiseStartPosition.y < maxHeight) {
        mPosition.y += 0.08f;
    }
    if (finished) {
        ChangeAction(ACTION_MODE_NORMAL);
        mChantFrame = 0.0f;
        mSkill = mMagicSkill[mMagicSkillIndex];
        mSkillTarget = mTarget;
        mProgramAction.mTarget = mTarget->GetPosition();
        StartMagic(0, 1.0f);
        if (mMagicSkillIndex == 1) {
            mSecondMagicTimer = 900;
        }
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
    }
}

void Em001Necromancer::StartSkillAction(int skillNo) {
    mUnk1514 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_CHANT;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_CHANT;
    mHitId = BattleTask::instance_->GetHitId();
    mMagicSkillIndex = skillNo;
    mSkill = mMagicSkill[mMagicSkillIndex];
    mRiseStartPosition = mPosition;
    StartMotion(MOTION_ID::CH_SKM00A, 1, 0.1f);
    mChantFrame = 0.0f;
    atn::eff::nbEffGroup(this, 0);
    if (mMagicSkillIndex == 2) {
        atn::EffectManager::instance_->PlayEfp(mSk026aEfp, &mModel, 1.0f);
    } else {
        atn::EffectManager::instance_->PlayEfp(mCm00200Efp, &mModel, 1.0f);
    }
}

void Em001Necromancer::StartPushedDead(atn::Vector3 direction) {
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_PUSHED_DEAD;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_DAMAGE_LAST_ONE;
    mDeadTime = 65;
    StartMotion(MOTION_ID::CH_DDS09_00, 0, 0.05f);
    atn::Vector3 normal = direction.GetNormalize();
    atn::Vector3 speed = direction;
    speed.y *= 0.3f;
    mPushVelocity = speed;
    mDamageRotation = atn::GetRotationFromDirection(atn::Vector3(-normal.x, -normal.y, -normal.z));
    AddDefeatExp();
}

void Em001Necromancer::StartWarpOut(int unused) {
    ChangeAction(ACTION_MODE_WARP_OUT);
    StartMotion(MOTION_ID::CH_AVA02, 0, 0.1f);
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
    if (mStatus.GetHPRate() < 0.5f) {
        for (unsigned int i = 0; i < mAlter.size(); i++) {
            Em001Necromancer* chara = mAlter[i];
            chara->SetDeadDone(0);
            chara->Activate();
            chara->SetTaskPause(0);
            if (chara->IsInactive()) {
                chara->mInactive = 0;
            }
            chara->GetStatus()->ResetHpMp();
            chara->StoreActionMode(ACTION_MODE_NORMAL);
            chara->ClearAiAction(0, 1, 1, 1);
            chara->SetPosition(mPosition);
            chara->SetRotation(mRotation);
            chara->Update();
            chara->GetAIData()->mBattleMode = 1;
            chara->mSummoner = this;
            chara->StartWarpOut(0);
            chara->mWarpPointIndex = -1;
        }
    }
}

void Em001Necromancer::StartWarpIn() {
    if (mSummoner != 0 && mWarpPointIndex == -1) {
        return;
    }
    ChangeAction(ACTION_MODE_WARP_IN);
    StartMotion(MOTION_ID::CH_AVA02, 0, 0.1f);
    if (mSummoner == 0) {
        SelectWarpPoint(&mWarpPointIndex, &mWarpPosition, &mWarpRotationY);
        for (unsigned int i = 0; i < mAlter.size(); i++) {
            Em001Necromancer* chara = mAlter[i];
            chara->mWarpPointIndex = (chara->mWarpPointIndex + 1) % mWarpPoint.size();
            chara->mWarpPosition = mWarpPoint[chara->mWarpPointIndex]->mPosition;
            chara->mWarpRotationY = mWarpPoint[chara->mWarpPointIndex]->mRotationY;
        }
    }
    atn::SE::Play("SE_SP014_001", mPosition, 1.0f, 0, -1);
    atn::ColliResult entry;
    mPosition = mWarpPosition;
    atn::Vector3 end = atn::Vector3(0.0f, -100.0f, 0.0f) + mWarpPosition;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, mWarpPosition, end, atn::ColliList::QUERY_NO_CHARA,
                                                  &mColliCapsule, 0)) {
        mPosition = entry.mPosition;
    }
    mRotation.y = mWarpRotationY;
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
}

bool Em001Necromancer::SelectWarpPoint(int* pointNo, atn::Vector3* position, float* rotationY) {
    if (mWarpPoint.empty()) {
        return false;
    }
    for (unsigned int i = 0; i < mWarpPoint.size() - 1; i++) {
        for (unsigned int j = mWarpPoint.size() - 1; j > i; j--) {
            unsigned int previous = j - 1;
            float squareDistance = (mWarpPoint[j]->mPosition - mPosition).GetSquareLength();
            float previousSquareDistance = (mWarpPoint[previous]->mPosition - mPosition).GetSquareLength();
            if (squareDistance > previousSquareDistance) {
                std::swap(mWarpPoint[j], mWarpPoint[previous]);
            }
        }
    }
    int count = mWarpPoint.size() > 3 ? 3 : mWarpPoint.size();
    int no = rand() % count;
    *position = mWarpPoint[no]->mPosition;
    *rotationY = mWarpPoint[no]->mRotationY;
    *pointNo = no;
    return true;
}

void Em001Necromancer::CallReinforce() {
    unsigned int nameCount = 1;
    CharaTask* first = 0;
    int count = 0;
    for (unsigned int i = 0; i < mReinforceChara.size(); i++) {
        CharaTask* chara = mReinforceChara[i];
        if (chara != 0 &&
            (chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) ||
             chara->GetAIData()->mBattleMode == 0)) {
            count++;
        }
    }
    // BUG: count is the number of absent characters, not the size of the list; those behind it are left out.
    for (int i = 0; i < count; i++) {
        CharaTask* chara = mReinforceChara[i];
        if (chara != 0 &&
            (chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) ||
             chara->GetAIData()->mBattleMode == 0)) {
            atn::Vector3 position = mPosition;
            atn::Vector3 rotation = mRotation;
            atn::Vector3 offset(0.0f, 0.0f, 14.0f);
            if (count > 1) {
                offset.Transform(
                    atn::RotMatrix('y', mRotation.y - 0.4f * (float)M_PI + i * (0.8f * (float)M_PI / (count - 1))));
            }
            position += offset;
            atn::ColliResult entry;
            atn::Vector3 start = position;
            start.y += 10.0f;
            atn::Vector3 end = position;
            end.y -= 10.0f;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                position = entry.mContact;
            }
            chara->SetDeadDone(0);
            chara->Activate();
            chara->SetTaskPause(0);
            if (chara->IsInactive()) {
                chara->mInactive = 0;
            }
            chara->GetStatus()->ResetHpMp();
            chara->GetStatus()->mLife = 0;
            chara->StoreActionMode(ACTION_MODE_NORMAL);
            chara->ClearAiAction(0, 1, 1, 1);
            chara->SetPosition(position);
            chara->SetRotation(rotation);
            chara->Update();
            chara->GetAIData()->mBattleMode = 1;
            // BUG: the second argument of StartAppear is the move during the appearance, not a rotation.
            chara->StartAppear(position, rotation);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mReinforceEfp, chara->GetModel(), 1.0f);
            if (first == 0) {
                first = chara;
            }
            nameCount++;
        }
    }
    if (nameCount > 1) {
        wchar_t text[32];
        const db::CharaIdTable* firstTable = first->GetCharaIdTable();
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_NECRO_SUMMON_ASASSIN), mIdTable->mName,
                      firstTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
}
