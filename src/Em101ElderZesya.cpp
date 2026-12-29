#include "Em101ElderZesya.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AIManager.h"
#include "ApplySkill.h"
#include "BattleTask.h"
#include "Em101LittleZesya.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "HomingBullet.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "atn/static_vector.h"
#include "chr/ControlMagic.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static const int sBarrierElement[4] = {db::SkillBase::ELEMENT_FOREST, db::SkillBase::ELEMENT_FIRE,
                                      db::SkillBase::ELEMENT_ICE, db::SkillBase::ELEMENT_HOLY};

static atn::Vector3 sBarrierSize(35.0f, 80.0f, 1.0f);

inline void Em101ElderZesya::ResetAction() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mUnk14D0 = 0;
    mUnk1660 = 0;
}

inline void Em101ElderZesya::EndCamera(GameCamera* camera) {
    camera->SetTargetChara(0);
    camera->GetActionParamChange()->End();
    camera->StopAttention(0);
    mCameraActive = 0;
}

inline void Em101ElderZesya::StartWarp() {
    ResetAction();
    mActionMode = ACTION_MODE_WARP;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
    atn::eff::nbEffGroup(this, 0x65);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
}

inline void Em101ElderZesya::StartBarrier() {
    ResetAction();
    mActionMode = ACTION_MODE_BARRIER;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00B, 0.0f, 0, 0, 0.1f, 1);
}

inline void Em101ElderZesya::StartChant() {
    ResetAction();
    mActionMode = ACTION_MODE_CHANT;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_CHANT;
    mSkill = mThunder;
    mRiseStartPosition = mPosition;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
    mChantFrame = 0.0f;
}

inline const gs::WarpPoint* Em101ElderZesya::GetChantPoint() const {
    const gs::WarpPoint* point = 0;
    if (mChantPointIndex < 4) {
        point = mChantPoint[mChantPointIndex].mPoint;
    }
    return point;
}

inline void Em101ElderZesya::GetWarpPosition(atn::Vector3& position, float& angle) const {
    const gs::WarpPoint* point = GetChantPoint();
    if (point != 0) {
        position = point->mPosition;
        angle = point->mRotationY;
    }
}

