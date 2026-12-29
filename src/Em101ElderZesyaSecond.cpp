#include "Em101ElderZesyaSecond.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SkillEffectManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlMagic.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static const char* const sBarrierSounds[] = {"SE_SP007_001", "SE_SP007_003"};

inline void Em101ElderZesyaSecond::ResetAction() {
    mUnk14D4 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
}

inline int Em101ElderZesyaSecond::CountNearPlayers(const atn::Vector3& position, float range) const {
    atn::Vector3 center(position);
    int count = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            if ((player->GetPosition() - center).GetSquareLength() < range * range) {
                count++;
            }
        }
    }
    return count;
}

Em101ElderZesyaSecond::Em101ElderZesyaSecond(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mCenterWarpPoint(0), mTarget(0), mUnk14D4(0), mActionTimer(0),
      mBarrierReady(0), mSkillIndex(0), mNearPlayerCount(0), mBarrierActive(0), mFirstBarrierHit(1),
      mFirstBarrierBreak(1), mBarrierType(0), mDamagedCount(0), mBarrierBreakCount(0), mUnk15E4(0) {
    mBoss = 1;
    mWarpCount = 0;
    mWarpCountDist = 1e16f;
    mWarpPoint.clear();
    Event::String path("database/chara/special/");
    Event::String name("db_em101_03_00.csv");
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
    mCm00200Efp.LoadRequest("cm002_00.efp");
    mSk026aEfp.LoadRequest("ef_sk026a.efp");
    mBs007aEfp.LoadRequest("ef_bs007a.efp");
    mBs066eEfp.LoadRequest("ef_bs066e.efp");
    mBs067aEfp.LoadRequest("ef_bs067a.efp");
    mBs067bEfp.LoadRequest("ef_bs067b.efp");
    mUi002bEfp.LoadRequest("ef_ui002b.efp");
    mEfp.reset(new (MEMORY_TAG_1, "", "", 0) atn::EfpFile);
    mEfp->LoadRequest("ef_bu013.efp");
    mSkillIds[0] = db::SKILL_ID_ZEFA_THUNDER;
    mSkillIds[1] = db::SKILL_ID_ZESHA_DAMAGE_CIRCLE;
    mIsHomingTarget = 1;
    mNoSubArmsTurn = 1;
}

Em101ElderZesyaSecond::~Em101ElderZesyaSecond() {}

bool Em101ElderZesyaSecond::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mParamFile.IsLoading() &&
        !mCm00200Efp.IsLoading() && !mBs066eEfp.IsLoading() && !mBs067aEfp.IsLoading() && !mBs067bEfp.IsLoading() &&
        !mUi002bEfp.IsLoading() && !mBs007aEfp.IsLoading()) {
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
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
                        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mWarpPoint.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "center_warp_point") == 0) {
                    mCenterWarpPoint = GameTask::instance_->GetCurrentScene()->FindPoint(::atoi(csv.GetNextCell()));
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_STONE | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO |
                                    CharaStatus::COND_GATHERING_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        atn::Sphere shape;
        shape.mRadius = 20.0f;
        shape.mCenter = atn::Vector3(0.0f, -10000.0f, 0.0f);
        mBarrierSphere.SetShape(shape);
        mBarrierSphere.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mBarrierSphere.SetOwner(this);
        mBarrierSphere.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_ENEMY);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

inline atn::Color Em101ElderZesyaSecond::GetBarrierColor() const {
    return mBarrierType == 0 ? atn::Color(0.0f, 1.0f, 0.35f, 1.0f) : atn::Color(1.0f, 0.3f, 0.0f, 1.0f);
}

inline void Em101ElderZesyaSecond::PlayBarrierEfp() {
    atn::EffectManager::GetInstance()->PlayEfp(mBs067aEfp, &mModel, 0, atn::constant::VEC3_ZERO,
                                               atn::constant::VEC3_ZERO, 1.0f, GetBarrierColor(), -1, -1, 1);
}

inline void Em101ElderZesyaSecond::ControlBarrier() {
    float frame = mModel.GetMotionFrame(0);
    if (fabsf(frame - 24.0f) < FLT_EPSILON) {
        mBarrierActive = 1;
        mUnk1558 = 0;
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        atn::eff::nbEffGroup(this, 1001);
        PlayBarrierEfp();
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        atn::SE::Play(sBarrierSounds[0], mPosition, 1.0f, 0, -1);
        int flagNo = mBarrierType == 0 ? 233 : 234;
        if (GameTask::instance_->GetLocalFlag(flagNo) == 0) {
            GameTask::instance_->SetLocalFlag(flagNo, 1);
        }
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_ZESYA_EL2_BARRIER_PUT);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    } else if (frame >= mModel.GetMotionEndFrame(0)) {
        mChantFrame = 0.0f;
        ResetAction();
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
    }
}

