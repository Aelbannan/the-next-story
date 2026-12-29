#include "Em301LShade.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "FriendManager.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "atn/ColliBase.h"
#include "atn/Color.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "atn/static_vector.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em301LShade::SetAction(int mode) {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em301LShade::StartMotion(int motionNo, int loop) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

// Which part of the living players is near.
inline float Em301LShade::GetNearPlayerRate() const {
    float radius = 38.0f * mScale.x;
    atn::Vector3 position = mPosition;
    position.y += 13.0f * mScale.x;
    int near = 0;
    int all = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsDead()) {
            all++;
            if ((player->mPosition - position).GetSquareLength() < radius * radius) {
                near++;
            }
        }
    }
    return (float)near / all;
}

inline void Em301LShade::StartShades() {
    atn::eff::nbEffGroup(this, 11);
    atn::EffectManager::instance_->PlayEfp(mSk012aEfp, &mModel, 1.0f);
    SetAction(ACTION_MODE_SHADES_ATTACK);
    StartMotion(MOTION_ID::CH_SK02A, 0);
    GameTask::instance_->SetLocalFlag(50, 2);
    mShadesStarted = 1;
}

inline void Em301LShade::StartDisappear() {
    atn::eff::nbEffGroup(this, 21);
    atn::EffectManager::instance_->PlayEfp(mUc020aEfp, &mModel, 1.0f);
    SetAction(ACTION_MODE_DISAPPEAR);
}

inline void Em301LShade::StartAbsorb() {
    if (CollectAbsorbTargets()) {
        atn::eff::nbEffGroup(this, 13);
        atn::EffectManager::instance_->PlayEfp(mSk013aEfp, &mModel, 1.0f);
        SetAction(ACTION_MODE_ABSORB);
        StartMotion(MOTION_ID::CH_DMA00, 1);
        GameTask::instance_->SetLocalFlag(50, 3);
    }
    mBattleState = BATTLE_STATE_FIGHT;
    mBattleStateTimer = 0;
    mSinceAttackTimer = 0;
}

