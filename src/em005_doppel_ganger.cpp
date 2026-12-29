#include "Em005DoppelGanger.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "CopyRobotTask.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "BattleEffSe.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlAttack.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// The mirror of the room: its normal, its center and its left end. The names are descriptive.
static const atn::Vector3 sMirrorNormal(0.0f, 0.0f, 1.0f);
static const atn::Vector3 sMirrorCenter(0.0f, 0.0f, 26.81f);
static const atn::Vector3 sMirrorLeftEnd(-130.0f, 0.0f, 26.81f);

static int sIsAreaSearched;  // set once per frame after the search for a copied magic area, cleared by Draw

namespace {

// Calls the other enemies into the magic area of its owner.
class ControlCall : public chr::ControlBase {
public:
    ControlCall(CharaTask* owner) : chr::ControlBase(owner) {
        owner->SetCtrlModeSub(CharaTask::CTRL_SUB_USE_SKILL);
        atn::Model* model = mOwner->GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_SK01C, 0.0f, 0, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();
};

}  // namespace

inline void Em005DoppelGanger::ResetAction(int action) {
    mUnk14B4 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
}

inline void Em005DoppelGanger::ChangeAction(int action) {
    ResetAction(action);
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em005DoppelGanger::StartMotion(int motionNo, int force, float speed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, 0, force, 0.1f, 1);
}

inline void Em005DoppelGanger::PlayTargetEfp() {
    if (mCopyRobot != 0) {
        atn::eff::nbEffGroup(this, 100);
        atn::EffectManager::instance_->PlayEfp(mBs024aEfp, mCopyRobot->GetModel(), 1.0f);
        atn::EffectManager::instance_->GroupSetFlag(this, 100, atn::eff::NB_EMIT::FLAG_REFLECT_ONLY);
        atn::EffectManager::instance_->GroupSetFlag(this, 100, atn::eff::NB_EMIT::FLAG_REFLECT);
    }
}

inline void Em005DoppelGanger::ChangeState(int state) {
    mMirrorState = state;
    int visible = 1;
    if (mMirrorState == MIRROR_STATE_INSIDE || mMirrorState == MIRROR_STATE_OUTSIDE) {
        visible = 0;
    }
    SetVisible(visible);
}

inline void Em005DoppelGanger::ControlMove() {
    atn::Vector3 rotation = mRotation;
    float speed = 0.0f;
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
    MoveWithTurn(speed, rotation, mMoveSpeed, 1);
}

Em005DoppelGanger::Em005DoppelGanger(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mUnk14B0(0), mUnk14B4(0), mActionTimer(0), mMirrorState(MIRROR_STATE_INSIDE),
      mNextActionTimer(240),
      mActionChosen(0), mDstCopyRobotId(0), mCopyRobot(0), mSrcCopyCharaId(0), mCopySource(0), mUnk1510(0), mUnk1514(0),
      mAfterCounterRequest(0), mIsFirstFrame(1), mSwapHitCount(0), mSwapHitMax(4), mJumpPoint(0), mWarpPoint(0),
      mMirrorAreaTimer(0), mCopyRobotInAreaTimer(0), mIsRobotInMirror(0), mCopyRobotInArea(0), mDebugDisp(0) {
    mBoss = 1;
    mAllowMagicCircle = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_em005_00_00.csv");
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
    mBs024aEfp.LoadRequest("/effect/ef_bs024a.efp");
    mCm007Efp.LoadRequest("/effect/ef_cm007.efp");
    mBs038aEfp.LoadRequest("/effect/ef_bs038a.efp");
    mCm007Efp2.LoadRequest("/effect/ef_cm007.efp");
}

Em005DoppelGanger::~Em005DoppelGanger() {
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->ClearInfoFlags(8);
    }
}

bool Em005DoppelGanger::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mParamFile.IsLoading() &&
        !mCm007Efp.IsLoading() && !mBs024aEfp.IsLoading() && !mBs038aEfp.IsLoading() && !mCm007Efp2.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
        mMissingMotionFlags |= CharaParamBase::FLAG_NO_KYORO;
        const GameScene* scene = GameTask::instance_->GetCurrentScene();
        if (mParamFile.GetBuffer() != 0 && scene != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "JumpPoint") == 0) {
                    const gs::WarpPoint* point = scene->FindPoint(atn::atoi(csv.GetNextCell()));
                    if (point != 0) {
                        mJumpPoint = point;
                    }
                } else if (strcmp(cell, "WarpPoint") == 0) {
                    const gs::WarpPoint* point = scene->FindPoint(atn::atoi(csv.GetNextCell()));
                    if (point != 0) {
                        mWarpPoint = point;
                    }
                } else if (strcmp(cell, "SrcCopyCharaId") == 0) {
                    mSrcCopyCharaId = ::atoi(csv.GetNextCell());
                    if (mSrcCopyCharaId < 0) {
                        mCopySource = PlayerManager::instance_->GetCharaTop();
                    } else {
                        mCopySource = PlayerManager::instance_->FindByScriptId(mSrcCopyCharaId);
                    }
                } else if (strcmp(cell, "DstCopyRobotId") == 0) {
                    mDstCopyRobotId = ::atoi(csv.GetNextCell());
                    mCopyRobot = static_cast<CopyRobotTask*>(EnemyManager::instance_->FindByScriptId(mDstCopyRobotId));
                }
            } while (csv.NextLine());
        }
        mCopyRobot->mCopyChara = mCopySource;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        switch (db::GetPlayerTypeFromCharaId(mCopySource->GetCharaId())) {
        case db::PLAYER_TYPE_KANAN:
            mParam = db::GetCharaParam("ch2017_51");
            break;
        case db::PLAYER_TYPE_QUARK:
            mParam = db::GetCharaParam("ch2017_52");
            break;
        case db::PLAYER_TYPE_SEIREN:
            mParam = db::GetCharaParam("ch2017_53");
            break;
        case db::PLAYER_TYPE_YURIS:
            mParam = db::GetCharaParam("ch2017_54");
            break;
        case db::PLAYER_TYPE_MANAMIA:
            mParam = db::GetCharaParam("ch2017_55");
            break;
        case db::PLAYER_TYPE_JACKAL:
            mParam = db::GetCharaParam("ch2017_56");
            break;
        }
        mStatus.CalcNakedParam();
        mStatus.CalcBaseParam();
        for (int i = 0; i < 4; i++) {
            mStatus.SetSkillPack(i, mParam->mSkillPacks[i]);
        }
        SetVisible(0);
        return true;
    }
    return false;
}