inline void Em101ElderZesyaSecond::UpdateMagicFlag() {
    if (mCtrlModeSub == CTRL_SUB_MAGIC && mControl &&
        static_cast<chr::ControlMagic*>(mControl.get())->IsMagicStarted() &&
        GameTask::instance_->GetLocalFlag(236) == 0) {
        GameTask::instance_->SetLocalFlag(236, 1);
    }
}

void Em101ElderZesyaSecond::Execute() {
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mAIData.mTarget = mTarget = PlayerManager::instance_->GetCharaTop();
    }
    mActionTimer++;
    if (mActionMode != ACTION_MODE_WARP && mActionMode != ACTION_MODE_APPEAR) {
        mNearPlayerCount += CountNearPlayers(mPosition, mWarpCountDist);
    }
    if (mDamagedCount > 2 || GameTask::instance_->GetLocalFlag(232) == 1) {
        mBarrierReady = 1;
    }
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else {
        switch (mActionMode) {
            case ACTION_MODE_DEAD:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mInactive = 1;
                    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                    mDeadDone = 1;
                    Deactivate();
                    NotifyDefeat();
                }
                break;
            case ACTION_MODE_CHANT:
                UpdateChant();
                break;
            case ACTION_MODE_THUNDER:
                UpdateThunder();
                break;
            case ACTION_MODE_WARP:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    AppearAtOtherPoint();
                }
                break;
            case ACTION_MODE_APPEAR:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    if (mBarrierReady == 1 && mBarrierActive == 0) {
                        ResetAction();
                        mActionMode = ACTION_MODE_BARRIER;
                        SetControlMode(CONTROL_MODE_ACTION);
                        mModel.SetActiveSetNum(1);
                        mModel.SetMotionWeight(0, 1.0f);
                        mModel.SetMotionSpeed(0, 1.0f);
                        mModel.SetMotion(0, MOTION_ID::CH_SKM01, 0.0f, 0, 0, 0.1f, 1);
                    } else {
                        ResetAction();
                        mActionMode = ACTION_MODE_NORMAL;
                        SetControlMode(CONTROL_MODE_ACTION);
                    }
                }
                break;
            case ACTION_MODE_BARRIER:
                ControlBarrier();
                break;
            default:
                if (mCtrlMode == CONTROL_MODE_PROGRAM) {
                    UpdateMagicFlag();
                } else {
                    SetControlMode(CONTROL_MODE_ACTION);
                }
                UpdateMove();
                if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                    if (mNearPlayerCount >= mWarpCount) {
                        mNearPlayerCount = 0;
                        ResetAction();
                        mActionMode = ACTION_MODE_WARP;
                        SetControlMode(CONTROL_MODE_ACTION);
                        mModel.SetActiveSetNum(1);
                        mModel.SetMotionWeight(0, 1.0f);
                        mModel.SetMotionSpeed(0, 1.0f);
                        mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
                        atn::eff::nbEffGroup(this, 0x65);
                        atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
                    } else if (mTarget != 0) {
                        int index = 1;
                        SkillEffectManager* manager = SkillEffectManager::instance_;
                        if (manager->HasEffect(db::GetSkill(mSkillIds[1]), this)) {
                            index = 0;
                        }
                        StartSkillChant(index);
                    }
                }
                break;
        }
    }
    UpdateStatus();
    Update();
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsPlayer() && player->IsLiving()) {
            BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(player);
            if (hate != 0) {
                int index = hate->GetCharaIndex(this);
                if (index >= 0) {
                    hate->mHateRate[index] = 100.0f;
                }
            }
        }
    }
    atn::Sphere shape;
    shape.mRadius = 20.0f;
    if (mBarrierActive != 0) {
        shape.mCenter = mModel.GetNodeMatrix("spine")->GetTranslation();
    } else {
        shape.mCenter = atn::Vector3(0.0f, -10000.0f, 0.0f);
    }
    mBarrierSphere.SetShape(shape);
}

void Em101ElderZesyaSecond::Draw() {
    DrawRegister();
}