inline void Em301LShade::UpdateSwing() {
    const db::Skill* skill = db::GetSkill(mSwingSkillId);
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAction(ACTION_MODE_NORMAL);
    }
    if ((65.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 80.0f) ||
        (115.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 130.0f)) {
        CalcBaseMatrix();
        atn::Vector3 position = mPosition;
        position.y += 13.0f * mScale.x;
        BattleTask::Order()->Explode(this, skill, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

inline void Em301LShade::MoveWait() {
    atn::Vector3 rotation = mRotation;
    float speed = 0.0f;
    float rate = 1.0f;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

inline void Em301LShade::UpdateWait() {
    SetControlMode(CONTROL_MODE_ACTION);
    MoveWait();
    UpdatePhase();
}

Em301LShade::Em301LShade(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mBigShade(0),
      mAppearPointIndex(0),
      mPhase(0),
      mBattleState(BATTLE_STATE_FIGHT),
      mBattleStateTimer(0),
      mActionTimer(0),
      mDamagedCount(0),
      mDamagedCountMax(10),
      mStateEndTimer(0),
      mStateEndTime(900),
      mAttackCount(0),
      mSinceAttackTimer(0),
      mUnk1504(0),
      mEndBattleState(0),
      mUnk150C(0),
      mIsFirstCall(1),
      mSwingSkillId(db::SKILL_ID_LESSER_SHADE_SWING),
      mShadesSkillId(db::SKILL_ID_LESSER_SHADE_SHADES),
      mShadesStarted(0),
      mAbsorbCount(0),
      mAbsorbRate(0.5f),
      mAbsorbSubtractRate(0.1f),
      mAbsorbMinRate(0.05f),
      mAbsorbHeadPosition(0.0f, 0.0f, 0.0f),
      mDeadType(0),
      mDeadCamera(2.0f, 45.0f, 33.0f),
      mHidden(0),
      mVulnerableTimer(0),
      mWeakStateTimer(0),
      mTarget(0),
      mFirstReinforce(1),
      mFirstAppearNumber(0),
      mUnk16AC(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    Event::String path("database/chara/special/");
    Event::String name("db_em301_00_00.csv");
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
    mSk006aEfp.LoadRequest("/effect/ef_sk006a.efp");
    mSk006cEfp.LoadRequest("/effect/ef_sk006c.efp");
    mSk012aEfp.LoadRequest("/effect/ef_sk012a.efp");
    mSk012cEfp.LoadRequest("/effect/ef_sk012c.efp");
    mMb001bEff.LoadRequest("/effect/ef_mb001b.eff");
    mSk013aEfp.LoadRequest("/effect/ef_sk013a.efp");
    mSk013dEfp.LoadRequest("/effect/ef_sk013d.efp");
    mSk013cEfp.LoadRequest("/effect/ef_sk013c.efp");
    mUc020dEfp.LoadRequest("/effect/ef_uc020d.efp");
    mUc020aEfp.LoadRequest("/effect/ef_uc020a.efp");
    mUc015Efp.LoadRequest("/effect/ef_uc015.efp");
    mBd013Efp.LoadRequest("ef_bd013.efp");
    mMagicEfps[0].LoadRequest("ef_uc063.efp");
    mMagicEfps[1].LoadRequest("ef_uc064.efp");
    mAbsorbCharas.clear();
    mAppearPoint.clear();
    mReinforcePoint.clear();
    mReinforceChara.clear();
}

bool Em301LShade::Query() {
    if (!(IsLoading() || mSk006aEfp.IsLoading() || mSk006cEfp.IsLoading() || mSk012aEfp.IsLoading() ||
          mSk012cEfp.IsLoading() || mMb001bEff.IsLoading() || mSk013aEfp.IsLoading() || mSk013dEfp.IsLoading() ||
          mSk013cEfp.IsLoading() || mUc020dEfp.IsLoading() || mUc020aEfp.IsLoading() || mUc015Efp.IsLoading() ||
          mBd013Efp.IsLoading() || mMagicEfps[0].IsLoading() || mMagicEfps[1].IsLoading() || mParamFile.IsLoading())) {
        if (mParamFile.GetBuffer() != 0 && GameTask::Order() != 0 && GameTask::Order()->GetCurrentScene() != 0) {
            unsigned int size = mParamFile.GetSize();
            atn::Csv csv(mParamFile.GetBuffer(), size);
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "appear_point") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mAppearPoint.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "first_appear_number") == 0) {
                    mFirstAppearNumber = atn::atoi(csv.GetNextCell());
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
                } else if (strcmp(cell, "absorb_rate") == 0) {
                    mAbsorbRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "absorb_subtract_rate") == 0) {
                    mAbsorbSubtractRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "absorb_min_rate") == 0) {
                    mAbsorbMinRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "swing_skill_id") == 0) {
                    mSwingSkillId = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "shades_skill_id") == 0) {
                    mShadesSkillId = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "damaged_count_max") == 0) {
                    mDamagedCountMax = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "head_objectlock_notify_flag") == 0) {
                    ReadEventFlag(mHeadPoint.mAimFlag, csv);
                } else if (strcmp(cell, "disappear_notify_flag") == 0) {
                    ReadEventFlag(mDisappearNotifyFlag, csv);
                } else if (strcmp(cell, "hit_magic_notify_flag") == 0) {
                    ReadEventFlag(mHitMagicNotifyFlag, csv);
                } else if (strcmp(cell, "attack_miss_notify_flag") == 0) {
                    ReadEventFlag(mAttackMissNotifyFlag, csv);
                } else if (strcmp(cell, "friend_shade_notify_flag") == 0) {
                    ReadEventFlag(mFriendShadeNotifyFlag, csv);
                } else if (strcmp(cell, "absorb_notify_flag") == 0) {
                    ReadEventFlag(mAbsorbNotifyFlag, csv);
                } else if (strcmp(cell, "reinforce_notify_flag") == 0) {
                    ReadEventFlag(mReinforceNotifyFlag, csv);
                } else if (strcmp(cell, "big_shade") == 0) {
                    mBigShade = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "dead_type") == 0) {
                    mDeadType = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "dead_camera") == 0) {
                    mDeadCamera.x = atn::atof(csv.GetNextCell());
                    mDeadCamera.y = atn::atof(csv.GetNextCell());
                    mDeadCamera.z = atn::atof(csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
        mStatus.mImmuneCondition |= CharaStatus::COND_GUARD_BREAK;
        if (mHeadPoint.mAimFlag.IsAssigned()) {
            mHeadPoint.mMatrix = mModel.GetNodeMatrix("head");
            mHeadPoint.mRadius = 5.0f;
            mHeadPoint.mEnable = true;
        }
        mAppearPointIndex = mFirstAppearNumber;
        return true;
    }
    return false;
}