void Em005DoppelGanger::Execute() {
    if (mIsFirstFrame != 0) {
        mIsFirstFrame = 0;
        GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_WATER_REFLECTION, 3, 0);
        switch (db::GetPlayerTypeFromCharaId(mCopySource->GetCharaId())) {
        case db::PLAYER_TYPE_ELZA:
        case db::PLAYER_TYPE_QUARK:
        case db::PLAYER_TYPE_SEIREN:
            SetAITable(mAiType, 9101);
            mSwapHitMax = 4;
            break;
        case db::PLAYER_TYPE_KANAN:
        case db::PLAYER_TYPE_MANAMIA:
            SetAITable(mAiType, 9104);
            mSwapHitMax = 2;
            break;
        case db::PLAYER_TYPE_YURIS:
        case db::PLAYER_TYPE_JACKAL:
            SetAITable(mAiType, 9103);
            mSwapHitMax = 3;
            break;
        }
    }
    if (GameTask::Order()->GetLocalFlag(201) == 1) {
        if (mJumpPoint != 0) {
            mPosition = mJumpPoint->mPosition;
            mCopySource->SetPosition(mJumpPoint->mPosition);
        }
        ChangeState(MIRROR_STATE_COMES_OUT);
        ResetAction(ACTION_MODE_NORMAL);
        StartJumpAt(mPosition, mCopySource);
        mCopySource->StartOneMotion(MOTION_ID::CH_DMA06A03, 0, 0, -1.0f, -1.0f);
    }
    int wasInArea = mCopyRobotInArea;
    mIsRobotInMirror = 0;
    mCopyRobotInArea = 0;
    if (mMirrorAreaTimer > 0) {
        mMirrorAreaTimer--;
        if (mCopyRobot != 0) {
            if ((mCopyRobot->GetPosition() - mMirrorAreaCenter).GetLength() < mMirrorAreaRadius) {
                mCopyRobotInAreaTimer++;
                if (mStatus.GetHPRate() > 0.5f) {
                    mStatus.mHP -= 0.02f * mStatus.mBaseParam.mMaxHP / 30.0f;
                }
                if (mCopyRobotInArea == 0 && mCopyRobot != 0) {
                    mCopyRobotInArea = 1;
                }
                mIsRobotInMirror = 1;
            } else {
                mCopyRobotInAreaTimer = 0;
                mIsRobotInMirror = 0;
            }
            mCopyRobotInAreaTimer = mCopyRobotInAreaTimer < 0 ? 0 : mCopyRobotInAreaTimer;
        }
        if (mMirrorAreaTimer == 0) {
            mCopyRobotInAreaTimer = 0;
            atn::EffectManager::GetInstance()->GroupClear(&mMirrorAreaCenter, 0, 1);
        }
    }
    if (mCopyRobotInArea != 0 && wasInArea == 0) {
        SkillEffectManager::GetInstance()->StartGroup11(mCopyRobot);
        atn::EffectManager::GetInstance()->GroupSetFlag(mCopyRobot, 11, atn::eff::NB_EMIT::FLAG_REFLECT_ONLY);
        atn::EffectManager::GetInstance()->GroupSetFlag(mCopyRobot, 11, atn::eff::NB_EMIT::FLAG_REFLECT);
    } else if (mCopyRobotInArea == 0 && wasInArea != 0) {
        SkillEffectManager::GetInstance()->StopGroup11(mCopyRobot);
    }
    if (mMirrorState == MIRROR_STATE_INSIDE) {
        GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_FRIENDS_HOLD_BACK, 1, 0);
        if (mCopyRobot != 0) {
            mCopyRobot->SetModelAttributes(0x20, 1);
            mCopyRobot->SetModelAttributes(0x10, 1);
            mCopyRobot->SetModelAttributes(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER, 1);
            mCopyRobot->StopModelEfp(0);
            mCopyRobot->mDoppelGanger = this;
            if (mActionMode == ACTION_MODE_THROW || mActionMode == ACTION_MODE_DAMAGED ||
                mActionMode == ACTION_MODE_COPY_IN_AREA || mActionMode == ACTION_MODE_ATTACK_SETUP ||
                mActionMode == ACTION_MODE_AFTER_COUNTER ||
                mActionMode == ACTION_MODE_ATTACK) {
                mCopyRobot->SetCopyMode(CopyRobotTask::COPY_MIRROR);
            } else {
                mCopyRobot->SetCopyMode(CopyRobotTask::COPY_CHARA);
            }
        }
        for (int i = 0; i < 32; i++) {
            SkillEffect* effect = SkillEffectManager::GetInstance()->GetEffect(i);
            if (!effect->IsActive() || (effect->mOwner != 0 && effect->mOwner->IsEnemy())) {
                continue;
            }
            if (effect->mSkill == 0 || effect->mSkill->mType != db::Skill::TYPE_MAGIC_CIRCLE) {
                continue;
            }
            if (effect->GetPosition().z > sMirrorCenter.z) {
                const atn::EfpFile* efp = BattleEffSe::GetLoopEfp(effect->mSkill->mEffectId);
                if (efp != 0) {
                    atn::EffectManager::GetInstance()->GroupClear(&mMirrorAreaCenter, 0, 1);
                    mMirrorAreaTimer = 180;
                    mMirrorAreaRadius = 0.8f * effect->GetRadius();
                    mMirrorAreaCenter = effect->GetPosition();
                    mMirrorAreaCenter.z = 2.0f * sMirrorCenter.z - mMirrorAreaCenter.z;
                    if (mMirrorAreaCenter.z + mMirrorAreaRadius > sMirrorCenter.z) {
                        mMirrorAreaCenter.z = sMirrorCenter.z - mMirrorAreaRadius;
                    }
                    if (mCopyRobot != 0 &&
                        (mMirrorAreaCenter - mCopyRobot->GetPosition()).GetLength() <= mMirrorAreaRadius) {
                        if (sMirrorLeftEnd.x > mPosition.x) {
                            mMirrorAreaCenter.x += mMirrorAreaRadius;
                        } else {
                            mMirrorAreaCenter.x -= mMirrorAreaRadius;
                        }
                    }
                    atn::eff::nbEffGroup(&mMirrorAreaCenter, 0);
                    atn::EffectManager::GetInstance()->PlayEfp(*efp, mMirrorAreaCenter, atn::constant::VEC3_ZERO,
                                                               mMirrorAreaRadius / 15.0f);
                    atn::EffectManager::GetInstance()->GroupSetFlag(&mMirrorAreaCenter, 0,
                                                                    atn::eff::NB_EMIT::FLAG_REFLECT_ONLY);
                    atn::EffectManager::GetInstance()->GroupSetFlag(&mMirrorAreaCenter, 0,
                                                                    atn::eff::NB_EMIT::FLAG_REFLECT);
                    if (GameTask::Order()->GetLocalFlag(230) == 0) {
                        GameTask::Order()->SetLocalFlag(230, 1);
                    }
                }
            }
            effect->Finish();
        }
    } else if (mMirrorState == MIRROR_STATE_COMES_OUT) {
        atn::EffectManager::GetInstance()->GroupClear(&mMirrorAreaCenter, 0, 0);
        GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_FRIENDS_HOLD_BACK, 0, 0);
        mMirrorAreaTimer = 0;
        if (mCopyRobot != 0 && mCopyRobot->IsVisible()) {
            mCopyRobot->SetVisible(0);
        }
        if (mCtrlMode != CONTROL_MODE_PROGRAM ||
            (mCtrlModeSub != CTRL_SUB_GRAPPLE && mCtrlModeSub != CTRL_SUB_GRAPPLE_THROWN &&
             mCtrlModeSub != CTRL_SUB_JUMP_AT)) {
            atn::EffectManager::GetInstance()->PlayEfp(mCm007Efp, &mModel, 1.0f);
            atn::SE::Play("SE_EM005_010_1", mPosition, 1.0f, 0, -1);
            if (mWarpPoint != 0) {
                mPosition = mWarpPoint->mPosition;
            }
            ChangeState(MIRROR_STATE_OUTSIDE);
        }
    } else if (mMirrorState == MIRROR_STATE_OUTSIDE) {
        GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_DOPPEL_GANGER_OUTSIDE, 1, 0);
        if (mCopyRobot != 0) {
            if (mSwapHitCount < mSwapHitMax) {
                if (!mCopyRobot->IsVisible()) {
                    mCopyRobot->SetVisible(1);
                }
                if (IsVisible()) {
                    SetVisible(0);
                }
            } else {
                if (mCopyRobot->IsVisible()) {
                    mCopyRobot->SetVisible(0);
                }
                if (!IsVisible()) {
                    SetVisible(1);
                }
            }
            mCopyRobot->mDoppelGanger = this;
            mCopyRobot->SetCopyMode(CopyRobotTask::COPY_DOPPEL_GANGER);
            mCopyRobot->SetModelAttributes(0x20, 0);
            mCopyRobot->SetModelAttributes(0x10, 0);
            mCopyRobot->SetModelAttributes(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER, 0);
            CharaStatus* status = PlayerManager::Order()->GetCharaTop()->GetStatus();
            if (!status->CheckCondition(CharaStatus::COND_CONFUSION)) {
                status->SetConditionWithTime(CharaStatus::COND_FRIENDLY_FIRE, 999999999, 1);
            }
        }
        if (mNextAction.mCommand != BattleCharaTask::NextActionCommand::COMMAND_NONE && --mNextAction.mDelay < 0) {
            if (mCtrlMode == CONTROL_MODE_AI) {
                switch (mNextAction.mCommand) {
                case BattleCharaTask::NextActionCommand::COMMAND_CALL:
                    SetProgramControl(new (MEMORY_TAG_3, "", "", 0) ControlCall(this));
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                    break;
                case BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP:
                    StartBackStep(mNextAction.mPosition, 0);
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_MOTION;
                    mNextAction.mTime = 60;
                    break;
                case BattleCharaTask::NextActionCommand::COMMAND_MOTION:
                    StartOneMotion(MOTION_ID::CH_SK01B, 0, 0, -1.0f, -1.0f);
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                    break;
                case BattleCharaTask::NextActionCommand::COMMAND_SWAP_PLACE:
                    ChangeAction(ACTION_MODE_SWAP_PLACE);
                    StartMotion(MOTION_ID::CH_AVA02, 1, 1.0f);
                    PlayTargetOutEfp();
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                    break;
                }
            } else if (--mNextAction.mTime < 0) {
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
            }
        }
    } else if (mMirrorState == MIRROR_STATE_DEAD) {
        if (mCopyRobot != 0) {
            if (mCopyRobot->IsVisible()) {
                mCopyRobot->SetVisible(0);
            }
            mCopyRobot->SetCopyMode(CopyRobotTask::COPY_DOPPEL_GANGER_NO_EFFECT);
        }
    }

    mActionTimer++;
    if (mAIData.mBattleMode == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else if (GetMirrorState() == MIRROR_STATE_OUTSIDE || GetMirrorState() == MIRROR_STATE_DEAD) {
        if (mActionMode == ACTION_MODE_SWAP_PLACE) {
            UpdateSwapPlace();
        } else {
            if (mCtrlMode == CONTROL_MODE_ACTION) {
                ClearAiAction(0, 1, 1, 1);
                ResetControl(0, 0, 0);
            }
            if (IsDead() &&
                mActionMode != ACTION_MODE_DEAD) {
                SetDead();
            }
            ExecActionModeNpc();
        }
    } else {
        if (mCtrlMode == CONTROL_MODE_AI) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        switch (mActionMode) {
        case ACTION_MODE_ATTACK_SETUP:
            ControlAttackSetup();
            break;
        case ACTION_MODE_ATTACK:
            UpdateAttack();
            break;
        case ACTION_MODE_AFTER_COUNTER:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeAction(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_THROW:
            ControlThrow();
            break;
        case ACTION_MODE_DAMAGED:
            UpdateMirror();
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                ChangeAction(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_COPY_IN_AREA:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeAction(ACTION_MODE_NORMAL);
            }
            break;
        default:
            if (mCtrlMode == CONTROL_MODE_ACTION) {
                SelectNextAction();
            }
            if (mActionMode == ACTION_MODE_NORMAL) {
                UpdateMirror();
            }
            break;
        }
    }
    UpdateStatus();
    Update();
    if ((GetMirrorState() == MIRROR_STATE_OUTSIDE || GetMirrorState() == MIRROR_STATE_DEAD) && mCopyRobot != 0) {
        mColliCapsule.mShape = mCopyRobot->GetColliCapsule()->GetShape();
    }

    UpdateHate();

    if (sIsAreaSearched == 0) {
        if (GameTask::Order()->GetLocalFlag(234) == 0) {
            for (unsigned int i = 0; i < 32; i++) {
                SkillEffect* effect = SkillEffectManager::GetInstance()->GetEffect(i);
                if (effect != 0 && effect->IsActive() && effect->IsSkillChanged()) {
                    GameTask::Order()->SetLocalFlag(234, 1);
                    break;
                }
            }
        }
        sIsAreaSearched = 1;
    }
    if (mMirrorState != MIRROR_STATE_INSIDE && mStatus.IsSilence() &&
        GameTask::Order()->GetLocalFlag(235) == 0) {
        GameTask::Order()->SetLocalFlag(235, 1);
    }
}

void Em005DoppelGanger::UpdateDamageSphere() {
    CharaTask::UpdateDamageSphere();
    if (mDamageSpheres.size() != 0) {
        if (mMirrorState == MIRROR_STATE_INSIDE) {
            mDamageSpheres[0].mRadius = 5.0f;
            mDamageSpheres[0].mPosition += sMirrorNormal * -3.0f;
        } else {
            mDamageSpheres[0].mRadius = 5.0f;
        }
    }
}

void Em005DoppelGanger::Draw() {
    sIsAreaSearched = 0;
    DrawRegister();
}

void Em005DoppelGanger::Damaged(AttackInfo& info, int unused) {
    if (mMirrorState == MIRROR_STATE_INSIDE) {
        if (info.mAttacker == mCopySource) {
            if (mActionMode == ACTION_MODE_COPY_IN_AREA || mActionMode == ACTION_MODE_DAMAGED ||
                mActionMode == ACTION_MODE_AFTER_COUNTER) {
                if (info.mForce.GetSquareLength() > 0.0001f) {
                    info.mForce.Normalize();
                }
                info.mForce *= 8.0f;
                if (GameTask::instance_->GetLocalFlag(233) == 0) {
                    GameTask::instance_->SetLocalFlag(233, 1);
                }
            } else if (info.mSkill != 0) {
                if (info.mSkill->mId == db::SKILL_ID_MELEE) {
                    ResetAction(ACTION_MODE_ATTACK);
                    StartGuardCounter(info.mForce);
                    static_cast<chr::ControlGuardCounter*>(mControl.get())->SetGuarded(1);
                    info.mAttacker->StartGuarded(1);
                    info.mIsPopupShown = 0;
                    info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
                    return;
                }
                if (info.mSkill->mId != db::SKILL_ID_GUARD_COUNTER && info.mSkill->mId != db::SKILL_ID_DEBUG_KILL) {
                    return;
                }
            }
        } else {
            return;
        }
    } else if (mMirrorState == MIRROR_STATE_OUTSIDE && mActionMode == ACTION_MODE_SWAP_PLACE) {
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em005DoppelGanger::DamagedSub(AttackInfo& info) {
    if (mMirrorState == MIRROR_STATE_INSIDE && mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub >= CTRL_SUB_GUARD &&
        mCtrlModeSub <= CTRL_SUB_KNOCKDOWN) {
        mActionMode = ACTION_MODE_DAMAGED;
        mUnk14B4 = 0;
        mActionTimer = 0;
        mHitId = BattleTask::instance_->GetHitId();
    }
    if (IsDead()) {
        if (mMirrorState == MIRROR_STATE_INSIDE) {
            mStatus.mHP = 1.0f;
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
        } else {
            SetDead();
            mActionMode = ACTION_MODE_DEAD;
            StartMotion(MOTION_ID::CH_SK04A, 0, 1.0f);
            AddDefeatExp();
        }
    } else if (mMirrorState == MIRROR_STATE_OUTSIDE && mCtrlModeSub >= CTRL_SUB_GUARD &&
               mCtrlModeSub <= CTRL_SUB_KNOCKDOWN) {
        mSwapHitCount++;
        if (mSwapHitCount >= mSwapHitMax &&
            mNextAction.mCommand != BattleCharaTask::NextActionCommand::COMMAND_SWAP_PLACE) {
            NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_SWAP_PLACE);
            SetNextAction(command);
            if (mCtrlModeSub != CTRL_SUB_KNOCKDOWN && mPushVelocity.GetLength() > 0.01f) {
                mPushVelocity.Normalize();
                mPushVelocity *= 5.0f;
                mGuard = 0;
                StartDamageReaction(mPushVelocity, -1);
            }
        }
    }
}

void Em005DoppelGanger::SetDead() {
    if (mMirrorState == MIRROR_STATE_INSIDE) {
        mStatus.mHP = 1.0f;
        mStatus.ClearCondition(CharaStatus::COND_DEAD);
    } else {
        BattleCharaTask::SetDead();
    }
}

void Em005DoppelGanger::ControlAttackSetup() {
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartAttackSetup(Config::Order()->mAttackSetupTime);
        }
    } else {
        ControlMove();
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_ATTACK_SETUP) {
            if (static_cast<chr::ControlAttackSetup*>(mControl.get())->IsEnd()) {
                ResetAction(ACTION_MODE_ATTACK);
                StartAttackFront(db::GetSkill(db::SKILL_ID_MELEE));
            }
        } else {
            ChangeAction(ACTION_MODE_NORMAL);
        }
    }
}

