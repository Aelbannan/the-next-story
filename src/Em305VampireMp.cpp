#include "Em305VampireMp.h"

#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "MP/Manager2.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em305VampireMp::Em305VampireMp(atn::Task* parent, const gs::NpcSetPoint* point)
    : Em305Vampire(parent, point), mSlowTimer(0) {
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
}

Em305VampireMp::~Em305VampireMp() {}

bool Em305VampireMp::Query() {
    if (!mUc031Efp.IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mUc007Efp.IsLoading() &&
        !mSk021aEfp.IsLoading() && !mSk025Efp.IsLoading() && !mParamFile.IsLoading() && !IsLoading()) {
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
                    for (int i = 0; i < 3; i++) {
                        mTackleSkills[i] = db::GetSkill(atoi(csv.GetNextCell()));
                    }
                } else if (strcmp(cell, "rolling_skill") == 0) {
                    for (int i = 0; i < 3; i++) {
                        mRollingSkills[i] = db::GetSkill(atoi(csv.GetNextCell()));
                    }
                } else if (strcmp(cell, "shine_skill") == 0) {
                    for (int i = 0; i < 3; i++) {
                        mShineSkills[i] = db::GetSkill(atoi(csv.GetNextCell()));
                    }
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLEEP | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO | CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        mNormalSpeedRate = 2.0f;
        return true;
    }
    return false;
}

void Em305VampireMp::Execute() {
    mTarget = mAIData.mTarget;
    if (!mRemote || !IsLiving()) {
        if (IsLiving() && mActionMode != ACTION_MODE_NORMAL && !CanFight()) {
            SetActionMode(ACTION_MODE_NORMAL);
        }
        if (mSlowTimer > 0) {
            mSlowTimer--;
        }
        float hpRate = mStatus.mHP / mStatus.GetMaxHP();
        if (hpRate < 0.5f) {
            mTackleSkill = mTackleSkills[2];
            mRollingSkill = mRollingSkills[2];
            mShineSkill = mShineSkills[2];
            mWeakenSpeedRate = 0.7f;
        } else if (hpRate < 0.8f) {
            mTackleSkill = mTackleSkills[1];
            mRollingSkill = mRollingSkills[1];
            mShineSkill = mShineSkills[1];
            mWeakenSpeedRate = 0.8f;
        } else {
            mTackleSkill = mTackleSkills[0];
            mRollingSkill = mRollingSkills[0];
            mShineSkill = mShineSkills[0];
            mWeakenSpeedRate = 1.0f;
        }
        if (mSlowTimer > 0) {
            mWeakenSpeedRate *= 0.3f;
        }
        UpdateActionMode();
    }
    if (mWeakenType == WEAKEN_NONE) {
        GameUI::instance_->AddBarrierCount(this, mSilverArrowCount - mSilverArrowHitCount, mSilverArrowCount, 0);
    }
    if (!IsLiving()) {
        mSoundEm305001.Stop(5, 0);
        mSoundEm305002.Stop(5, 0);
    } else {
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
    UpdateStatus();
    Update();
}

void Em305VampireMp::StartIdle() {
    StartNormal();
}

void Em305VampireMp::UpdateActionMode() {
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
    } else if (mTarget != 0) {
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
    mActionTimer++;
}

void Em305VampireMp::SetActionMode(int mode) {
    if (mAIData.mTarget != 0) {
        atn::Vector3 target = mAIData.mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        direction.Normalize();
        // BUG: tests mActionMode instead of the argument, which is not used.
        switch (mActionMode) {
            case ACTION_MODE_SHINE:
                StartShine();
                break;
            case ACTION_MODE_TACKLE:
                StartTackle();
                break;
            case ACTION_MODE_DOOR:
                break;
            case ACTION_MODE_WEAKEN:
                StartWeaken();
                break;
            case ACTION_MODE_ROLLING:
                StartRolling();
                break;
            case ACTION_MODE_DEAD:
                StartDeath();
                break;
            default:
                StartNormal();
                if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                    SelectAction();
                }
                break;
        }
    }
}