void Em301LShade::Execute() {
    if (mActionMode != ACTION_MODE_SHADES_ATTACK) {
        mTarget = mAIData.mTarget;
    }
    if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        mActionTimer++;
        if (mActionMode == ACTION_MODE_DISAPPEAR) {
            UpdateDisappear();
        }
        if (mActionMode == ACTION_MODE_NORMAL && mBattleState == BATTLE_STATE_HIDDEN) {
            UpdatePhase();
        }
    } else {
        mActionTimer++;
        switch (mActionMode) {
        case ACTION_MODE_APPEAR:
            if (mActionTimer == 60) {
                PlayModelEfp();
                mVulnerableTimer = 0;
                mWeakStateTimer = 0;
                mHidden = 0;
            }
            if (mActionTimer > 90) {
                SetAction(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_DISAPPEAR:
            UpdateDisappear();
            break;
        case ACTION_MODE_SHADES_ATTACK:
            UpdateShadesAttack();
            break;
        case ACTION_MODE_ABSORB:
            UpdateAbsorb();
            break;
        case ACTION_MODE_SWING:
            UpdateSwing();
            break;
        case ACTION_MODE_ROAR:
            UpdateRoar();
            break;
        case ACTION_MODE_CALL_ENEMIES:
            UpdateCallEnemies();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        default:
            UpdateWait();
            break;
        }
    }
    if (mBigShade != 0 && mTarget != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (map != 0) {
            int cameraId = mBattleState == BATTLE_STATE_HIDDEN ? 0 : 1;
            if (cameraId != map->GetCameraId()) {
                map->SetCameraId(cameraId, 20, -1, 0);
                map->SetDefaultCameraId(cameraId);
            }
        }
    }
    mSinceAttackTimer++;
    if (IsWeak()) {
        mVulnerableTimer--;
        mWeakStateTimer--;
        mWeakStateTimer = MIN(mWeakStateTimer, mVulnerableTimer);
        if (mVulnerableTimer <= 0) {
            // BUG: the group is mMagicEfps for both types, so the effect of MAGIC_TYPE_FOREST stays.
            atn::EffectManager::instance_->GroupClear(&mMagicEfps[mMagicType], 0, 1);
            PlayModelEfp();
        }
        if (mWeakStateTimer <= 0) {
            mEndBattleState = 1;
        }
        // The color of the body moves to that of the magic: fire is red, forest green.
        atn::Color color = atn::Color(mModel.FindMaterial("em301_inner")->GetMatColor());
        int type = mMagicType;
        color.r = type == 0 ? MIN(1.0f, 0.02f + color.r) : MIN(0.05f, 0.005f + color.r);
        color.g = type == 0 ? MIN(0.5f, 0.01f + color.g) : MIN(0.2f, 0.01f + color.g);
        mModel.FindMaterial("em301_inner")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em301_inner")->mAmbColor = atn::ToGXColor(color * 0.5f);
        color = atn::Color(mModel.FindMaterial("em301_outer")->GetMatColor());
        type = mMagicType;
        color.r = type == 0 ? MIN(1.0f, 0.02f + color.r) : MIN(0.05f, 0.005f + color.r);
        color.g = type == 0 ? MIN(0.5f, 0.01f + color.g) : MIN(0.2f, 0.01f + color.g);
        mModel.FindMaterial("em301_outer")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em301_outer")->mAmbColor = atn::ToGXColor(color * 0.5f);
    } else if (mActionMode == ACTION_MODE_DEAD) {
        atn::Color color = atn::Color(mModel.FindMaterial("em301_inner")->GetMatColor());
        int type = mDeadType;
        color.r = type == 0 ? MIN(1.0f, 0.02f + color.r) : MIN(0.05f, 0.005f + color.r);
        color.g = type == 0 ? MIN(0.5f, 0.01f + color.g) : MIN(0.2f, 0.01f + color.g);
        mModel.FindMaterial("em301_inner")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em301_inner")->mAmbColor = atn::ToGXColor(color * 0.5f);
        color = atn::Color(mModel.FindMaterial("em301_outer")->GetMatColor());
        type = mDeadType;
        color.r = type == 0 ? MIN(1.0f, 0.02f + color.r) : MIN(0.05f, 0.005f + color.r);
        color.g = type == 0 ? MIN(0.5f, 0.01f + color.g) : MIN(0.2f, 0.01f + color.g);
        mModel.FindMaterial("em301_outer")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em301_outer")->mAmbColor = atn::ToGXColor(color * 0.5f);
    } else {
        atn::Color color = atn::Color(mModel.FindMaterial("em301_inner")->GetMatColor());
        int type = mMagicType;
        color.r = type == 0 ? MAX(0.0f, color.r - 0.02f) : MAX(0.0f, color.r - 0.005f);
        color.g = type == 0 ? MAX(0.0f, color.g - 0.01f) : MAX(0.0f, color.g - 0.01f);
        mModel.FindMaterial("em301_inner")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em301_inner")->mAmbColor = atn::ToGXColor(color * 0.5f);
        color = atn::Color(mModel.FindMaterial("em301_outer")->GetMatColor());
        type = mMagicType;
        color.r = type == 0 ? MAX(0.0f, color.r - 0.02f) : MAX(0.0f, color.r - 0.005f);
        color.g = type == 0 ? MAX(0.0f, color.g - 0.01f) : MAX(0.0f, color.g - 0.01f);
        mModel.FindMaterial("em301_outer")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em301_outer")->mAmbColor = atn::ToGXColor(color * 0.5f);
        if (mActionMode != ACTION_MODE_APPEAR && mActionMode != ACTION_MODE_DISAPPEAR &&
            mActionMode != ACTION_MODE_ABSORB) {
            mStateEndTimer++;
            if (mStateEndTimer >= mStateEndTime) {
                mEndBattleState = 1;
            }
        }
    }
    if (mAppearPointIndex == -1) {
        mPosition = atn::constant::VEC3_ZERO;
        mPosition.y -= 10000.0f;
    } else {
        mPosition = mAppearPoint[mAppearPointIndex]->mPosition;
    }
    mPosition.y -= 13.0f * mScale.x;
    if (mTarget != 0) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        direction.y = 0.0f;
        direction.Normalize();
        atn::DirectionToRotation(direction);
        const float speed = (float)M_PI / 36.0f;
        float angle = atn::NormalizeAngle(direction.y - mRotation.y);
        if (fabsf(angle) > speed) {
            if (angle < 0.0f) {
                mRotation.y -= speed;
            } else {
                mRotation.y += speed;
            }
        } else {
            mRotation.y = direction.y;
        }
    }
    UpdateStatus();
    Update();
    BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(this);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        int index = hate->GetCharaIndex(player);
        if (!player->IsMainChara()) {
            hate->mHateRate[index] = 0.0f;
        } else {
            hate->mHateRate[index] = 1.0f;
        }
    }
    if (ShowTargetPoint(mHeadPoint)) {
        SetEventFlag(mHeadPoint.mAimFlag, 1);
        mHeadPoint.mEnable = false;
    }
    mUnk150C--;
}

void Em301LShade::Draw() {
    if (mHidden == 0) {
        DrawRegister();
    }
}