void Em005DoppelGanger::ControlThrow() {
    if (mAIData.mTarget != 0) {
        atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
        mRotation = atn::GetRotationFromDirection(direction);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ChangeAction(ACTION_MODE_NORMAL);
    } else if (fabsf(mModel.GetMotionFrame(0) - 58.0f) < FLT_EPSILON) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_PIE);
        atn::Vector3 position = mPosition;
        if (mCopyRobot != 0) {
            position = mCopyRobot->GetModel()->GetNodeMatrix("rightwepoint")->GetTranslation();
            position.z = 2.0f * sMirrorCenter.z - position.z;
        }
        atn::Vector3 direction = atn::GetFront(mRotation);
        BattleTask::Order()->Throw(this, skill, position, direction, 0, 0, 0, 0.0f, 1.0f);
    }
}

void Em005DoppelGanger::PlayTargetOutEfp() {
    if (mCopyRobot != 0) {
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::GetInstance()->PlayEfp(mBs038aEfp, mCopyRobot->GetModel(), 1.0f);
    }
}

void Em005DoppelGanger::UpdateHate() {
    BattleTask::HateStruct* hate = BattleTask::Order()->GetHateStruct(this);
    if (hate != 0) {
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            int index = hate->GetCharaIndex(player);
            if (index >= 0) {
                if (mMirrorState == MIRROR_STATE_INSIDE) {
                    hate->mHateRate[index] = player == mCopySource ? 1.0f : 0.0f;
                } else {
                    hate->mHateRate[index] = 1.0f;
                }
            }
        }
    }
}