Em101ElderZesya::Em101ElderZesya(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mQueryStep(0), mActionTimer(0), mBossActPhase(0), mUnk14D0(0),
      mActionStopped(0), mPhaseDamage(0), mGoNextChantPoint(0), mStartPhase2(0), mComboWaitTime(1), mNormalAttack(0),
      mHighJumpAttack(0), mBarrierTimer(0), mBarrierAppearing(0), mBarrierBreaking(0), mCameraActive(0),
      mCameraRequest(0), mCameraTarget(0.0f, 0.0f, 0.0f), mUnk1660(0), mRiseStartPosition(0.0f, 0.0f, 0.0f),
      mThunderPosition(0.0f, 0.0f, 0.0f), mChantPointIndex(0), mWarpPosition(0.0f, 0.0f, 0.0f), mWarpRotationY(0.0f),
      mHighJumpAttackGoal(0.0f, 0.0f, 0.0f), mFrame(0), mStopTimer(0), mAtFirstChantPoint(1), mWaitFrame(120),
      mAttackChanceFrame(9.0f), mDebugDisp(0) {
    mBarrierColor[db::SkillBase::ELEMENT_FIRE] = atn::Color(0.980392158f, 0.313725501f, 0.235294119f, 1.0f);
    mBarrierColor[db::SkillBase::ELEMENT_ICE] = atn::Color(0.0784313753f, 0.117647059f, 0.941176474f, 1.0f);
    mBarrierColor[db::SkillBase::ELEMENT_WIND] = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    mBarrierColor[db::SkillBase::ELEMENT_FOREST] = atn::Color(0.235294119f, 0.392156869f, 0.274509817f, 1.0f);
    mBarrierColor[db::SkillBase::ELEMENT_HOLY] = atn::Color(0.90196079f, 0.823529422f, 0.196078435f, 1.0f);
    mBoss = 1;
    mIsHomingTarget = 1;

    Event::String path("database/chara/special/");
    Event::String name("db_em101_00_00.csv");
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
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em101ElderZesya");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 1000000, 1, 0, 0);
    folder->AddFloat("AttackChanceFrame", &mAttackChanceFrame, 0.0f, 100000.0f, 1.0f, 0, 0);
    folder->AddInt("ComboWaitTime", &mComboWaitTime, 0, 100000, 1, 0, 0);
    folder->AddInt("bossActPhase_", &mBossActPhase, 3, 5, 1, 0, 0);
    folder->AddColorRGB("FireBarrier", &mBarrierColor[db::SkillBase::ELEMENT_FIRE], 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddColorRGB("IceBarrier", &mBarrierColor[db::SkillBase::ELEMENT_ICE], 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddColorRGB("ForestBarrier", &mBarrierColor[db::SkillBase::ELEMENT_FOREST], 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddColorRGB("HolyBarrier", &mBarrierColor[db::SkillBase::ELEMENT_HOLY], 0.0f, 1.0f, 0.01f, 0, 0);
    mBs007aEfp.LoadRequest("ef_bs007a.efp");
    mBs066eEfp.LoadRequest("ef_bs066e.efp");
    mBs066cEfp.LoadRequest("ef_bs066c.efp");
    mSk053aEfp.LoadRequest("ef_sk053a.efp");
    mSk053bEfp.LoadRequest("ef_sk053b.efp");
    mSk053cEfp.LoadRequest("ef_sk053c.efp");
    mSk054dEfp.LoadRequest("ef_sk054d.efp");
    mNoSubArmsTurn = 1;
}

Em101ElderZesya::~Em101ElderZesya() {}

bool Em101ElderZesya::Query() {
    if (mQueryStep == 0) {
        if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mParamFile.IsLoading() &&
            !mBs007aEfp.IsLoading() && !mBs066eEfp.IsLoading() && !mBs066cEfp.IsLoading() && !mSk053aEfp.IsLoading() &&
            !mSk053bEfp.IsLoading() && !mSk053cEfp.IsLoading()) {
            mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
            mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
            mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                        CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW |
                                        CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
            mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP |
                                        CharaStatus::COND_SLIP;
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_AI);
            ReadParameter();
            mActionTimer = 100000;
            if (mGimmick != 0) {
                mGimmick->SetTaskPause(0);
                mGimmick->FreezeTask();
            }
            mQueryStep = 1;
        }
    } else if (mQueryStep == 1) {
        for (unsigned int i = 0; i < 4; i++) {
            for (int j = 0; j < 3; j++) {
                for (int k = 0; k < 3; k++) {
                    if (mChantPoint[i].mBarrier.mObjects[j][k] != 0 &&
                        mChantPoint[i].mBarrier.mObjects[j][k]->IsLoading()) {
                        return false;
                    }
                }
            }
        }
        mQueryStep = 2;
        return true;
    }
    return false;
}

void Em101ElderZesya::ReadParameter() {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int count = 0;
    atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '\0') {
            if (strcmp(cell, "WaitFrame") == 0) {
                mWaitFrame = ::atoi(csv.GetNextCell());
            }
            if (strcmp(cell, "ComboWaitTime") == 0) {
                mComboWaitTime = ::atoi(csv.GetNextCell());
            } else if (strcmp(cell, "HighJumpAttackPointID") == 0) {
                while (true) {
                    int id = ::atoi(csv.GetNextCell());
                    if (id <= 0) {
                        break;
                    }
                    const gs::WarpPoint* point = scene->FindPoint(id);
                    if (point != 0) {
                        mHighJumpAttackPoint.push_back(point->mPosition);
                    }
                }
            } else if (strncmp(cell, "ChantPoint", 10) == 0) {
                if (count < 4) {
                    ChantPoint& chantPoint = mChantPoint[count];
                    chantPoint.mPoint = scene->FindPoint(atn::atoi(csv.GetNextCell()));
                    chantPoint.mBarrier.mPoint = scene->FindPoint(atn::atoi(csv.GetNextCell()));
                    for (int j = 0; j < 3; j++) {
                        chantPoint.mBarrier.mObjects[0][j] = new (MEMORY_TAG_12, "", "", 0) atn::ColliObject;
                        chantPoint.mBarrier.mObjects[0][j]->LoadRequest("ef_col02n.hcb");
                        chantPoint.mBarrier.mObjects[1][j] = new (MEMORY_TAG_12, "", "", 0) atn::ColliObject;
                        chantPoint.mBarrier.mObjects[1][j]->LoadRequest("ef_col02n.hcb");
                        for (int i = 0; i < 3; i++) {
                            if (chantPoint.mBarrier.mObjects[i][j] != 0) {
                                chantPoint.mBarrier.mObjects[i][j]->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                                chantPoint.mBarrier.mObjects[i][j]->SetFlags(atn::ColliBase::FLAG_CHARA);
                                chantPoint.mBarrier.mObjects[i][j]->SetFlags(atn::ColliBase::FLAG_SOLID_CHARA);
                                chantPoint.mBarrier.mObjects[i][j]->SetOwner(this);
                                atn::Matrix3x4 matrix;
                                matrix.SetIdentity();
                                chantPoint.mBarrier.mObjects[i][j]->SetMatrix(matrix);
                            }
                        }
                    }
                    chantPoint.mBarrier.mElement = sBarrierElement[count];
                    count++;
                }
            } else if (strcmp(cell, "LittleID") == 0) {
                EnemyManager* manager = EnemyManager::instance_;
                mLittle = static_cast<Em101LittleZesya*>(manager->FindByScriptId(::atoi(csv.GetNextCell())));
                mLittle->mElder = this;
            } else if (strcmp(cell, "NormalAttackID") == 0) {
                mNormalAttack = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "HighJumpAttackID") == 0) {
                mHighJumpAttack = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "FlareID") == 0) {
                mFlare = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "ThunderID") == 0) {
                mThunder = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "FlarelusID") == 0) {
                mFlarelus = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "LightSwordID") == 0) {
                mLightSword = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "HealID") == 0) {
                mHeal = db::GetSkill(::atoi(csv.GetNextCell()));
            }
        }
    } while (csv.NextLine());
}