void Em301LShade::Damaged(AttackInfo& info, int unused) {
    if (info.mSkill->mId == db::SKILL_ID_DEBUG_KILL) {
        ApplyDamage(info);
        DamagedSub(info);
        return;
    }
    if (mBattleState != BATTLE_STATE_FIGHT || mActionMode == ACTION_MODE_ABSORB || mActionMode == ACTION_MODE_APPEAR ||
        mActionMode == ACTION_MODE_DISAPPEAR || mActionMode == ACTION_MODE_CALL_ENEMIES) {
        info.mResult.mAmount = 0;
        info.mIsPopupShown = 1;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mIsHateAdded = 0;
        return;
    }
    if (info.mSkill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f) {
        if (mVulnerableTimer <= 0) {
            mMagicType = MAGIC_TYPE_FIRE;
            StopModelEfp(1);
            atn::EffectManager::instance_->GroupClear(mMagicEfps, 0, 1);
            atn::eff::nbEffGroup(mMagicEfps, 0);
            atn::EffectManager::instance_->PlayEfp(mMagicEfps[mMagicType], &mModel, 1.0f);
            mWeakStateTimer = 300;
            if (mHitMagicNotifyFlag.mType >= 0 && GetEventFlag(mHitMagicNotifyFlag) == 0) {
                SetEventFlag(mHitMagicNotifyFlag, 1);
            }
        }
        mVulnerableTimer = 450;
    } else if (info.mSkill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
        if (mVulnerableTimer <= 0) {
            mMagicType = MAGIC_TYPE_FOREST;
            StopModelEfp(1);
            atn::EffectManager::instance_->GroupClear(mMagicEfps, 0, 1);
            atn::eff::nbEffGroup(mMagicEfps, 0);
            atn::EffectManager::instance_->PlayEfp(mMagicEfps[mMagicType], &mModel, 1.0f);
            mWeakStateTimer = 300;
            if (mHitMagicNotifyFlag.mType >= 0 && GetEventFlag(mHitMagicNotifyFlag) == 0) {
                SetEventFlag(mHitMagicNotifyFlag, 1);
            }
        }
        mVulnerableTimer = 450;
    }
    int isHit = 0;
    if (mVulnerableTimer > 0) {
        isHit = 1;
        if (GameTask::instance_->GetCurrentMap()->GetMapId() == db::DUNGEON_SARMANDLE_TAVERN &&
            info.mSkill->mType == db::Skill::TYPE_ATTACK && GameTask::instance_->GetLocalFlag(110) == 0) {
            GameTask::instance_->SetLocalFlag(110, 1);
        }
    }
    if (isHit == 0) {
        for (int i = 0; i < 7; i++) {
            if (info.mSkill->mAttributes[i] > 0.01f) {
                isHit = 1;
                break;
            }
        }
    }
    if (isHit == 0 && info.mAttacker != 0 && info.mSkill->mType == db::Skill::TYPE_ATTACK &&
        info.mAttacker->HasSwordArms()) {
        unsigned int attribute = info.mAttacker->GetBufferedSkillFlags();
        if ((attribute & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE ||
            (attribute & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE ||
            (attribute & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY ||
            (attribute & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST) {
            isHit = 1;
        }
    }
    if (isHit == 0) {
        info.mResult.mAmount = 0;
        info.mIsPopupShown = 1;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mIsHateAdded = 0;
        if (mAttackMissNotifyFlag.mType >= 0 && GetEventFlag(mAttackMissNotifyFlag) == 0) {
            SetEventFlag(mAttackMissNotifyFlag, 1);
        }
    } else {
        atn::Vector3 position = info.mHitPosition;
        info.mHitPosition = mDamageSpheres[info.mDamageSphereNo].mPosition;
        info.mHitPosition += info.mDirection * mDamageSpheres[info.mDamageSphereNo].mRadius;
        info.mHitPosition.y += mDamageSpheres[info.mDamageSphereNo].mRadius;
        info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
        info.mForce *= 0.0f;
        ApplyDamage(info);
        DamagedSub(info);
        info.mHitPosition = position;
    }
}

void Em301LShade::DamagedSub(AttackInfo& info) {
    mDamagedCount++;
    if (IsDead()) {
        StartDeath();
    }
}

void Em301LShade::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += 13.0f * mScale.x + sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    sphere.mPosition.y += 3.0f;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em301LShade::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        mDamageSpheres[0].mPosition = mPosition + mColliOffset;
        mDamageSpheres[0].mPosition.y += 13.0f * mScale.x + mDamageSpheres[0].mRadius;
        mDamageSpheres[1].mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
        mDamageSpheres[1].mPosition.y += 3.0f;
    }
}

void Em301LShade::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

atn::Vector3 Em301LShade::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind != 0) {
        position = mModel.GetNodeMatrix("spine")->GetTranslation();
    }
    return position;
}