void Em005DoppelGanger::SelectNextAction() {
    if (mActionChosen == 0) {
        mNextActionTimer--;
        if (mIsRobotInMirror == 0 && mNextActionTimer < 0) {
            mNextActionTimer = 240;
            mActionChosen = 1;
            if (mAfterCounterRequest != 0) {
                mUnk1514 = 0;
                mAfterCounterRequest = 0;
                ChangeAction(ACTION_MODE_AFTER_COUNTER);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 0, 1, 0.1f, 1);
                mModel.SetMotionSpeed(0, 1.3f);
            } else {
                float distance = 1e16f;
                if (mAIData.mTarget != 0) {
                    atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
                    direction.y = 0.0f;
                    distance = direction.GetLength();
                }
                if (distance < 40.0f) {
                    ResetAction(ACTION_MODE_ATTACK_SETUP);
                    StartMotion(MOTION_ID::CH_SK03A, 0, 1.0f);
                } else {
                    ChangeAction(ACTION_MODE_THROW);
                    StartMotion(MOTION_ID::CH_SK02A, 1, 1.0f);
                    PlayTargetEfp();
                }
            }
        } else if (mMirrorAreaTimer > 0 && mCopyRobotInAreaTimer > 30) {
            ChangeAction(ACTION_MODE_COPY_IN_AREA);
            StartMotion(MOTION_ID::CH_SK04B, 1, 1.0f);
            mCopyRobotInAreaTimer = 0;
            mMirrorAreaTimer = mMirrorAreaTimer < 60 ? mMirrorAreaTimer : 60;
            if (GameTask::instance_->GetLocalFlag(231) == 0) {
                GameTask::instance_->SetLocalFlag(231, 1);
            }
        }
    } else {
        mActionChosen = 0;
        ChangeAction(ACTION_MODE_NORMAL);
    }
}

