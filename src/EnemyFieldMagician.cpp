#include "EnemyFieldMagician.h"

#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "GameScene.h"
#include "GameTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"
#include "gs/ScenePoint.h"
#include "std/basic_string.h"

// 0x80749DA0; the name is descriptive.
static const char* const sFieldSounds[] = {"SE_SP007_001", "SE_SP007_002", "SE_SP007_003"};

// The shapes of the whole and of the weak field.
inline void EnemyFieldMagician::SetFieldColli(bool field, bool weak) {
    mFieldColli[0].SetFlag(atn::ColliBase::FLAG_ACTIVE, field);
    mFieldColli[1].SetFlag(atn::ColliBase::FLAG_ACTIVE, weak);
}

// Plays an effect of the field in front of the magician.
inline void EnemyFieldMagician::PlayFieldEfp(int index) {
    atn::Vector3 position = mPosition;
    position += GetDirection() * 10.0f;
    position.y += 15.0f;
    atn::eff::nbEffGroup(mFieldEfps, 0);
    atn::EffectManager::instance_->PlayEfp(mFieldEfps[index], position, mRotation, 1.0f);
}

inline void EnemyFieldMagician::StopFieldSound() {
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->StopOwner(this, 15);
    }
}

inline void EnemyFieldMagician::SetLocalFlagOnce(int flag) {
    if (flag >= 0 && GameTask::instance_->GetLocalFlag(flag) == 0) {
        GameTask::instance_->SetLocalFlag(flag, 1);
    }
}

EnemyFieldMagician::EnemyFieldMagician(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mFieldActive(0),
      mWeakFieldTimer(0),
      mFieldTimer(0),
      mWarpPointIndex(0),
      mWarpAfterDamage(0),
      mSetPoint(point),
      mFieldWeakTime(90),
      mWarpPointLoop(0),
      mFieldExecuteLocalFlag(-1),
      mFieldWeakLocalFlag(-1),
      mFieldBreakLocalFlag(-1),
      mFieldUnuseLocalFlag(-1) {
    mCharaFlags |= CHARA_FLAG_NO_ATTRACT_HATE;
    mFieldEfps[0].LoadRequest("ef_sk051a.efp");
    mFieldEfps[1].LoadRequest("ef_sk051b.efp");
    mFieldEfps[2].LoadRequest("ef_sk051c.efp");
    mFieldEfps[3].LoadRequest("ef_sk051d.efp");
    mBs007aEfp.LoadRequest("ef_bs007a.efp");
    mFieldColli[0].LoadRequest("ef_col00n.hcb");
    mFieldColli[0].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mFieldColli[1].LoadRequest("ef_col01n.hcb");
    mFieldColli[1].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mModel.LoadMotion(MOTION_ID::CH_SK01A, "na000_skn00a_04.motion");
    mModel.LoadMotion(MOTION_ID::CH_SK01B, "na000_skn00b_04.motion");
    mBu040g01Eff.LoadRequest("ef_bu040g_01.eff");
    std::string path;
    const char* name = strstr(point->mUserData, "db_name=");
    if (name != 0) {
        path = name + 8;
        path = "/database/chara/special/" + path;
    }
    if (!path.empty()) {
        mParamFile.LoadRequest(path.c_str());
    }
}

bool EnemyFieldMagician::Query() {
    for (int i = 0; i < 4; i++) {
        if (mFieldEfps[i].IsLoading()) {
            return false;
        }
    }
    for (int i = 0; i < 2; i++) {
        if (mFieldColli[i].IsLoading()) {
            return false;
        }
    }
    if (mParamFile.IsLoading()) {
        return false;
    }
    if (mBs007aEfp.IsLoading() || mBu040g01Eff.IsLoading()) {
        return false;
    }
    if (EnemyTask::Query()) {
        ReadParameter();
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE;
        mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_POISON;
        return true;
    }
    return false;
}

void EnemyFieldMagician::ReadParameter() {
    unsigned int size = mParamFile.GetSize();
    atn::Csv csv(mParamFile.GetBuffer(), size);
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            if (strcmp(cell, "FieldWeakTime") == 0) {
                mFieldWeakTime = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "WarpPoint") == 0) {
                for (unsigned int i = 0; i < 8; i++) {
                    int id = atoi(csv.GetNextCell());
                    if (id > 0) {
                        const gs::WarpPoint* point = GameTask::instance_->FindPoint(id);
                        if (point != 0) {
                            mWarpPoints.push_back(point);
                        }
                    }
                }
            } else if (strcmp(cell, "WarpPointLoop") == 0) {
                mWarpPointLoop = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "FieldExecuteLocalFlag") == 0) {
                mFieldExecuteLocalFlag = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "FieldWeakLocalFlag") == 0) {
                mFieldWeakLocalFlag = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "FieldBreakLocalFlag") == 0) {
                mFieldBreakLocalFlag = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "FieldUnuseLocalFlag") == 0) {
                mFieldUnuseLocalFlag = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void EnemyFieldMagician::Execute() {
    bool unuse = false;
    if (mFieldUnuseLocalFlag >= 0 && GameTask::instance_ != 0 &&
        GameTask::instance_->GetLocalFlag(mFieldUnuseLocalFlag) == 1) {
        unuse = true;
    }
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE || unuse) {
        if (mActionMode >= ACTION_MODE_FIELD_START) {
            mActionMode = ACTION_MODE_NORMAL;
        }
        if (mFieldActive) {
            atn::EffectManager::instance_->GroupClear(mFieldEfps, 0, 0);
            StopFieldSound();
            SetFieldColli(false, false);
            mFieldActive = 0;
        }
        mWarpAfterDamage = 0;
    }
    switch (mActionMode) {
        case ACTION_MODE_FIELD_START:
            UpdateFieldStart();
            Update();
            UpdateStatus();
            break;
        case ACTION_MODE_FIELD:
            mFieldTimer++;
            if (mFieldTimer >= 600) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_GURG_FIELD);
            }
            Update();
            UpdateStatus();
            break;
        case ACTION_MODE_WARP:
        case ACTION_MODE_APPEAR:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                if (mActionMode == ACTION_MODE_WARP) {
                    AppearAtNextPoint();
                } else {
                    mActionMode = ACTION_MODE_NORMAL;
                }
            }
            Update();
            UpdateStatus();
            break;
        default:
            if (!mFieldActive && mCtrlMode == CONTROL_MODE_AI && mAIData.mBattleMode == 1 && !unuse) {
                if (mWarpAfterDamage) {
                    mActionMode = ACTION_MODE_WARP;
                    mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionSpeed(0, 1.0f);
                    mModel.SetMotionWeight(0, 1.0f);
                    atn::eff::nbEffGroup(&mBs007aEfp, 0);
                    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                                  atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f);
                    mWarpAfterDamage = 0;
                } else {
                    mActionMode = ACTION_MODE_FIELD_START;
                    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.2f, 1);
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotionSpeed(0, 1.0f);
                    mFieldActive = 0;
                }
                Update();
                UpdateStatus();
            } else {
                ExecuteChara();
            }
            break;
    }
    UpdateField();
}