void Em101ElderZesya::Execute() {
    mFrame++;
    if (GameTask::instance_->GetLocalFlag(101) == 1) {
        return;
    }
    if (mStopTimer > 0) {
        mStopTimer--;
        if (mStopTimer <= 0) {
            GameTask::instance_->SetLocalFlag(101, 1);
            mActionMode = ACTION_MODE_WAIT;
            mActionTimer = 0;
            ClearChant();
            mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
            mActionStopped = 1;
            mLittle->PauseAction();
            mStopPosition = mPosition;
            mStopRotation = mRotation;
            return;
        }
    } else if (mStopTimer == 0 && mActionStopped == 0 && mLittle->IsWarpSlashing()) {
        mStopTimer = 20;
    }
    if (mAIData.mTarget == 0) {
        mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
    }
    if (mBarrierAppearing != 0) {
        if (mChantPointIndex < 4) {
            ChantPoint& chantPoint = mChantPoint[mChantPointIndex];
            if (mBarrierTimer == 0) {
                chantPoint.mBarrier.mState = Barrier::STATE_ACTIVE;
                if (chantPoint.mBarrier.mPoint != 0) {
                    SetBarrierState(mChantPointIndex, Barrier::STATE_ACTIVE);
                }
            }
            if (mBarrierTimer % 16 == 15) {
                GameTask::instance_->SetShake(10, 0.15f, 0.15f);
                atn::SE::Play("SE_DG036_014", 1.0f, 0, -1);
            }
            mCameraRequest = 1;
            mBarrierTimer++;
            if (chantPoint.mBarrier.mPoint != 0) {
                mCameraTarget = chantPoint.mBarrier.mPoint->mPosition;
                mCameraTarget.y += 0.5f * sBarrierSize.y;
            }
        }
        if (mBarrierTimer >= 20) {
            mBarrierAppearing = 0;
        }
    }
    if (mBarrierBreaking != 0) {
        if (mChantPointIndex < 4) {
            ChantPoint& chantPoint = mChantPoint[mChantPointIndex];
            mCameraRequest = 1;
            if (chantPoint.mBarrier.mPoint != 0) {
                mCameraTarget = chantPoint.mBarrier.mPoint->mPosition;
                mCameraTarget.y += 0.5f * sBarrierSize.y;
            }
        }
        mBarrierTimer++;
        if (mBarrierTimer >= 20) {
            mBarrierBreaking = 0;
        }
    }
    Barrier& barrier = mChantPoint[mChantPointIndex].mBarrier;
    for (int i = 0; i < 3; i++) {
        atn::Vector3 position;
        atn::Vector3 rotation;
        if (barrier.mPoint != 0) {
            position = atn::Vector3(barrier.mPoint->mPosition);
            position.y += -10.0f;
            rotation = atn::Vector3(0.0f, barrier.mPoint->mRotationY, 0.0f);
        } else {
            position = atn::Vector3(0.0f, 10000.0f, 0.0f);
            rotation = atn::Vector3(0.0f, 0.0f, 0.0f);
        }
        atn::Vector3 offsets[3];
        atn::Matrix3x4 matrix;
        offsets[0] = atn::Vector3(0.0f, 0.0f, 0.0f);
        offsets[1] = atn::Vector3(-sBarrierSize.x, 0.0f, -sBarrierSize.x);
        atn::Matrix3x4 leftMatrix = atn::RotMatrix('y', rotation.y);
        offsets[1].Transform(leftMatrix);
        offsets[2] = atn::Vector3(sBarrierSize.x, 0.0f, -sBarrierSize.x);
        atn::Matrix3x4 rightMatrix = atn::RotMatrix('y', rotation.y);
        offsets[2].Transform(rightMatrix);
        float angles[3];
        angles[0] = 0.0f;
        angles[1] = -(float)M_PI / 2.0f;
        angles[2] = (float)M_PI / 2.0f;
        for (int j = 0; j < 3; j++) {
            if (barrier.mObjects[i][j] != 0) {
                atn::Vector3 objectRotation;
                objectRotation = rotation;
                objectRotation.y += angles[j];
                atn::Vector3 objectPosition = position + offsets[j];
                matrix.SetIdentity();
                atn::Matrix3x4 rotationMatrix = atn::EulerMatrix(objectRotation);
                matrix.PreMultiply(rotationMatrix);
                matrix.m[0][3] = objectPosition.x;
                matrix.m[1][3] = objectPosition.y;
                matrix.m[2][3] = objectPosition.z;
                barrier.mObjects[i][j]->SetMatrix(matrix);
                if (IsLiving() && barrier.mState == i) {
                    barrier.mObjects[i][j]->SetFlags(atn::ColliBase::FLAG_ACTIVE);
                } else {
                    barrier.mObjects[i][j]->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                }
            }
        }
    }
    if (mAIData.mBattleMode != 0 && mAIData.mTarget != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            AiTarget* target = AIManager::instance_ != 0 ? AIManager::instance_->FindTarget(player, 0) : 0;
            if (target != 0 && target->mType == AiTarget::TYPE_CHARA && target->mChara == this) {
                BattleTask::instance_->SetHate(player, this, 200000);
            } else {
                BattleTask::instance_->SetHate(player, mLittle, 200000);
            }
        }
        mActionTimer++;
        if (mActionStopped > 0) {
            mActionStopped = 0;
            ClearChant();
            mActionMode = ACTION_MODE_WAIT;
            mBossActPhase = 2;
            mActionTimer = mWaitFrame;
            mLittle->RestartAction();
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            player->StartRestoreParalyzed();
            Battle::ApplyResult damage;
            Battle::ApplySkillChara(&damage, db::GetSkill(db::SKILL_ID_ZESHA_COMBO), this, player, 0,
                                    Battle::gNullFactor, 0, 0);
            if (!player->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                player->StartGetUp();
            } else {
                player->StartKnockdown(-player->GetDirection(), -1, 0);
                player->SetDead();
            }
        }
        if (mStartPhase2 != 0) {
            mBossActPhase = 2;
            mActionTimer = mWaitFrame;
            mStartPhase2 = 0;
        }
        if (mCtrlMode == CONTROL_MODE_AI) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        switch (mActionMode) {
            case ACTION_MODE_LIGHT_SWORD:
            case ACTION_MODE_LIGHT_SWORD_8:
            case ACTION_MODE_LIGHT_SWORD_15:
                UpdateLightSword();
                break;
            case ACTION_MODE_CHANT: {
                mSkill = mThunder;
                mChantTime = mSkill->mCastTime;
                mChantFrame += 1.0f;
                float maxHeight = 12.0f;
                if (mPosition.y - mRiseStartPosition.y < maxHeight) {
                    mPosition.y += 0.08f;
                }
                if (mChantFrame >= mSkill->mCastTime) {
                    mChantFrame = 0.0f;
                    mSkillTarget = mAIData.mTarget;
                    mProgramAction.mTarget = mAIData.mTarget->GetPosition();
                    ResetAction();
                    mActionMode = ACTION_MODE_THUNDER;
                    SetControlMode(CONTROL_MODE_ACTION);
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotionSpeed(0, 1.0f);
                    mModel.SetMotion(0, MOTION_ID::CH_SKM00_02, 0.0f, 0, 0, 0.1f, 1);
                    atn::EffectManager::instance_->GroupClear(this, 0, 1);
                }
                break;
            }
            case ACTION_MODE_THUNDER:
                UpdateThunder();
                break;
            case ACTION_MODE_WARP:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    AppearAtNextPoint();
                }
                break;
            case ACTION_MODE_APPEAR:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mActionMode = ACTION_MODE_WAIT;
                    mActionTimer = 0;
                }
                break;
            case ACTION_MODE_HIGH_JUMP_ATTACK:
                UpdateHighJumpAttack();
                break;
            case ACTION_MODE_BARRIER:
                if (mModel.GetMotionFrame(0) < 25.0f) {
                    mCameraRequest = 1;
                    mCameraTarget = mPosition;
                    mCameraTarget.y += 25.0f;
                }
                if (fabsf(mModel.GetMotionFrame(0) - 24.0f) < FLT_EPSILON) {
                    mBarrierAppearing = 1;
                    mBarrierTimer = 0;
                } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mActionMode = ACTION_MODE_WAIT;
                    mActionTimer = 0;
                }
                break;
            case ACTION_MODE_CONTROL:
                if (mAIData.mTarget != 0) {
                    ControlAction();
                }
                break;
            default:
                if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
                        SetControlMode(CONTROL_MODE_ACTION);
                    } else if (mActionTimer > mWaitFrame) {
                        SelectAction();
                    }
                }
                if (mCtrlMode != CONTROL_MODE_ACTION) {
                    ControlAction();
                }
                break;
        }
    }
    UpdateStatus();
    Update();
    GameTask* game = GameTask::instance_;
    GameCamera* camera = &game->GetCamera();
    if (mCameraRequest != 0) {
        if (mCameraActive == 0) {
            camera->SetTargetChara(this);
            camera->StartAttention(mCameraTarget);
            mCameraActive = 1;
        } else {
            camera->SetTargetChara(this);
            camera->GetAttention().mPosition = mCameraTarget;
        }
    } else if (mCameraActive != 0) {
        camera->SetTargetChara(0);
        camera->StopAttention(0);
        mCameraActive = 0;
        camera->GetActionParamChange()->End();
    }
    mCameraRequest = 0;
}