void Em301LShade::UpdatePhase() {
    if (mPhase == 0) {
        switch (mBattleState) {
        case BATTLE_STATE_APPEAR:
            if (mBattleStateTimer == 0) {
                AppearAtPoint(mFirstAppearNumber);
            }
            if (mBattleStateTimer == 1) {
                StartAbsorb();
                return;
            }
            break;
        case BATTLE_STATE_FIGHT:
            if (!SelectAttack()) {
                return;
            }
            break;
        case BATTLE_STATE_CALL_ENEMIES:
            if (mBattleStateTimer == 0) {
                mCallKind = CALL_KIND_QUARK;
                SetAction(ACTION_MODE_CALL_ENEMIES);
                mModel.ClearMotion(0, 0.0f);
                StartMotion(MOTION_ID::CH_SK04A, 0);
                mVulnerableTimer = 0;
                mWeakStateTimer = 0;
            }
            if (mBattleStateTimer == 1) {
                mBattleState = BATTLE_STATE_HIDDEN;
                mBattleStateTimer = 0;
                return;
            }
            break;
        case BATTLE_STATE_HIDDEN:
            if (!UpdateHiddenWait()) {
                mPhase = 1;
                return;
            }
            break;
        }
    } else if (mPhase == 1) {
        switch (mBattleState) {
        case BATTLE_STATE_APPEAR:
            if (mBattleStateTimer == 0) {
                AppearAtPoint(rand() % mAppearPoint.size());
            }
            if (mBattleStateTimer == 1) {
                StartAbsorb();
                return;
            }
            break;
        case BATTLE_STATE_FIGHT:
            if (!SelectAttack()) {
                return;
            }
            break;
        case BATTLE_STATE_CALL_ENEMIES:
            if (mBattleStateTimer == 0) {
                mCallKind = CALL_KIND_REINFORCE;
                SetAction(ACTION_MODE_CALL_ENEMIES);
                mModel.ClearMotion(0, 0.0f);
                StartMotion(MOTION_ID::CH_SK04A, 0);
                mVulnerableTimer = 0;
                mWeakStateTimer = 0;
            }
            if (mBattleStateTimer == 1) {
                mBattleState = BATTLE_STATE_HIDDEN;
                mBattleStateTimer = 0;
                return;
            }
            break;
        case BATTLE_STATE_HIDDEN:
            if (!UpdateHiddenWait()) {
                mPhase = 2;
                return;
            }
            break;
        }
    } else if (mPhase == 2) {
        switch (mBattleState) {
        case BATTLE_STATE_APPEAR:
            if (mBattleStateTimer == 0) {
                AppearAtPoint(mFirstAppearNumber);
            }
            if (mBattleStateTimer == 1) {
                StartAbsorb();
                return;
            }
            break;
        case BATTLE_STATE_FIGHT:
            if (!SelectAttack()) {
                return;
            }
            break;
        case BATTLE_STATE_CALL_ENEMIES:
            if (mBattleStateTimer == 0) {
                mCallKind = CALL_KIND_PLAYERS;
                SetAction(ACTION_MODE_CALL_ENEMIES);
                mModel.ClearMotion(0, 0.0f);
                StartMotion(MOTION_ID::CH_SK04A, 0);
                mVulnerableTimer = 0;
                mWeakStateTimer = 0;
            }
            if (mBattleStateTimer == 1) {
                mBattleState = BATTLE_STATE_HIDDEN;
                mBattleStateTimer = 0;
                return;
            }
            break;
        case BATTLE_STATE_HIDDEN:
            if (!UpdateHiddenWait()) {
                mPhase = 3;
                return;
            }
            break;
        }
    } else if (mPhase == 3) {
        switch (mBattleState) {
        case BATTLE_STATE_APPEAR:
            if (mBattleStateTimer == 0) {
                AppearAtPoint(rand() % mAppearPoint.size());
            }
            if (mBattleStateTimer == 1) {
                StartAbsorb();
                return;
            }
            break;
        case BATTLE_STATE_FIGHT:
            if (!SelectAttack()) {
                return;
            }
            break;
        case BATTLE_STATE_CALL_ENEMIES:
            if (mBattleStateTimer == 0) {
                mCallKind = CALL_KIND_PLAYERS;
                SetAction(ACTION_MODE_CALL_ENEMIES);
                mModel.ClearMotion(0, 0.0f);
                StartMotion(MOTION_ID::CH_SK04A, 0);
                mVulnerableTimer = 0;
                mWeakStateTimer = 0;
            }
            if (mBattleStateTimer == 1) {
                mBattleState = BATTLE_STATE_HIDDEN;
                mBattleStateTimer = 0;
                return;
            }
            break;
        case BATTLE_STATE_HIDDEN:
            if (!UpdateHiddenWait()) {
                mPhase = 2;
                return;
            }
            break;
        }
    }
    mBattleStateTimer++;
}

int Em301LShade::SelectAttack() {
    if (mBattleStateTimer == 0) {
        mDamagedCount = 0;
    }
    if (mDamagedCount > mDamagedCountMax || mEndBattleState != 0) {
        mDamagedCount = 0;
        mBattleState = BATTLE_STATE_CALL_ENEMIES;
        mBattleStateTimer = 0;
        mStateEndTimer = 0;
        return 0;
    }
    if (mSinceAttackTimer > 0) {
        if (mAttackCount >= 2) {
            SetAction(ACTION_MODE_ROAR);
            mModel.ClearMotion(0, 0.0f);
            StartMotion(MOTION_ID::CH_WTN01, 0);
            mAttackCount = 0;
        } else {
            if (GetNearPlayerRate() >= 0.4f) {
                SetAction(ACTION_MODE_SWING);
                mModel.ClearMotion(0, 0.0f);
                StartMotion(MOTION_ID::CH_SK03A, 0);
                wchar_t text[256];
                memset(text, 0, sizeof(text));
                const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_SWING);
                atn::swprintf(text, format, mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
            } else {
                StartShades();
            }
            mAttackCount++;
        }
        mSinceAttackTimer = 0;
    }
    return 1;
}