void Em005DoppelGanger::UpdateMirror() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        ControlMove();
        if (mCtrlModeSub == CTRL_SUB_GRAPPLE_THROWN) {
            if (fabsf(mModel.GetMotionFrame(0) - 43.0f) < FLT_EPSILON) {
                atn::EffectManager::instance_->PlayEfp(mCm007Efp, &mModel, 1.0f);
                atn::SE::Play("SE_EM005_010_1", mPosition, 1.0f, 0, -1);
            }
            if (fabsf(mModel.GetMotionFrame(0) - 55.0f) < FLT_EPSILON) {
                if (mWarpPoint != 0) {
                    mPosition = mWarpPoint->mPosition;
                }
                ChangeState(MIRROR_STATE_OUTSIDE);
            }
        }
    } else {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mCopySource != 0) {
            mPosition = mCopySource->GetPosition();
            mPosition.z = 2.0f * sMirrorCenter.z - mPosition.z;
            atn::Vector3 direction = atn::GetFront(mCopySource->GetRotation());
            float angle = acos(-1.0f * direction.Dot(sMirrorNormal));
            if (direction.x < 0.0f) {
                angle *= -1.0f;
            }
            mRotation.y = angle;
        }
    }
}

void Em005DoppelGanger::ControlDeadNpc() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mCm007Efp2, &mModel, 1.0f);
            }
        } else {
            mDeadDone = 1;
            Deactivate();
        }
    } else {
        mDeadTime = 30;
        if (fabsf(mModel.GetMotionFrame(0) - 40.0f) < FLT_EPSILON) {
            atn::EffectManager::instance_->PlayEfp(mCm007Efp, &mModel, 1.0f);
            atn::SE::Play("SE_EM005_010_1", mPosition, 1.0f, 0, -1);
        }
        if (fabsf(mModel.GetMotionFrame(0) - 50.0f) < FLT_EPSILON) {
            ChangeState(MIRROR_STATE_DEAD);
        }
    }
}