void Em305VampireMp::Draw() {
    if (mWeakenType != WEAKEN_NONE) {
        mModel.SetColor(mWeakenColor);
        mModel.SetNodeVisible("op_02_cloud", 0);
    } else {
        mModel.SetColor(atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        mModel.SetNodeVisible("op_02_cloud", 1);
        if (mStatus.mHP / mStatus.GetMaxHP() < 0.5f) {
            atn::Color color(1.0f, 0.1f, 0.1f, 1.0f);
            if (mModel.FindMaterial("em305_body") != 0) {
                mModel.FindMaterial("em305_body")->SetMatColor(atn::ToGXColor(color));
            }
            if (mModel.FindMaterial("em305_option") != 0) {
                mModel.FindMaterial("em305_option")->SetMatColor(atn::ToGXColor(color));
            }
        }
    }
    DrawRegister();
}

void Em305VampireMp::Damaged(AttackInfo& info, int unused) {
    if (mWeakenTimer <= 0 && info.mSkill->mId != db::SKILL_ID_SILVER_ARROW) {
        info.mResult.mAmount = 0;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mIsPopupShown = 1;
        if (!mRemote) {
            DamagedSub(info);
        } else {
            DamagedSubRemote(info);
        }
    } else {
        info.mForce *= 0.0f;
        if (info.mSkill->mId == db::SKILL_ID_SILVER_ARROW) {
            info.mFlags |= AttackInfo::FLAG_NO_DEFENSE;
        }
        ApplyDamage(info);
        if (!mRemote) {
            DamagedSub(info);
        } else {
            DamagedSubRemote(info);
        }
    }
}

void Em305VampireMp::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartDeath();
    } else if (info.mSkill->mId == db::SKILL_ID_SILVER_ARROW) {
        if (mWeakenTimer > 0) {
            StartStun();
        } else {
            mSilverArrowHitCount++;
            if (mSilverArrowHitCount >= mSilverArrowCount) {
                StartWeaken();
                mSilverArrowHitCount = 0;
            }
        }
    } else if (mStatus.mHP / mStatus.GetMaxHP() < 0.85f && mXxxState == XXX_STATE_NONE) {
        mXxxState = XXX_STATE_WAIT;
        mXxxTime = 0;
    }
}

void Em305VampireMp::GetSyncState(SyncState* state) {
    VampireSyncState* vampireState = static_cast<VampireSyncState*>(state);
    vampireState->mActionMode = mActionMode;
    vampireState->mActionState = mAction.mState;
    vampireState->mWeakenType = mWeakenType;
    vampireState->mWeakenTimer = mWeakenTimer;
    vampireState->mSilverArrowHitCount = mSilverArrowHitCount;
    vampireState->mVampireActionState = mActionState;
}

void Em305VampireMp::SetSyncState(const SyncState* state) {
    const VampireSyncState* vampireState = static_cast<const VampireSyncState*>(state);
    if (vampireState->mActionMode == ACTION_MODE_WEAKEN && mActionMode != ACTION_MODE_WEAKEN) {
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mSk025Efp, &mModel, 1.0f);
        if (MP::Manager2::instance_ != 0) {
            MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_WEAK);
            MP::Manager2::instance_->SetComPlayerAiTargets(0);
        }
    }
    if (vampireState->mActionMode == ACTION_MODE_ROLLING && mActionMode != ACTION_MODE_ROLLING &&
        MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_WARNING);
        MP::Manager2::instance_->SetComPlayerAiTargets(1);
    }
    if (vampireState->mActionMode == ACTION_MODE_STUN && mActionMode != ACTION_MODE_STUN) {
        atn::eff::nbEffGroup(this, 100);
        atn::EffectManager::instance_->PlayEfp(mSc00301cEfp, &mModel, 1.0f);
        BattleTask::Order()->PopupCondition(GetCapsuleCenter(), CharaStatus::COND_PARALYSIS);
    }
    if (vampireState->mActionMode != ACTION_MODE_STUN && mActionMode == ACTION_MODE_STUN) {
        atn::EffectManager::instance_->GroupClear(this, 100, 0);
    }
    mActionMode = vampireState->mActionMode;
    mAction.mState = vampireState->mActionState;
    mWeakenType = vampireState->mWeakenType;
    mWeakenTimer = vampireState->mWeakenTimer;
    mSilverArrowHitCount = vampireState->mSilverArrowHitCount;
    mActionState = vampireState->mVampireActionState;
}

void Em305VampireMp::SelectAction() {
    if (mWeakened == 0 && mTarget != 0) {
        if (mActionTimer < mNormalWaitTime) {
            return;
        }
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 distance = target - mPosition;
        distance.y = 0.0f;
        if (distance.GetLength() < 40.0f) {
            StartShine();
        } else {
            atn::Vector3 start = mPosition;
            atn::Vector3 end = mTarget->GetPosition();
            start.y += 3.0f;
            end.y += 3.0f;
            atn::ColliResult entry;
            if (!atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA,
                                                           &mColliCapsule, 0)) {
                atn::Vector3 direction = end - start;
                direction.Normalize();
                mRotation.y = atn::GetRotationFromDirection(direction).y;
                StartTackle();
            }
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