int Em301LShade::UpdateHiddenWait() {
    if (mAIData.mBattleMode == 1) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            player->GetAIData()->mTarget = 0;
            player->GetAIData()->mPrevTarget = 0;
            BattleTask::instance_->UpdateTarget(player);
            if (IsAttackMagic(player->GetSkill())) {
                player->ChangeChantSkill(player->GetSkill(), player->GetAIData()->mTarget);
            }
        }
    }
    mAIData.mBattleMode = 0;
    mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    if (mBattleStateTimer == 0) {
        StartDisappear();
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_INVISIBLE);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
    if (mBattleStateTimer < 390 && IsAllShadesDead()) {
        mBattleStateTimer = 390;
    }
    if (mBattleStateTimer > 450) {
        mAIData.mBattleMode = 1;
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
        mBattleState = BATTLE_STATE_APPEAR;
        mBattleStateTimer = 0;
        return 0;
    }
    return 1;
}

void Em301LShade::UpdateDisappear() {
    if (mActionTimer == 30) {
        StopModelEfp(1);
        atn::EffectManager::instance_->GroupClear(mMagicEfps, 0, 1);
        for (int i = 0; i < 32; i++) {
            SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
            if (effect->IsActive() && (effect->mOwner == 0 || !effect->mOwner->IsEnemy())) {
                effect->Finish();
            }
        }
        mHidden = 1;
    }
    if (mActionTimer > 60) {
        mAppearPointIndex = -1;
        SetAction(ACTION_MODE_NORMAL);
        if (mDisappearNotifyFlag.mType >= 0) {
            SetEventFlag(mDisappearNotifyFlag, 1);
        }
    }
}

void Em301LShade::UpdateShadesAttack() {
    const db::Skill* skill = db::GetSkill(mShadesSkillId);
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAction(ACTION_MODE_NORMAL);
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    if (mActionTimer == 15) {
        mAttackPosition = mTarget->GetPosition();
        mAttackPosition.y += 1.0f;
        atn::Vector3 end = mAttackPosition;
        end.y -= 100.0f;
        atn::ColliResult entry;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, mAttackPosition, end, atn::ColliList::QUERY_NO_CHARA,
                                                          0, 0)) {
            mAttackPosition = entry.mPosition;
        }
        mAttackPosition += mTarget->GetDirection();
        atn::eff::nbEffGroup(this, 10);
        atn::EffectManager::instance_->PlayEfp(mSk012cEfp, mAttackPosition, atn::constant::VEC3_ZERO, 1.0f);
    }
    if (mActionTimer == 65) {
        BattleTask::instance_->Explode(this, skill, mHitId, mAttackPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_SHADETH_SHOOT);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
        atn::SE::Play("SE_EM301_002", mAttackPosition, 1.0f, 0, -1);
    }
}

void Em301LShade::UpdateAbsorb() {
    if (mActionTimer == 10) {
        mAbsorbHeadPosition = GetModel()->GetNodeMatrix("head")->GetTranslation();
        atn::eff::nbEffGroup(this, 12);
        for (unsigned int i = 0; i < mAbsorbCharas.size(); i++) {
            mAbsorbCharas[i].mStartPosition =
                mAbsorbCharas[i].mChara->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            mAbsorbCharas[i].mPosition = mAbsorbCharas[i].mStartPosition;
            atn::EffectManager::instance_->PlayEx(&mMb001bEff, -1, 6, &mAbsorbCharas[i].mPosition, 0, 0, 1.0f, 0, 0, -1,
                                                  1);
            atn::EffectManager::instance_->PlayEfp(mSk013cEfp, mAbsorbCharas[i].mChara->GetModel(), 1.0f);
        }
    }
    if (mActionTimer == 25) {
        atn::eff::nbEffGroup(this, 15);
        atn::EffectManager::instance_->PlayEfp(mSk013dEfp, &mModel, 1.0f);
    }
    if (GetActionTimer() > 20 && GetActionTimer() <= 90) {
        float rate = (GetActionTimer() - 20) / 70.0f;
            for (unsigned int i = 0; i < mAbsorbCharas.size(); i++) {
                mAbsorbCharas[i].mPosition = mAbsorbHeadPosition * (rate * rate) +
                                             mAbsorbCharas[i].mStartPosition * (1.0f - rate * rate);
                mAbsorbCharas[i].mPosition.y = mAbsorbHeadPosition.y * rate +
                                               (1.0f - rate) * mAbsorbCharas[i].mStartPosition.y;
            }
    }
    if (mActionTimer > 100) {
        atn::EffectManager::instance_->GroupClear(this, 12, 0);
        int total = 0;
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        for (unsigned int i = 0; i < mAbsorbCharas.size(); i++) {
            CharaTask* chara = mAbsorbCharas[i].mChara;
            float rate = MAX(mAbsorbMinRate, mAbsorbRate - mAbsorbSubtractRate * mAbsorbCount);
            total -= (int)(chara->mStatus.mHP * rate) + 1;
            int damage = (int)chara->mStatus.mHP + 1;
            result.mAmount = damage;
            chara->mStatus.ApplyDamage(damage, 0, 0);
            BattleTask::Order()->PopupDamage(result, chara->GetPopupDefaultPos(), this, chara, 0, 0);
            BattleTask::instance_->StopBetrayEfp(chara->GetModel());
            atn::Vector3 direction;
            // BUG: takes the rotation of the character for a direction and the result for one too.
            direction = atn::GetRotationFromDirection(chara->GetRotation()) * -1.0f;
            direction.y = 0.0f;
            direction.Normalize();
            direction *= 0.01f;
            chara->StartKnockdown(direction, -1, 0);
            chara->mLastAttacker = this;
        }
        if (total < 0) {
            result.mAmount = total;
            atn::Vector3 position = GetDamageSphere(0)->mPosition;
            position += atn::Vector3(0.0f, 15.0f, 0.0f);
            mStatus.ApplyDamage(total, 0, 0);
            BattleTask::instance_->PopupDamage(result, position, 0, this, 0, 0);
            mAbsorbCount++;
        }
        SetAction(ACTION_MODE_NORMAL);
        if (mAbsorbNotifyFlag.mType >= 0) {
            SetEventFlag(mAbsorbNotifyFlag, 1);
        }
        if (mShadesStarted != 0) {
            GameTask::instance_->SetLocalFlag(50, 2);
        } else {
            GameTask::instance_->SetLocalFlag(50, 1);
        }
    }
}