atn::Vector3 Em101ElderZesya::GetTargetPosition(int kind) const {
    atn::Vector3 position(mPosition);
    const Barrier& barrier = mChantPoint[mChantPointIndex].mBarrier;
    if (barrier.mState != Barrier::STATE_GONE && barrier.mPoint != 0) {
        position = barrier.mPoint->mPosition;
        position.y += 0.8f * sBarrierSize.y;
        return position;
    }
    position = mDamageSpheres[0].mPosition;
    return position;
}

int Em101ElderZesya::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                       const atn::Vector3& direction) const {
    const Barrier& barrier = mChantPoint[mChantPointIndex].mBarrier;
    if (barrier.mState != Barrier::STATE_GONE && barrier.mPoint != 0) {
        atn::Vector3 difference = position - barrier.mPoint->mPosition;
        difference.y = 0.0f;
        if (difference.GetLength() < sBarrierSize.x && skill->mAttributes[barrier.mElement] < 0.5f) {
            return 4;
        }
    }
    return 0;
}

void Em101ElderZesya::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 10.0f;
    sphere.mPosition = mPosition;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 1;
}

void Em101ElderZesya::UpdateDamageSphere() {
    if (mDamageSpheres.empty()) {
        return;
    }
    const Barrier& barrier = mChantPoint[mChantPointIndex].mBarrier;
    mDamageSpheres[0].mRadius = mCollisionRadius;
    mDamageSpheres[0].mPosition = mPosition + mColliOffset;
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        mDamageSpheres[0].mPosition.y -= mDamageSpheres[0].mRadius;
    } else {
        mDamageSpheres[0].mPosition.y += mDamageSpheres[0].mRadius;
    }
    if (barrier.mState != Barrier::STATE_GONE) {
        mDamageSpheres[0].mPosition.y -= 10000.0f;
        mHasBodyDamageSphere = 0;
    } else {
        mHasBodyDamageSphere = 1;
    }
    if (barrier.mPoint != 0) {
        mDamageSpheres[1].mRadius = 30.0f;
        mDamageSpheres[1].mPosition = barrier.mPoint->mPosition;
        mDamageSpheres[1].mPosition.y += 30.0f;
        mDamageSpheres[1].mPosition.y += -10.0f;
        atn::Vector3 offset(0.0f, 0.0f, -1.0f);
        offset.Transform(atn::RotMatrix('y', barrier.mPoint->mRotationY));
        mDamageSpheres[1].mPosition += offset;
        mDamageSpheres[1].mFlags = 0;
        if (barrier.mState == Barrier::STATE_GONE) {
            mDamageSpheres[1].mPosition.y += 10000.0f;
            mDamageSpheres[1].mFlags |= DamageSphere::FLAG_NO_TARGET;
        }
    }
}