void Em005DoppelGanger::UpdateAttack() {
    atn::Vector3 rotation = mRotation;
    if (IsAttackEnd()) {
        if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
            ChangeAction(ACTION_MODE_AFTER_COUNTER);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 0, 1, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.3f);
        } else if (mCtrlModeSub == CTRL_SUB_GUARDED || mCtrlModeSub == CTRL_SUB_DAMAGE) {
            mActionMode = ACTION_MODE_DAMAGED;
        } else {
            ChangeAction(ACTION_MODE_NORMAL);
        }
    } else {
        ControlMove();
        if (BattleTask::instance_ != 0 && IsHitFrame()) {
            CalcBaseMatrix();
            const db::Skill* skill;
            if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
                skill = db::GetSkill(db::SKILL_ID_GUARD_COUNTER_ENEMY);
            } else {
                skill = db::GetSkill(db::SKILL_ID_MELEE);
            }
            BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
        }
    }
}

void Em005DoppelGanger::UpdateSwapPlace() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        atn::static_vector<CharaTask*, 8> targets;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            CharaTask* chara = player;
            if (!chara->IsPlayer() && chara->IsLiving()) {
                if (chara->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
                    bool isBusy = false;
                    switch (chara->GetCtrlModeSub()) {
                    case CTRL_SUB_ATTACK:
                    case CTRL_SUB_CHANT:
                    case CTRL_SUB_DIVE:
                    case CTRL_SUB_GUARD:
                    case CTRL_SUB_DAMAGE:
                        isBusy = true;
                        break;
                    }
                    if (isBusy) {
                        continue;
                    }
                } else if (chara->GetCtrlMode() != CONTROL_MODE_AI) {
                    continue;
                }
                if (!targets.full()) {
                    targets.push_back(chara);
                }
            }
        }
        if (targets.size() != 0) {
            CharaTask* target = targets[rand() % targets.size()];
            atn::Vector3 position = target->GetPosition();
            atn::Vector3 rotation = target->GetRotation();
            target->SetPosition(mPosition);
            target->SetRotation(mRotation);
            target->StartLookAround(90);
            mPosition = position;
            mRotation = rotation;
        }
        mSwapHitCount = 0;
        ChangeAction(ACTION_MODE_NORMAL);
    }
}