void Em301LShade::UpdateRoar() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAction(ACTION_MODE_NORMAL);
    }
    if (mActionTimer == 15) {
        GameTask::instance_->SetShake(25, 0.2f, 0.2f);
    }
    if (mActionTimer == 70) {
        GameTask::instance_->SetShake(40, 1.0f, 1.0f);
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->IsDead() && player->GetAIData()->mBattleMode == 1) {
                player->StartStaggerControl(40, 0);
            }
        }
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_SHOUT);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
}

void Em301LShade::UpdateCallEnemies() {
    if (mActionTimer == 55) {
        atn::Vector3 offset(0.0f, 13.0f * mScale.x, 0.0f);
        atn::eff::nbEffGroup(this, 101);
        atn::EffectManager::instance_->PlayEfp(mSk006aEfp, &mModel, offset, atn::constant::VEC3_ZERO, 1.0f);
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_MIST);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
    if (mActionTimer == 80) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            atn::eff::nbEffGroup(player, 1000);
            atn::EffectManager::instance_->PlayEfp(mSk006cEfp, player->GetModel(), 1.0f);
        }
    }
    if (mActionTimer > 120) {
        if (mIsFirstCall == 0) {
            ReviveReinforcements(3.0f * (1.0f - mStatus.mHP / mStatus.GetMaxHP()));
            if (mCallKind == CALL_KIND_REINFORCE && mReinforceNotifyFlag.mType >= 0) {
                SetEventFlag(mReinforceNotifyFlag, 1);
            }
        }
        ChangeFriendsToShades(mCallKind);
        mIsFirstCall = 0;
        SetAction(ACTION_MODE_NORMAL);
    }
}

void Em301LShade::ControlDead() {
    GameCamera::FixProgramParam param;
    param.mPosition = mDeadCamera;
    param.mTarget = mModel.GetNodeMatrix("head")->GetTranslation();
    param.mAngleOfView = (float)M_PI / 4.0f;
    param.mPlayerOffset = 0;
    GameTask::Order()->GetCamera().mFixProgramParam = param;
    atn::Vector3 direction = mDeadCamera - mPosition;
    direction.y = 0.0f;
    mRotation.y = atn::GetRotationFromDirection(direction).y;
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF, 0, 0);
        NotifyDefeat();
        mDeadDone = 1;
        Deactivate();
        GameCamera& camera = GameTask::instance_->GetCamera();
        camera.SetMode(camera.mMapMode);
        atn::RenderConfig::MBlur effect = atn::RenderConfig::instance_->GetMotionBlur();
        effect.mEnabled = 0;
        atn::RenderConfig::instance_->SetMotionBlur(effect);
        atn::RenderConfig* config = atn::RenderConfig::instance_;
        config->SetFrameStep(1.0f);
    }
}

void Em301LShade::AppearAtPoint(int no) {
    atn::eff::nbEffGroup(this, 20);
    atn::EffectManager::instance_->PlayEfp(mUc020dEfp, &mModel, 1.0f);
    SetAction(ACTION_MODE_APPEAR);
    if (no >= (int)mAppearPoint.size()) {
        mAppearPointIndex = mFirstAppearNumber;
    } else {
        mAppearPointIndex = no;
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_APPERE);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    mUnk1504 = 0;
    mEndBattleState = 0;
    mVulnerableTimer = 0;
    mWeakStateTimer = 0;
    mStateEndTimer = 0;
}