inline void Em101ElderZesya::StartHighJump() {
    mActionMode = ACTION_MODE_HIGH_JUMP_ATTACK;
    ResetAction();
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_ZESYA_EL_JSLASH);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    FindHighJumpPosition();
    StartCharge(mHighJumpAttack, 0, &mHighJumpAttackGoal);
    Em101LittleZesya::Reservation reservation;
    reservation.mAction = Em101LittleZesya::Reservation::ACTION_HIGH_JUMP;
    reservation.mPosition = mHighJumpAttackGoal;
    reservation.mFrame = 2;
    mLittle->ReserveAction(reservation);
}

void Em101ElderZesya::SelectAction() {
    if (mGoNextChantPoint != 0) {
        mChantPointIndex++;
        if (mChantPointIndex >= 4) {
            mChantPointIndex = 0;
        }
        mBossActPhase = 0;
        mGoNextChantPoint = 0;
        mAtFirstChantPoint = 0;
    }
    atn::Vector3 target(mAIData.mTarget->GetPosition());
    float length = (target - mPosition).GetLength();
    switch (mBossActPhase) {
        case 0:
            StartWarp();
            mBossActPhase = 1;
            break;
        case 1:
            StartBarrier();
            mBossActPhase = 3;
            break;
        case 2:
            StartHighJump();
            break;
        case 3:
            StartChant();
            break;
        case 4:
            StartChant();
            mBossActPhase = 5;
            break;
        case 5:
            StartChant();
            mBossActPhase = 3;
            break;
    }
    mLittle->mBossActPhase = mBossActPhase;
}