void Em101ElderZesyaSecond::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_WARP || mActionMode == ACTION_MODE_APPEAR) {
        info.mIsPopupShown = 1;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mResult.mAmount = 0;
        info.mIsHateAdded = 0;
    } else if (mBarrierActive != 0) {
        if (info.mAttacker != 0 && info.mSkill != 0) {
            bool broken = false;
            if (mBarrierType == 0 && info.mSkill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
                broken = true;
            }
            if (mBarrierType == 1 && info.mSkill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f) {
                broken = true;
            }
            if (broken) {
                if (mFirstBarrierBreak != 0) {
                    if (GameTask::instance_->GetLocalFlag(230) == 0) {
                        GameTask::instance_->SetLocalFlag(230, 1);
                    }
                    mFirstBarrierBreak = 0;
                }
                StartBarrierBreak();
                return;
            }
        }
        if (mFirstBarrierHit != 0) {
            GameTask::instance_->SetLocalFlag(231, 1);
            mFirstBarrierHit = 0;
        }
        info.mResult.mKind = Battle::ApplyResult::KIND_HIT;
        info.mIsPopupShown = 1;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mResult.mAmount = 0;
        info.mIsHateAdded = 0;
        if (info.mAttacker != 0 && info.mKind == AttackInfo::KIND_ATTACK &&
            info.mAttacker->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            (info.mAttacker->mCtrlModeSub == CTRL_SUB_ATTACK || info.mAttacker->mCtrlModeSub == CTRL_SUB_ATTACK_NEXT)) {
            info.mAttacker->StartGuarded(0);
        }
    } else {
        if (info.mAttacker != 0 && !info.mAttacker->IsPlayer()) {
            info.mForce *= 0.0f;
        }
        ApplyDamage(info);
        DamagedSub(info);
    }
}

void Em101ElderZesyaSecond::DamagedSub(AttackInfo& info) {
    mDamagedCount++;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
            if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
                StartDamageReaction(mPushVelocity, -1);
            }
            mActionMode = ACTION_MODE_NORMAL;
            ResetAction();
            mNearPlayerCount = mWarpCount;
        }
        if (mCtrlModeSub == CTRL_SUB_MAGIC && info.mAttacker != 0 && info.mAttacker->IsPlayer()) {
            StartDamageReaction(info.mDirection * 2.0f, -1);
        }
    }
    if (IsDead()) {
        if (GameTask::instance_->GetLocalFlag(38) > 0 && info.mAttacker != 0 && info.mAttacker->IsPlayer()) {
            ClearConditionEffect();
            ClearBufferedSkills();
            ClearAiAction(0, 1, 1, 1);
            ClearChant();
            mActionMode = ACTION_MODE_DEAD;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
            AddDefeatExp();
        } else {
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
            mStatus.mHP = 1.0f;
            StartDamageReaction(info.mDirection * 2.0f, -1);
        }
    }
}

void Em101ElderZesyaSecond::UpdateMove() {
    atn::Vector3 direction(mRotation);
    float power = 0.0f;
    float speed = 1.0f;
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 distance = target - mPosition;
    distance.GetLength();  // the result is not used
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move(mPointMove.GetMoveVector());
        power = move.GetLength();
        if (power > 0.0001f) {
            direction = atn::GetRotationFromDirection(move.GetNormalize());
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(power, direction, mMoveSpeed * speed, 1);
}

void Em101ElderZesyaSecond::UpdateChant() {
    bool isEnd = false;
    mSkill = db::GetSkill(mSkillIds[mSkillIndex]);
    mChantTime = mSkill->mCastTime;
    if (mChantFrame < mSkill->mCastTime) {
        mChantFrame += 1.0f;
        if (mChantFrame == mSkill->mCastTime) {
            isEnd = true;
        }
    } else {
        isEnd = true;
    }
    float maxHeight = 12.0f;
    if (mPosition.y - mRiseStartPosition.y < maxHeight) {
        mPosition.y += 0.08f;
    }
    if (isEnd) {
        mChantFrame = 0.0f;
        mSkillTarget = mTarget;
        mProgramAction.mTarget = mTarget->GetPosition();
        if (mSkillIndex == 0) {
            ResetAction();
            mActionMode = ACTION_MODE_THUNDER;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SKM00_02, 0.0f, 0, 0, 0.1f, 1);
        } else {
            ResetAction();
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_ACTION);
            if (mCenterWarpPoint != 0) {
                mProgramAction.mTarget = mCenterWarpPoint->mPosition;
                StartMagic(1, 1.0f);
            } else {
                StartMagic(0, 1.0f);
            }
        }
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
    }
}