void Em301LShade::StartDeath() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.ClearMotion(0, 0.0f);
    StartMotion(MOTION_ID::CH_DDA00A, 0);
    atn::eff::nbEffGroup(this, 1000);
    if (mBigShade != 0) {
        atn::EffectManager::instance_->PlayEfp(mBd013Efp, &mModel, 1.0f);
    } else {
        atn::Vector3 offset(0.0f, 13.0f * mScale.x, 0.0f);
        atn::EffectManager::instance_->PlayEfp(mUc015Efp, &mModel, offset, atn::constant::VEC3_ZERO, mScale.x);
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle() && mType == TYPE_ENEMY) {
        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_DEAD, this, 0, 0);
    }
    AddDefeatExp();
    mVulnerableTimer = 0;
    mWeakStateTimer = 0;
    GameCamera::FixProgramParam param;
    param.mPosition = mDeadCamera;
    param.mTarget = mModel.GetNodeMatrix("head")->GetTranslation();
    param.mAngleOfView = 55.0f * (float)M_PI / 180.0f;
    param.mPlayerOffset = 0;
    GameTask::Order()->GetCamera().mFixProgramParam = param;
    GameTask::instance_->GetCamera().SetMode(GameCamera::MODE_19);
    atn::RenderConfig::MBlur effect = atn::RenderConfig::instance_->GetMotionBlur();
    effect.mEnabled = 1;
    atn::RenderConfig::instance_->SetMotionBlur(effect);
    atn::RenderConfig* config = atn::RenderConfig::instance_;
    config->SetFrameStep(0.5f);
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF, 1, 0);
    atn::Vector3 direction = param.mTarget - mPosition;
    direction.y = 0.0f;
    mRotation.y = atn::GetRotationFromDirection(direction).y;
}

void Em301LShade::ChangeFriendsToShades(int callKind) {
    int result = 0;
    switch (mCallKind) {
    case CALL_KIND_QUARK:
        for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
            if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
                if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_STONE) &&
                    !chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
                    chara->GetStatus()->SetCondition(CharaStatus::COND_SHADE, 0);
                    chara->StartShade(1);
                    result = 1;
                }
                break;
            }
        }
        break;
    case CALL_KIND_PLAYERS: {
        atn::static_vector<CharaTask*, 16> charas;
        for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
            if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE) &&
                !chara->GetStatus()->CheckCondition(CharaStatus::COND_STONE) &&
                chara->IsAlive() && chara->IsMainChara() &&
                (mBigShade == 0 || db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK ||
                 chara->GetStatus()->mLife > 1)) {
                charas.push_back(chara);
            }
        }
        int count = rand() % 3 + 1;
        if (mBigShade != 0) {
            count = rand() % 100 < 60;
        }
        for (int i = 0; i < count; i++) {
            if (charas.size() != 0) {
                int index = rand() % charas.size();
                charas[index]->GetStatus()->SetCondition(CharaStatus::COND_SHADE, 0);
                charas[index]->StartShade(1);
                charas.erase(charas.begin() + index);
                result = 1;
            }
        }
        break;
    }
    }
    if (result != 0 && mFriendShadeNotifyFlag.mType >= 0) {
        SetEventFlag(mFriendShadeNotifyFlag, 1);
    }
}

int Em301LShade::CollectAbsorbTargets() {
    mAbsorbCharas.clear();
    AbsorbChara element;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
            element.mChara = player;
            element.mStartPosition = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            element.mPosition = element.mStartPosition;
            mAbsorbCharas.push_back(element);
            player->StartAbsorbed();
        }
    }
    for (unsigned int i = 0; i < mReinforceChara.size(); i++) {
        CharaTask* chara = mReinforceChara[i];
        if (!chara->IsDead() && chara->GetAIData()->mBattleMode != 0) {
            element.mChara = chara;
            element.mStartPosition = chara->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            element.mPosition = element.mStartPosition;
            mAbsorbCharas.push_back(element);
            chara->StartAbsorbed();
        }
    }
    return mAbsorbCharas.size();
}

void Em301LShade::ReviveReinforcements(int phase) {
    if (!(0 <= phase && phase < 3)) {
        return;
    }
    int max = 2;
    if (mFirstReinforce != 0) {
        mFirstReinforce = 0;
        max = 4;
    }
    std::vector<CharaTask*> charas;
    charas.clear();
    for (unsigned int i = 0; i < max; i++) {
        if (mReinforceChara.size() <= i) {
            break;
        }
        charas.push_back(mReinforceChara[i]);
    }
    std::vector<const gs::WarpPoint*> points;
    points.clear();
    for (unsigned int i = 0; i < max; i++) {
        if (mReinforcePoint.size() <= i) {
            break;
        }
        points.push_back(mReinforcePoint[i]);
    }
    for (unsigned int i = 0; i < charas.size(); i++) {
        if (points.size() <= i) {
            break;
        }
        const gs::WarpPoint* point = points[i];
        CharaTask* chara = charas[i];
        BattleTask::instance_->StopBetrayEfp(chara->GetModel());
        BattleTask::instance_->PlayBetrayEfp(chara->GetModel(), chara->GetModel());
        atn::eff::nbEffGroup(chara, 1000);
        atn::EffectManager::instance_->PlayEfp(mSk006cEfp, chara->GetModel(), 1.0f);
        chara->SetDeadDone(0);
        chara->Activate();
        chara->ResumeTask();
        chara->GetStatus()->ResetHpMp();
        chara->StoreActionMode(ACTION_MODE_NORMAL);
        chara->GetAIData()->mBattleMode = 1;
        chara->ClearAiAction(0, 1, 1, 1);
        chara->SetPosition(point->mPosition);
        chara->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
        chara->Update();
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_LSHADE_SUMMON);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

int Em301LShade::IsAllShadesDead() {
    for (unsigned int i = 0; i < mReinforceChara.size(); i++) {
        CharaTask* chara = mReinforceChara[i];
        if (!chara->IsDead() && chara->GetAIData()->mBattleMode == 1) {
            return 0;
        }
    }
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
            chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
            return 0;
        }
    }
    return 1;
}