void Em101ElderZesya::UpdateLightSword() {
    switch (mCtrlMode) {
    case CONTROL_MODE_PROGRAM:
        if (mCtrlModeSub == CTRL_SUB_MAGIC && mSkill == mLightSword) {
            const db::Skill* skill = mSkill;
            chr::ControlMagic* control = static_cast<chr::ControlMagic*>(mControl.get());
            bool isThrow = false;
            if (!control->IsMagicStarted() && mModel.GetMotionFrame(0) >= 24.0f) {
                isThrow = true;
            }
            if (isThrow) {
                ClearChant();
                control->SetMagicStarted(true);
                atn::Vector3 position(mPosition);
                position.y += 30.0f;
                atn::Vector3 forward = GetDirection();
                forward.y += 1.0f;
                forward.Normalize();
                int count = 10;
                for (int i = 0; i < count; i++) {
                    atn::Vector3 direction(forward);
                    float rate = (i - 0.5f * (count - 1)) / (0.5f * (count - 1));
                    atn::Vector3 axis = GetDirection();
                    direction.Transform(atn::RotMatrix(axis, (float)M_PI / 4.0f * rate));
                    HomingParam param;
                    param.mTarget = control->GetTarget();
                    if (i > 0) {
                        atn::static_vector<CharaTask*, 16> targets;
                        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                             player = player->GetNext()) {
                            if (player->IsAlive()) {
                                targets.push_back(player);
                                if (targets.full()) {
                                    break;
                                }
                            }
                        }
                        if (targets.size() != 0) {
                            param.mTarget = targets[rand() % targets.size()];
                        }
                    }
                    param.mStraightTime = rand() % 3 + 5;
                    param.mTurnAngleMax = 0.188495561f;
                    BattleTask::instance_->Throw(this, skill, position, direction, &param,
                                                 Bullet::FLAG_STAY | Bullet::FLAG_CLEAR_EFFECT, 0, 0.0f, 1.0f);
                }
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                SetProgramControl(new (MEMORY_TAG_1, "", "", 0) chr::ControlMagicEnd(this));
            }
        }
        break;
    default:
        mActionMode = ACTION_MODE_WAIT;
        mActionTimer = 0;
        break;
    }
    ControlAction();
}