// Removed by the linker. Reconstructed from the 0.7f and 10.0f (0x8088339C) in front of the 110.0f of
// ControlCall::Execute, which has the same expression; the name and body are not proven. Follows the public
// decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
atn::Vector3 GetCallPosition(const atn::Vector3& center, const atn::Vector3& direction, float radius) {
    atn::Vector3 position = center + direction * radius * 0.7f;
    position.y += 10.0f;
    return position;
}

// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
int ControlCall::Execute() {
    int result = 0;
    const CharaTask* owner = mOwner;
    SkillEffect* effect = 0;
    for (int i = 0; i < 32; i++) {
        SkillEffect* other = SkillEffectManager::instance_->GetEffect(i);
        if (other->IsActive() && other->mOwner == mOwner && other->mSkill != 0 &&
            other->mSkill->mType == db::Skill::TYPE_RECOVER_CIRCLE) {
            effect = other;
            break;
        }
    }
    if (effect == 0) {
        result = 1;
    }
    if (effect != 0 && owner->GetModel()->GetMotionFrame(0) >= 110.0f) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy != mOwner && enemy->IsLiving() &&
                !enemy->IsUntargetable()) {
                atn::Vector3 direction = enemy->GetPosition() - effect->GetPosition();
                direction.y = 0.0f;
                if (direction.GetLength() > effect->GetRadius()) {
                    direction.Normalize();
                    BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP);
                    command.mDelay = rand() % 10;
                    command.mPosition = effect->GetPosition() + direction * effect->GetRadius() * 0.7f;
                    atn::Vector3 start = effect->GetPosition();
                    atn::Vector3 end = command.mPosition;
                    start.y += 10.0f;
                    end.y += 10.0f;
                    atn::ColliResult entry;
                    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                                  enemy->GetColliMask() |
                                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                        command.mPosition = entry.mContact;
                    }
                    start = command.mPosition;
                    end = command.mPosition;
                    start.y += 10.0f;
                    end.y -= 10.0f;
                    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                                  enemy->GetColliMask() |
                                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                        command.mPosition = entry.mContact;
                    }
                    start = command.mPosition;
                    start.y += 5.0f;
                    if (atn::ColliList::GetInstance()->FindSphereHit(&entry, start, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                                     5.0f,
                                                                  enemy->GetColliMask() |
                                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                        command.mPosition = entry.mPosition;
                        command.mPosition.y -= 5.0f;
                    }
                    enemy->SetNextAction(command);
                } else {
                    BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP);
                    command.mDelay = rand() % 10;
                    command.mPosition = mOwner->GetPosition();
                    enemy->SetNextAction(command);
                }
            }
        }
        result = 1;
    }
    mOwner->MoveWithTurn(0.0f, mOwner->GetRotation(), 1.0f, 0);
    return result;
}

// Removed by the linker. Reconstructed from the texts "em005_DoppelGanger" (0x80743BF4) and "DebugDisp" behind those of
// Execute, from the members mMindows and mDebugDisp and from Em203GreaterDaemonRed::SetMindows;
// the name and body are not proven.
void Em005DoppelGanger::SetMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em005_DoppelGanger");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}