void EnemyFieldMagician::UpdateField() {
    if (mFieldActive && mWeakFieldTimer > 0) {
        mWeakFieldTimer--;
        if (mWeakFieldTimer == 0) {
            SetFieldColli(true, false);
            atn::EffectManager::instance_->GroupClear(mFieldEfps, 0, 1);
            PlayFieldEfp(3);
            atn::SE::Play(sFieldSounds[0], mPosition, 1.0f, 0, -1);
            StopFieldSound();
        }
    }
    for (int i = 0; i < 2; i++) {
        if ((mFieldColli[i].GetFlags() & atn::ColliBase::FLAG_ACTIVE) == atn::ColliBase::FLAG_ACTIVE) {
            atn::Matrix3x4 matrix = mModel.GetMatrix();
            matrix.Translate(0.0f, 15.0f, 10.0f);
            mFieldColli[i].SetMatrix(matrix);
        }
    }
}

void EnemyFieldMagician::UpdateFieldStart() {
    mFieldTimer = 0;
    if (mModel.GetMotionFrame(0) > 5.0f && mModel.GetMotionFrame(0) < 20.0f) {
        mPosition.y += 1.5f * atn::RenderConfig::instance_->GetFrameStep();
    }
    if (!mFieldActive && mModel.GetMotionFrame(0) >= 20.0f) {
        SetFieldColli(true, false);
        PlayFieldEfp(0);
        atn::SE::Play(sFieldSounds[0], mPosition, 1.0f, 0, -1);
        StopFieldSound();
        mFieldActive = 1;
        mWeakFieldTimer = 0;
        SetLocalFlagOnce(mFieldExecuteLocalFlag);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mActionMode = ACTION_MODE_FIELD;
        mModel.SetMotion(0, MOTION_ID::CH_SK01B, 1.0f, 1, 0, 0.1f, 1);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotionWeight(0, 1.0f);
    }
}

void EnemyFieldMagician::AppearAtNextPoint() {
    mActionMode = ACTION_MODE_APPEAR;
    mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotionWeight(0, 1.0f);
    if (mWarpPoints.empty()) {
        mPosition = mSetPoint->mPosition;
        mRotation.y = mSetPoint->mRotationY;
    } else {
        const gs::WarpPoint* point = mWarpPoints[mWarpPointIndex];
        mPosition = point->mPosition;
        mRotation.y = point->mRotationY;
        if (mWarpPointLoop) {
            mWarpPointIndex = (mWarpPointIndex + 1) % mWarpPoints.size();
        } else if (mWarpPointIndex + 1 < (int)mWarpPoints.size()) {
            mWarpPointIndex++;
        }
    }
    atn::eff::nbEffGroup(&mBs007aEfp, 0);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
}