void Em101ElderZesya::UpdateThunder() {
    mSkill = mThunder;
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        atn::EffectManager::instance_->GroupClear(this, 1000, 1);
        mChantFrame = 0.0f;
        mActionMode = ACTION_MODE_WAIT;
        mActionTimer = 0;
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMagicEnd(this));
    } else if (fabsf(mModel.GetMotionFrame(0) - 12.0f) < FLT_EPSILON) {
        mThunderPosition = mAIData.mTarget->GetPosition();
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
        atn::eff::nbEffGroup(this, 1000);
        atn::EffectManager::instance_->PlayEfp(mBs066cEfp, mThunderPosition, mRotation, 1.0f);
        BattleTask::instance_->Explode(this, mSkill, mHitId, mThunderPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em101ElderZesya::UpdateHighJumpAttack() {
    GameTask* game = GameTask::instance_;
    GameCamera* camera = &game->GetCamera();
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_CHARGE_ATTACK) {
            atn::Vector3 position(mPosition);
            position.y += 15.0f;
            if (mCameraActive == 0) {
                GameCamera::Param param = camera->GetDefaultParam();
                param.mPitch = -0.436332315f;
                param.mAngleOfView = 0.785398185f;
                param.mLength = 15.0f;
                param.mOffsetY = 8.0f;
                camera->SetTargetChara(this);
                camera->StartParamChange(param, 0.05f);
            }
            mCameraRequest = 1;
            mCameraTarget = mPosition;
            mCameraTarget.y += 25.0f;
        }
    } else {
        if (mCameraActive != 0) {
            EndCamera(camera);
        }
        mGoNextChantPoint = 1;
        mActionMode = ACTION_MODE_WAIT;
        mActionTimer = 0;
    }
    ControlAction();
}

void Em101ElderZesya::AppearAtNextPoint() {
    ResetAction();
    mActionMode = ACTION_MODE_APPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
    GetWarpPosition(mWarpPosition, mWarpRotationY);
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

void Em101ElderZesya::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_WARP || mActionMode == ACTION_MODE_APPEAR ||
        mActionMode == ACTION_MODE_HIGH_JUMP_ATTACK) {
        info.mForce *= 0.0f;
        info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
        info.mIsPopupShown = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mResult.mAmount = 0;
        return;
    }
    if (info.mDamageSphereNo != 0) {
        const Barrier& barrier = mChantPoint[mChantPointIndex].mBarrier;
        if (barrier.mState == Barrier::STATE_ACTIVE) {
            if (info.mKind == AttackInfo::KIND_ATTACK) {
                info.mAttacker->StartGuarded(1);
                info.mResult.mKind = Battle::ApplyResult::KIND_RESISTED;
                info.mIsPopupShown = 0;
                info.mResult.mAmount = 0;
            } else if (info.mKind == AttackInfo::KIND_EXPLOSION && info.mSkill->mAttributes[barrier.mElement] > 0.5f) {
                SetBarrierState(mChantPointIndex, Barrier::STATE_GONE);
                mBarrierBreaking = 1;
                mBarrierTimer = 0;
                if (GameTask::instance_->GetLocalFlag(200) == 0) {
                    GameTask::instance_->SetLocalFlag(200, 1);
                }
            }
        }
        return;
    }
    CharaTask::Damaged(info, unused);
    mActionTimer += 30;
    mPhaseDamage += info.mResult.mAmount;
    if ((float)mPhaseDamage / mStatus.GetMaxHP() > 0.1f) {
        mStartPhase2 = 1;
        mPhaseDamage = 0;
    }
    if ((float)mStatus.mHP / mStatus.GetMaxHP() < 0.1f) {
        GameTask::instance_->SetLocalFlag(210, 1);
        for (unsigned int i = 0; i < 4; i++) {
            SetBarrierState(i, Barrier::STATE_GONE);
        }
    }
    if (info.mResult.mAmount > 0) {
        BattleTask::instance_->AddHate(mLittle, info.mAttacker, 100, -1);
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_GUARD) {
            if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
                StartDamageReaction(mPushVelocity, -1);
            }
            mActionMode = ACTION_MODE_NORMAL;
            ResetAction();
        }
    }
}

void Em101ElderZesya::FindHighJumpPosition() {
    atn::Vector3 center;
    center = atn::constant::VEC3_ZERO;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        center += player->GetPosition();
    }
    center *= 1.0f / PlayerManager::instance_->GetCount();
    float minLength = 1e16f;
    int index = -1;
    for (unsigned int i = 0; i < mHighJumpAttackPoint.size(); i++) {
        float length = (center - mHighJumpAttackPoint[i]).GetLengthXZ();
        if (minLength > length) {
            minLength = length;
            index = i;
        }
    }
    mHighJumpAttackGoal = mHighJumpAttackPoint[index];
}