void Em101ElderZesyaSecond::UpdateThunder() {
    mSkill = db::GetSkill(mSkillIds[mSkillIndex]);
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        atn::EffectManager::instance_->GroupClear(this, 1000, 1);
        mChantFrame = 0.0f;
        ResetAction();
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMagicEnd(this));
    } else if (fabsf(mModel.GetMotionFrame(0) - 12.0f) < FLT_EPSILON) {
        mThunderPosition = mTarget->GetPosition();
        atn::Vector3 start = mThunderPosition + atn::Vector3(0.0f, 1.0f, 0.0f);
        atn::Vector3 end = mThunderPosition + atn::Vector3(0.0f, -100.0f, 0.0f);
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            mThunderPosition = entry.mPosition;
        }
        mThunderPosition += atn::Vector3(0.0f, 0.0f, 1.0f);
        atn::eff::nbEffGroup(this, 1000);
        atn::EffectManager::instance_->PlayEfp(mBs066eEfp, mThunderPosition, mRotation, 1.0f);
        atn::SE::Play("SE_SP016_001_2", 1.0f, 0, -1);
    } else if (fabsf(mModel.GetMotionFrame(0) - 62.0f) < FLT_EPSILON) {
        wchar_t text[256];
                    memset(text, 0, sizeof(text));
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_ZESYA_EL2_THUNDER), mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
        BattleTask::instance_->Explode(this, mSkill, mHitId, mThunderPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em101ElderZesyaSecond::StartSkillChant(int index) {
    ResetAction();
    mActionMode = ACTION_MODE_CHANT;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_CHANT;
    mSkillIndex = index;
    mSkill = db::GetSkill(mSkillIds[index]);
    mRiseStartPosition = mPosition;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
    mChantFrame = 0.0f;
    atn::eff::nbEffGroup(this, 0);
    if (mSkillIndex == 0) {
        atn::EffectManager::instance_->PlayEfp(mSk026aEfp, &mModel, 1.0f);
    } else {
        atn::EffectManager::instance_->PlayEfp(mCm00200Efp, &mModel, 1.0f);
    }
}

void Em101ElderZesyaSecond::AppearAtOtherPoint() {
    ResetAction();
    mActionMode = ACTION_MODE_APPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
    SelectFarPoint(mWarpPosition, mWarpRotationY);
    atn::ColliResult entry;
    mPosition = mWarpPosition;
    atn::Vector3 end = atn::Vector3(0.0f, -100.0f, 0.0f) + mWarpPosition;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, mWarpPosition, end, atn::ColliList::QUERY_NO_CHARA,
                                                  &mColliCapsule, 0)) {
        mPosition = entry.mPosition;
    }
    mRotation.y = mWarpRotationY;
    atn::eff::nbEffGroup(this, 0x65);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
}

void Em101ElderZesyaSecond::StartBarrierBreak() {
    mBarrierActive = 0;
    atn::EffectManager::instance_->GroupClear(this, 1001, 0);
    atn::EffectManager::instance_->GroupClear(this, 1002, 0);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mUi002bEfp, &mModel, 1.0f);
    atn::SE::Play(sBarrierSounds[1], mPosition, 1.0f, 0, -1);
    GameTask::instance_->SetShake(5, 1.0f, 2.0f);
    mBarrierBreakCount++;
    if (mBarrierBreakCount < 2) {
        mBarrierType = 0;
    } else if (mBarrierBreakCount < 4) {
        mBarrierType = 1;
    } else {
        mBarrierType = (mBarrierType + 1) % 2;
    }
}

int Em101ElderZesyaSecond::SelectFarPoint(atn::Vector3& position, float& angle) {
    if (mWarpPoint.size() == 0) {
        return 0;
    }
    for (unsigned int i = 0; i < mWarpPoint.size() - 1; i++) {
        for (unsigned int j = mWarpPoint.size() - 1; j > i; j--) {
            float squareDistance = (mWarpPoint[j]->mPosition - mPosition).GetSquareLength();
            unsigned int previous = j - 1;
            float previousSquareDistance = (mWarpPoint[previous]->mPosition - mPosition).GetSquareLength();
            if (squareDistance > previousSquareDistance) {
                std::swap(mWarpPoint[j], mWarpPoint[previous]);
            }
        }
    }
    int count = mWarpPoint.size() > 3 ? 3 : mWarpPoint.size();
    int index = rand() % count;
    position = mWarpPoint[index]->mPosition;
    angle = mWarpPoint[index]->mRotationY;
    return 1;
}

int Em101ElderZesyaSecond::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                             const atn::Vector3& direction) const {
    if (mBarrierActive != 0 && skill != 0) {
        bool broken = false;
        if (mBarrierType == 0 && skill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
            broken = true;
        }
        if (mBarrierType == 1 && skill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f) {
            broken = true;
        }
        if (!broken) {
            return 4;
        }
    }
    return 0;
}