void EnemyFieldMagician::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_WARP || mActionMode == ACTION_MODE_APPEAR) {
        info.mHitEffectType = -1;
        info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
        info.mIsPopupShown = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        return;
    }
    if (info.mSkill->mId >= db::SKILL_ID_GATHERING_CHAIN_SHOT_1 &&
        info.mSkill->mId <= db::SKILL_ID_GATHERING_CHAIN_SHOT_3) {
        return;
    }
    if (mFieldActive && info.mAttacker != 0) {
        if (info.mKind == AttackInfo::KIND_ATTACK) {
            atn::Vector3 start = info.mAttacker->GetPosition();
            atn::Vector3 end = mPosition;
            start.y += 10.0f;
            end.y += 10.0f;
            atn::Segment segment;
            segment.mStart = start;
            segment.mEnd = end;
            atn::ColliResult* entries = atn::ColliList::instance_->GetEntries();
            if (mFieldColli[0].CollideSegment(entries, 0x100, &segment, 0, 0)) {
                CharaTask* attacker = info.mAttacker;
                if (attacker->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
                    switch (attacker->GetCtrlModeSub()) {
                        case CTRL_SUB_ATTACK:
                        case CTRL_SUB_ATTACK_NEXT:
                        case CTRL_SUB_MULTI_ATTACK:
                            attacker->StartGuarded(0);
                            break;
                    }
                }
                info.mHitEffectType = -1;
                info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
                info.mIsPopupShown = 0;
                info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEx(&mBu040g01Eff, &entries[0].mContact, &mRotation, 1.0f);
                return;
            }
        } else if (info.mKind == AttackInfo::KIND_EXPLOSION) {
            atn::Vector3 direction = info.mDirection;
            direction.y = 0.0f;
            direction.Normalize();
            if (direction.Dot(-GetDirection()) >= 0.0f) {
                bool weak = mWeakFieldTimer > 0;
                bool damage = false;
                if (info.mSkill->mType == db::Skill::TYPE_MAGIC &&
                    info.mSkill->mAttributes[db::SkillBase::ELEMENT_WIND] < 0.1f) {
                    SetFieldColli(false, true);
                    mWeakFieldTimer = mFieldWeakTime;
                    info.mIsPopupShown = 0;
                    atn::EffectManager::instance_->GroupClear(mFieldEfps, 0, 1);
                    PlayFieldEfp(1);
                    if (atn::SoundManager::instance_ != 0) {
                        atn::SoundManager::instance_->mNextOwner = this;
                        atn::SE::Play(sFieldSounds[1], mPosition, 1.0f, 0, -1);
                        atn::SoundManager::instance_->mNextOwner = 0;
                    }
                    SetLocalFlagOnce(mFieldWeakLocalFlag);
                }
                if (weak && info.mSkill->mType == db::Skill::TYPE_ATTACK) {
                    damage = true;
                }
                if (!damage) {
                    return;
                }
            }
        }
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void EnemyFieldMagician::DamagedSub(AttackInfo& info) {
    BattleCharaTask::DamagedSub(info);
    if (mFieldActive || mActionMode == ACTION_MODE_FIELD_START) {
        if (mActionMode >= ACTION_MODE_FIELD_START) {
            if (mActionMode == ACTION_MODE_FIELD && mCtrlMode == CONTROL_MODE_PROGRAM &&
                mCtrlModeSub == CTRL_SUB_DAMAGE) {
                if (info.mForce.GetSquareLength() < 16.0f) {
                    if (info.mForce.GetSquareLength() < 0.00001f) {
                        info.mForce = -GetDirection();
                    } else {
                        info.mForce.Normalize();
                    }
                    info.mForce *= 4.0f;
                }
                StartKnockdown(info.mForce, -1, 0);
            }
            mActionMode = ACTION_MODE_NORMAL;
        }
        if (mFieldActive) {
            atn::EffectManager::instance_->GroupClear(mFieldEfps, 0, 0);
            PlayFieldEfp(2);
            atn::SE::Play(sFieldSounds[2], mPosition, 1.0f, 0, -1);
            StopFieldSound();
            SetFieldColli(false, false);
            mFieldActive = 0;
            SetLocalFlagOnce(mFieldBreakLocalFlag);
        }
    }
    mWarpAfterDamage = 1;
}

bool EnemyFieldMagician::IsEnableKyoro() const {
    return false;
}