void Em101ElderZesya::SetBarrierState(int index, int state) {
    Barrier& barrier = mChantPoint[index].mBarrier;
    int oldState = barrier.mState;
    barrier.mState = state;
    atn::Vector3 position(barrier.mPoint->mPosition);
    position.y += -10.0f;
    atn::Vector3 rotation(0.0f, barrier.mPoint->mRotationY, 0.0f);
    atn::Vector3 leftOffset(-sBarrierSize.x, 0.0f, -sBarrierSize.x);
    leftOffset.Transform(atn::RotMatrix('y', rotation.y));
    atn::Vector3 leftPosition = position + leftOffset;
    atn::Vector3 leftRotation(0.0f, barrier.mPoint->mRotationY - (float)M_PI / 2.0f, 0.0f);
    atn::Vector3 rightOffset(sBarrierSize.x, 0.0f, -sBarrierSize.x);
    rightOffset.Transform(atn::RotMatrix('y', rotation.y));
    atn::Vector3 rightPosition = position + rightOffset;
    atn::Vector3 rightRotation(0.0f, barrier.mPoint->mRotationY + (float)M_PI / 2.0f, 0.0f);
    atn::EffectManager::instance_->GroupClear(&barrier, 0, 1);
    // The key can be any object; a barrier is not a Task, only the shared declaration says so.
    atn::eff::nbEffGroup(&barrier, 0);
    switch (state) {
        case 0:
            if (oldState == 1) {
                atn::EffectManager::instance_->PlayEfp(mSk054dEfp, 0, 0, position, rotation, 1.5f,
                                                       mBarrierColor[barrier.mElement], -1, -1, 1);
                atn::EffectManager::instance_->PlayEfp(mSk054dEfp, 0, 0, leftPosition, leftRotation, 1.5f,
                                                       mBarrierColor[barrier.mElement], -1, -1, 1);
                atn::EffectManager::instance_->PlayEfp(mSk054dEfp, 0, 0, rightPosition, rightRotation, 1.5f,
                                                       mBarrierColor[barrier.mElement], -1, -1, 1);
            } else {
                atn::EffectManager::instance_->PlayEfp(mSk053aEfp, position, rotation, 1.5f,
                                                       mBarrierColor[barrier.mElement]);
                atn::EffectManager::instance_->PlayEfp(mSk053aEfp, leftPosition, leftRotation, 1.5f,
                                                       mBarrierColor[barrier.mElement]);
                atn::EffectManager::instance_->PlayEfp(mSk053aEfp, rightPosition, rightRotation, 1.5f,
                                                       mBarrierColor[barrier.mElement]);
                GameTask* game = GameTask::instance_;
                game->GetCamera().GetAttention().Start(position);
            }
            GameTask::instance_->SetLocalFlag(202, 1);
            if (barrier.mElement == db::SkillBase::ELEMENT_FOREST) {
                GameTask::instance_->SetLocalFlag(203, 1);
            } else if (barrier.mElement == db::SkillBase::ELEMENT_FIRE) {
                GameTask::instance_->SetLocalFlag(203, 2);
            } else if (barrier.mElement == db::SkillBase::ELEMENT_ICE) {
                GameTask::instance_->SetLocalFlag(203, 3);
            } else if (barrier.mElement == db::SkillBase::ELEMENT_HOLY) {
                GameTask::instance_->SetLocalFlag(203, 4);
            }
            break;
        case 1:
            atn::EffectManager::instance_->PlayEfp(mSk053bEfp, 0, 0, position, rotation, 1.5f,
                                                   mBarrierColor[barrier.mElement], -1, -1, 1);
            atn::EffectManager::instance_->PlayEfp(mSk053bEfp, 0, 0, leftPosition, leftRotation, 1.5f,
                                                   mBarrierColor[barrier.mElement], -1, -1, 1);
            atn::EffectManager::instance_->PlayEfp(mSk053bEfp, 0, 0, rightPosition, rightRotation, 1.5f,
                                                   mBarrierColor[barrier.mElement], -1, -1, 1);
            break;
        case 2:
            atn::EffectManager::instance_->PlayEfp(mSk053cEfp, 0, 0, position, rotation, 1.5f,
                                                   mBarrierColor[barrier.mElement], -1, -1, 1);
            atn::EffectManager::instance_->PlayEfp(mSk053cEfp, 0, 0, leftPosition, leftRotation, 1.5f,
                                                   mBarrierColor[barrier.mElement], -1, -1, 1);
            atn::EffectManager::instance_->PlayEfp(mSk053cEfp, 0, 0, rightPosition, rightRotation, 1.5f,
                                                   mBarrierColor[barrier.mElement], -1, -1, 1);
            break;
    }
}
