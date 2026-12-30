#include "BattleCharaTask.h"

#include "CoopPlayers.h"
#include "AIManager.h"
#include "ApplySkill.h"
#include "Arms.h"
#include "BattleResult.h"
#include "BattleTask.h"
#include "Protector.h"
#include "Config.h"
#include "CrossbowMenuTask.h"
#include "GameTask.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "EquipItemData.h"
#include "Event/Manager.h"
#include "EventHookList.h"
#include "GameScene.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "HomingBullet.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "PopupTask.h"
#include "SetConfig.h"
#include "SkillEffectManager.h"
#include "TacView.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlAttack.h"
#include "chr/ControlAttractHateCharge.h"
#include "chr/ControlBase.h"
#include "chr/ControlCharge.h"
#include "db/CharaParam.h"
#include "db/Database.h"
#include "db/Growth.h"
#include "db/Item.h"
#include "db/LevelEquip.h"
#include "db/MotionTable.h"
#include "db/Skill.h"
#include "gmk/Item.h"
#include "gmk/ScriptParam.h"
#include "macros.h"
#include "SpecialEnemyBase.h"


#include <boost/bind.hpp>
#include <boost/tokenizer.hpp>
#include <math.h>
#include <stdlib.h>
#include <wchar.h>

// Covers 0x800E2AF8-0x800EF3EC.

static const char* const SE_NAMES[] = {
    "SE_BTCOM_009", "SE_BTCOM_009", "SE_BTCOM_023", "SE_BTCOM_078", "SE_BTCOM_101", 0};

// 0x800E2AF8
BattleCharaTask::BattleCharaTask(atn::Task* parent, int type, int charaId)
    : CharaTask(parent, type, charaId), mNextAttackTime(0), mAttractChara(0), mUnk142C(0), mAttractHateWait(0),
      mDeadTime(0), mGimmick(0), mHideSideWait(0), mLastTarget(0), mReviveTime(0), mTargetMode(TARGET_MODE_AUTO),
      mInfoDistanceRate(1.0f), mSkillPackNo(0), mUnk1460(0), mMagicPoint(0), mSpecialType(SpecialEnemyBase::TYPE_NONE),
      mInfoOffsetY(0.0f), mHideEndWait(0), mTouchHelpWait(0), mUseHateLinePosition(0), mHasNextAttack(0),
      mAttackGuarded(0), mUnk14A8_08(0), mShowHateLine(1), mIsComPlayer(0), mUseAttackedSpecial(0) {
    if (mParam != 0) {
        for (int i = 0; i < 4; i++) {
            EquipArms(mParam->mArmsCategories[i], mParam->mArmsNumbers[i], i);
        }
        if (charaId == db::CHARA_ID_KANAN && GameTask::instance_ != 0 &&
            GameTask::instance_->GetChapterNo() == 405000) {
            mHasCrossbow = 1;
            EquipArms(1, db::GetLevelCrossbowIdByLevel(4, 1), -1);
        }
    }
    mHateLinePosition = mColliCapsule.GetStart();
    mHateLineRadius = mColliCapsule.GetRadius();
    if (MP::Manager2::instance_ != 0) {
        bool none = true;
        for (unsigned int i = 0; i < mArms.size(); i++) {
            if (mArms[i]->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
                none = false;
            }
        }
        if (none) {
            if (mCharaId == db::CHARA_ID_MP_BERITH) {
                EquipArms(1, 118, -1);
            } else {
                EquipArms(1, 581, -1);
            }
            mHasCrossbow = 1;
        }
    }
    if (mCharaId == db::CHARA_ID_MP_ZESHA || mCharaId == db::CHARA_ID_MP_ZEFA) {
        mNoSubArmsTurn = 1;
    }
}

// 0x800E2D4C
BattleCharaTask::~BattleCharaTask() {
    if (mGimmick != 0 && GimmickManager::instance_ != 0) {
        mGimmick->DeleteTask();
    }
}

// 0x800E2DD4
bool BattleCharaTask::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (result) {
        mUseAttackedSpecial = mType == TYPE_ENEMY && mSpecialType == SpecialEnemyBase::TYPE_NONE;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
            if ((mPointFlags & gs::NpcSetPoint::FLAG_SUMMONED) == gs::NpcSetPoint::FLAG_SUMMONED &&
                MP::Manager2::instance_ == 0) {
                mGimmick->Slot24(10020, 1);
            } else if (mCharaId == db::CHARA_ID_LIZARD_BLADE && GameTask::instance_ != 0 &&
                       GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
                mGimmick->Slot24(10055, 1);
            }
        }
        if (mCharaId == db::CHARA_ID_TRISTA || mCharaId == db::CHARA_ID_TASHA || mCharaId == db::CHARA_ID_TASHA_2) {
            SkillPack skill;
            skill.mSkillIds[0] = db::SKILL_ID_SONIC_BLADE;
            mStatus.SetSkillPack(3, skill);
            mStatus.SetTensionRate(2.0f);
        }
        if (GetIdNameType() == 1 && GetIdNameNumber() / 10000 == 305) {
            mCharaFlags |= CHARA_FLAG_INVINCIBLE;
            for (unsigned int i = 0; i < mDamageSpheres.size(); i++) {
                mDamageSpheres[i].mFlags |= DamageSphere::FLAG_NO_TARGET;
            }
        }
    }
    return result;
}

// 0x800E2FE0
void BattleCharaTask::ExecuteChara() {
    mHideEndWait--;
    mTouchHelpWait = mTouchHelpWait - 1 < 0 ? 0 : mTouchHelpWait - 1;
    if (mNextAction.mCommand != BattleCharaTask::NextActionCommand::COMMAND_NONE && --mNextAction.mDelay < 0) {
        if ((GetType() == TYPE_PLAYER && mCtrlMode == CONTROL_MODE_PLAYER) ||
            ((IsFriend() || IsEnemy()) &&
             (mCtrlMode == CONTROL_MODE_AI ||
              (mCtrlMode == CONTROL_MODE_POINT_MOVE && mAIData.mPick.HasState() &&
               mNextAction.mCommand == BattleCharaTask::NextActionCommand::COMMAND_PICK_STATE)))) {
            switch (mNextAction.mCommand) {
            case BattleCharaTask::NextActionCommand::COMMAND_NONE:
            case BattleCharaTask::NextActionCommand::COMMAND_3:
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP:
                StartBackStep(mNextAction.mPosition,
                              mNextAction.mNextCommand == BattleCharaTask::NextActionCommand::COMMAND_PROVOKE);
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                if (mNextAction.mNextCommand > 0) {
                    NextActionCommand command(mNextAction.mNextCommand);
                    command.mPosition = mNextAction.mPosition;
                    command.mArgument = mNextAction.mArgument;
                    mNextAction = command;
                }
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_MOTION:
                StartOneMotion(MOTION_ID::CH_WTN01, 1, 120, -1.0f, -1.0f);
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_4:
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_ATTRACT_HATE:
                if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_PLAY) {
                    Config* config = Config::instance_;
                    const HateParam* hate = GetHateParam(config->mAttractHate.mParamIndex);
                    AttractHateParam param;
                    param.mUnk00 = 1.0f;
                    param.mKeepTime = hate->mKeepFrame;
                    param.mDecayTime = hate->mDecayFrame;
                    param.mAttackedDelay = config->GetPlayerConfig().mHateAttackedDelayFrame;
                    StartAttractHate(param);
                    mUnk14A8_08 = 1;
                    mAttractChara = this;
                    mAttractHateWait = config->mAttractHate.mCoolDownFrame;
                    if (BattleTask::instance_ != 0) {
                        BattleTask::instance_->AddAttractHateMorale();
                    }
                    BattleTask::instance_->PlayAttractHateStartEfp(this, &mModel, 1);
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                }
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_CHARGE_ATTACK: {
                const db::Skill* skill = GetCharaSkill(this, PlayerSkillParam::SKILL_AI_ATTACK_1);
                SetSkill(skill);
                SetProgramControl(
                    new (MEMORY_TAG_0, "", "", 0) chr::ControlChargeAttack(this, mNextAction.mPosition, 1));
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                break;
            }
            case BattleCharaTask::NextActionCommand::COMMAND_SKILL_EFFECT:
                if (SkillEffectManager::instance_ != 0) {
                    const db::Skill* skill = db::GetSkill(mNextAction.mArgument);
                    SkillEffectManager::instance_->Play(skill, this, this, atn::constant::VEC3_ZERO, mRotation, 1.0f,
                                                        0);
                }
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_PROVOKE:
                if (SkillEffectManager::instance_ != 0) {
                    const db::Skill* skill = db::GetSkill(mNextAction.mArgument);
                    SkillEffectManager::instance_->Play(skill, this, this, atn::constant::VEC3_ZERO, mRotation, 1.0f,
                                                        boost::bind(&TacView::EndProvoke, TacView::instance_, _1));
                    if (GameVoice::instance_ != 0) {
                        GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f,
                                                              10.0f);
                    }
                }
                mProvoking = 1;
                mProvokeStartTime = GameTask::instance_ != 0 ? GameTask::instance_->mPlayTime : 0;
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_FOLLOW_PLAYER:
                if (mCtrlMode == CONTROL_MODE_AI && !mHide) {
                    MoveToChara(PlayerManager::instance_->GetCharaTop(), 30.0f, 0);
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                }
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_SEIREN_ATTACK:
                if (GameTask::instance_->RequestActionCamera(this)) {
                    const db::Skill* skill = GetCharaSkill(this, PlayerSkillParam::SKILL_TENSION_MAX);
                    SetSkill(skill);
                    SetProgramControl(new (MEMORY_TAG_0, "", "", 0)
                                          chr::ControlQuarkSeirenAttack(this, mNextAction.mPosition, 1, 150.0f));
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                }
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_FINISH_MAGIC:
                if (GameTask::instance_->RequestActionCamera(this)) {
                    const db::Skill* skill = GetCharaSkill(this, PlayerSkillParam::SKILL_TENSION_MAX);
                    SetSkill(skill);
                    mPosition.y += 18.0f;
                    mSkillTarget = this;
                    mProgramAction.mTarget = mNextAction.mPosition;
                    if ((mProgramAction.mTarget - mPosition).GetSquareLengthXZ() > 0.01f) {
                        mRotation.y = atn::GetRotationFromDirection(mProgramAction.mTarget - mPosition).y;
                    }
                    StartMagic(1, 1.0f);
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                }
                break;
            case BattleCharaTask::NextActionCommand::COMMAND_PICK_STATE:
                if (mAIData.mPick.HasState() && (!mAIData.mPick.IsNotSearching() || mNextAction.mArgument == 1)) {
                    mAIData.mPick.SetState(this, mNextAction.mArgument);
                }
                mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                break;
            }
        } else {
            switch (mNextAction.mCommand) {
            case BattleCharaTask::NextActionCommand::COMMAND_3:
            case BattleCharaTask::NextActionCommand::COMMAND_4:
            case BattleCharaTask::NextActionCommand::COMMAND_ATTRACT_HATE:
            case BattleCharaTask::NextActionCommand::COMMAND_PICK_STATE:
                break;
            default:
                if (--mNextAction.mTime < 0) {
                    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
                }
                break;
            }
        }
    }
    UpdateStatus();
    if (Event::Manager::s_Instance == 0 || Event::Manager::s_Instance->IsBlackMaskShown() == 0) {
        UpdateArmsEfp(mMainArms);
        if (mSubArms != 0) {
            UpdateArmsEfp(mSubArms);
        }
    }
    if (MP::Manager2::instance_ != 0 && mActionMode != ACTION_MODE_DEAD) {
        mReviveTime = 0;
    }
    if (mType == TYPE_PLAYER && !mStatus.CheckCondition(CharaStatus::COND_SHADE)) {
        if (IsDead() && mActionMode != ACTION_MODE_DEAD) {
            SetDead();
        }
        if (mMainArms != 0) {
            ExecActionMode();
        } else if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else {
            ControlAction();
        }
        atn::Vector3 position;
        atn::Vector3 direction;
        CalcShotPosition(position, direction, 0);
        mAimDirection = direction;
    } else {
        if (IsDead() && mActionMode != ACTION_MODE_DEAD) {
            SetDead();
        }
        if (mRemote) {
            if (mActionMode == ACTION_MODE_DEAD) {
                ControlDeadNpc();
            }
        } else if (mMainArms != 0) {
            ExecActionModeNpc();
        } else if (mActionMode == ACTION_MODE_DEAD) {
            ControlDeadNpc();
        } else {
            ControlAction();
        }
    }
    if (mType != TYPE_ENEMY) {
        if (!IsPausedTask()) {
            Update();
        }
    } else if (!IsPausedTask() && !mInactive) {
        Update();
    } else {
        float squareLength = atn::RenderManager::instance_->GetViewSquareDistance(mPosition);
        UpdateEquipModels(squareLength);
    }
    if (mType == TYPE_ENEMY && IsLiving() && !IsUntargetable() && mAIData.mBattleMode != 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0) {
            atn::Vector3 diff = mPosition - player->GetPosition();
            if (fabsf(diff.y) >= 400.0f) {
                SetDead();
                StartKnockdown(-GetDirection(), -1, 0);
            }
        }
    }
}

// Was one of the hits guarded (AttackInfo::FLAG_GUARDED)?
// Inlined in BattleCharaTask::ExecActionMode and ExecActionModeNpc, the name is descriptive.
static inline bool HasGuardedHit(const AttackResult* results, int num) {
    bool hit = false;
    for (int i = 0; i < num; i++) {
        if ((results[i].mFlags & 8) == 8) {
            hit = true;
        }
    }
    return hit;
}

// 0x800E3F5C
void BattleCharaTask::UpdateAimTarget() {
    if (GameTask::instance_ == 0 || BattleTask::instance_ == 0) {
        return;
    }
    atn::ColliBase* colli = 0;
    int enemy = 0;
    int gimmick = 0;
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_SHOOT ||
        GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_CROUCH) {
        const atn::Camera& camera = atn::RenderManager::instance_->GetCamera();
        atn::Vector3 position = GetNearestViewRayPoint();
        atn::Vector3 direction = camera.GetDirection();
        float length = MAX(800.0f, mStatus.mBaseParam.mRange);
        atn::Vector3 start;
        start = position;
        atn::Vector3 end = position + direction * length;
        atn::ColliResult entry;
        unsigned int mask = atn::ColliAttribute::FLAG_PASS_SHOT;
        if (scene != 0 && scene->GetMap() != 0 && scene->GetMap()->GetMapType() == MapTask::MAP_TYPE_TOWN) {
            mask = atn::ColliAttribute::FLAG_PASS_SIGHT;
        }
        bool hit = false;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, &mColliCapsule, 0) != 0 &&
            entry.mOwner != 0 &&
            (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
            CharaTask* chara = (CharaTask*)entry.mOwner->GetOwner();
            enemy = 0;
            if (chara->IsSameSide(this, 1) == 0 && !chara->IsNpc()) {
                enemy = 1;
            }
            if (chara->CheckFlag(CHARA_FLAG_OTHER_SIDE)) {
                enemy = !enemy;
            }
            hit = true;
            if (scene != 0 && scene->HasCameraPage(chara) != 0 && scene->IsCameraOnChara(chara, 0, 80.0f) == 0) {
                hit = false;
                enemy = 0;
            }
        }
        if (!hit && scene != 0) {
            gimmick = scene->IsCameraOnHostileSphere(this);
        }
        colli = entry.mOwner;
    }
    BattleTask::instance_->SetAimTarget(colli, enemy, gimmick);
}

// 0x800E41FC
void BattleCharaTask::Draw() {
    DrawRegister();
    if (Config::instance_->mDrawCharaColli != 0) {
        atn::DrawHelper::instance_->DrawFan(mPosition.x, mPosition.y + 3.0f, mPosition.z, mRotation.y, 0.0f, 12.0f,
                                            (float)M_PI / 2.0f, 20, 0xFFFF0000);
    }
}

// 0x800E426C
void BattleCharaTask::DrawReticle() {
    BattleTask::instance_->DrawReticle(0);
}

// 0x800E4278
void BattleCharaTask::ControlButtons(GameTask* task) {
    int isReset = 1;
    if (mCtrlMode == CONTROL_MODE_PLAYER) {
        isReset = 0;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM &&
        ((mCtrlModeSub >= 60 && mCtrlModeSub <= CTRL_SUB_SITTING) || mCtrlModeSub == CTRL_SUB_SHOOT)) {
        isReset = 0;
    }
    if (mCtrlMode == CONTROL_MODE_LOCK && mCrouch &&
        Config::instance_->GetKeyInput().On(CharaPadData::ACTION_HIDE_SIDE) != 0) {
        isReset = 0;
    }
    Config::instance_->GetKeyInput().Update(isReset);

    Config* config = Config::instance_;
    GameCamera* camera = &task->GetCamera();
    int helpAction = GameUI::instance_->mLastButtonRHelp.mAction;
    int helpHasPriority = GameUI::instance_->mLastButtonRHelp.mHasPriority;
    GameUI::IconInfo help;
    help.mAction = GameUI::instance_->mButtonRHelp.mAction;
    bool done = false;
    if (mLockOnTarget != 0) {
        if (!mLockOnTarget->IsLiving() || GetHide() || GetCrouch() || mLockOnTarget->IsUntargetable()) {
            SetPlayerTarget(0, 0);
        } else if (!GetGuard() && Config::Order()->GetKeyInput().On(CharaPadData::ACTION_ROLL_BACK) != 0) {
            SetPlayerTarget(0, 0);
        } else if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHANT) {
            SetPlayerTarget(0, 0);
        }
    }
    if (mCtrlMode == CONTROL_MODE_PLAYER && !mSwallowed) {
        if (GetCrouch()) {
            if (camera->GetMode() == camera->GetPrevMode()) {
                atn::Vector3 rotation = mRotation;
                rotation.y = (float)M_PI + camera->GetCamera().GetRotation().y;
                mRotation = rotation;
            }
            if (GetInWater()) {
                SetCrouch(0);
            }
            if (mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
                help.mAction = GameUI::IconInfo::ICON_BOWGUN;
            }
        } else if (!HasCannonball() && !GetInWater() && !HasDragTarget()) {
            if (GetHide()) {
                if (GetHideSide() != CharaPointMove::HIDE_SIDE_NONE) {
                    if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_HIDE_SIDE) == 0) {
                        EndHideSide();
                    }
                    if (mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
                        help.mAction = GameUI::IconInfo::ICON_BOWGUN;
                    }
                } else {
                    mHideSideWait--;
                    if (!GetGuard()) {
                        bool found = false;
                        int side = FindHideSide();
                        atn::Vector3 stick;
                        stick.x = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
                        stick.y = 0.0f;
                        stick.z = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
                        float length = stick.GetLength();
                        atn::Vector3 rotation = GetStickRotation();
                        float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
                        if (length > 0.4f) {
                            if (side != CharaPointMove::HIDE_SIDE_NONE &&
                                (side != CharaPointMove::HIDE_SIDE_OVER || mHideEdgeKind == 1) && CanSlash() != 0 &&
                                mCarriedChara == 0) {
                                BattleTask::LockOnPoint point;
                                bool hit = BattleTask::instance_->FindSlashLockOnPoint(point, this, rotation, 80.0f,
                                                                                       M_PI / 2);
                                if (hit) {
                                    help.mAction = GameUI::IconInfo::ICON_SLASH;
                                    found = true;
                                    help.mTarget = point.mChara;
                                }
                                if (hit && helpAction == 10 &&
                                    Config::Order()->GetKeyInput().Press(SetConfig::instance_->IsAutoAttack()
                                                                         ? CharaPadData::ACTION_INTERACT
                                                                         : CharaPadData::ACTION_ATTACK) != 0) {
                                    int kind = 0;
                                    if (side == CharaPointMove::HIDE_SIDE_OVER) {
                                        kind = 2;
                                    }
                                    atn::Vector3 direction = point.mPosition - mPosition;
                                    direction.y = 0.0f;
                                    if (direction.GetSquareLength() > 0.001f) {
                                        direction.Normalize();
                                    } else {
                                        direction = GetDirection();
                                    }
                                    if (side == CharaPointMove::HIDE_SIDE_OVER) {
                                        if (direction.Dot(GetDirection()) < 0.0f) {
                                            kind = 0;
                                        }
                                    } else if (side == CharaPointMove::HIDE_SIDE_END) {
                                        if (direction.Dot(GetDirection()) > 0.0f) {
                                            mPosition += mHideDirection * 5.0f;
                                        }
                                    } else if (side == CharaPointMove::HIDE_SIDE_START) {
                                        if (direction.Dot(GetDirection()) > 0.0f) {
                                            mPosition += mHideDirection * -5.0f;
                                        }
                                    }
                                    EndHide();
                                    StartSkill(db::SKILL_ID_SLASH, 0, point.mChara, &point.mPosition, kind,
                                               ATTACK_BONUS_NONE);
                                    done = true;
                                }
                            }
                            int action = -1;
                            atn::Vector3 move;
                            int hidePointNo;
                            if ((side == CharaPointMove::HIDE_SIDE_END && angle > M_PI / 4 && angle < M_PI * 3 / 4) ||
                                (side == CharaPointMove::HIDE_SIDE_START && angle < -M_PI / 4 &&
                                 angle > -M_PI * 3 / 4)) {
                                if (task->FindHideWay(&move, &hidePointNo, this) != 0) {
                                    action = GameUI::IconInfo::ICON_SWAT;
                                } else if (mCarriedChara == 0) {
                                    action = GameUI::IconInfo::ICON_DIVE;
                                }
                            }
                            if (action == -1 && mCarriedChara == 0 &&
                                (side == CharaPointMove::HIDE_SIDE_START || side == CharaPointMove::HIDE_SIDE_END) &&
                                fabsf(angle) < M_PI / 4) {
                                action = GameUI::IconInfo::ICON_COVERSLIP;
                            }
                            if (action == -1 && mCarriedChara == 0 && side == CharaPointMove::HIDE_SIDE_OVER &&
                                fabsf(angle) < M_PI / 4 &&
                                mHideEdgeKind == 1) {
                                action = GameUI::IconInfo::ICON_MOUNTLE;
                            }
                            if (action != -1) {
                                if (!found) {
                                    help.mAction = action;
                                    if (action == GameUI::IconInfo::ICON_COVERSLIP) {
                                        help.mAction = GameUI::IconInfo::ICON_DIVE;
                                    }
                                    found = true;
                                }
                                if (!done &&
                                    Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT) != 0) {
                                    if (action == GameUI::IconInfo::ICON_MOUNTLE) {
                                        StartMountle(mHideDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)));
                                    } else if (action == GameUI::IconInfo::ICON_COVERSLIP) {
                                        StartCoverSlip();
                                    } else if (action == GameUI::IconInfo::ICON_DIVE) {
                                        StartDive(FindHideSide() == CharaPointMove::HIDE_SIDE_START
                                                  ? -mHideDirection : mHideDirection);
                                    } else if (action == GameUI::IconInfo::ICON_SWAT) {
                                        StartSwatTurn(move, hidePointNo);
                                        mHideSideWait = 8;
                                    }
                                    done = true;
                                }
                            }
                        }
                        if (!found) {
                            help.mAction = GameUI::IconInfo::ICON_COVER_CANCEL;
                            if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_HIDE) != 0) {
                                EndHide();
                                mHideEndWait = 2;
                                done = true;
                            }
                        }
                    }
                    if (mHide && mCarriedChara == 0 &&
                        Config::instance_->GetKeyInput().On(CharaPadData::ACTION_HIDE_SIDE) != 0 &&
                        mHideSideWait <= 0) {
                        StartHideSide();
                    }
                    if (!GetCrouch() && !IsHidingAtSide() && mCarriedChara == 0 &&
                        FindHideSide() != CharaPointMove::HIDE_SIDE_NONE &&
                        Config::instance_->GetKeyInput().IsPadDisable() == 0 &&
                        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF) == 0) {
                        GameUI* ui = GameUI::instance_;
                        GameUI::IconInfo mark;
                        mark.mAction = GameUI::IconInfo::ICON_SEEK;
                        ui->mButtonLHelp = mark;
                    }
                }
            } else {
                bool found = false;
                if (help.mAction == -1 && mCarriedChara == 0) {
                    GimmickCommon* gimmick = task->FindUsableGimmick();
                    if (gimmick != 0) {
                        int push = 0;
                        if (gimmick->GetKind() == GimmickCommon::KIND_BRAZIER) {
                            found = true;
                            help.mAction = gimmick->mHelpAction;
                            help.mGimmickAction = gimmick->mHelpGimmickAction;
                            push = Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT) != 0 ||
                                   Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ATTACK) != 0;
                        } else if (gimmick->GetKind() == GimmickCommon::KIND_SAVE_POINT ||
                                   gimmick->GetKind() == GimmickCommon::KIND_LEMON_BUCKET ||
                                   gimmick->GetKind() == GimmickCommon::KIND_RANDOM_MERCHANT ||
                                   gimmick->GetKind() == GimmickCommon::KIND_AUGUR) {
                            found = true;
                            help.mAction = gimmick->mHelpAction;
                            help.mGimmickAction = gimmick->mHelpGimmickAction;
                            push = Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT) != 0 ||
                                   Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0;
                        } else if (gimmick->GetKind() == GimmickCommon::KIND_ITEM) {
                            bool enable = !mGuard;
                            if (config->GetPlayerConfig().mNewDiveMode == 2 && mMainArms != 0 &&
                                Config::instance_->GetKeyInput().GetStick(0) > 0.4f) {
                                enable = false;
                            }
                            if (enable) {
                                static_cast<gmk::Item*>(gimmick)->SetTargeted();
                                found = true;
                                push = Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT);
                            }
                        } else {
                            bool enable = !mGuard;
                            if (config->GetPlayerConfig().mNewDiveMode == 2 && mMainArms != 0 &&
                                Config::instance_->GetKeyInput().GetStick(0) > 0.4f) {
                                enable = false;
                            }
                            if (enable) {
                                found = true;
                                help.mAction = gimmick->mHelpAction;
                                help.mGimmickAction = gimmick->mHelpGimmickAction;
                                push = Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT);
                            }
                        }
                        if (found && push != 0) {
                            if (gimmick->GetKind() == GimmickCommon::KIND_BRAZIER) {
                                StartSkill(db::SKILL_ID_MELEE, 0, 0, &gimmick->GetPosition(), 0, ATTACK_BONUS_NONE);
                            } else {
                                gimmick->Operate(this);
                            }
                            done = true;
                        }
                    }
                }
                if (!found && helpHasPriority == 0) {
                    GameScene::HideWall hide;
                    if (!mGuard && task->FindHideWall(&hide, this, 1, 0) != 0) {
                        help.mAction = GameUI::IconInfo::ICON_COVER;
                        found = true;
                        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_HIDE) != 0) {
                            StartHide(hide, 0);
                            mHideSideWait = 8;
                            done = true;
                        }
                    }
                    if (mTouchHelpWait <= 0 &&
                        (help.mAction == -1 || Config::instance_->GetPlayerConfig().mTouchHelp != 0) &&
                        mCarriedChara == 0) {
                        CharaTask* target = task->FindFrontFriend();
                        if (target != 0) {
                            atn::static_vector<const db::Item*, 4> items;
                            if (target->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
                                target->GetStatus()->mLife > 0) {
                                if (task->IsGatheringEnabled() &&
                                    db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_ELZA && mAttractHate) {
                                    help.mAction = GameUI::IconInfo::ICON_REVIVE;
                                }
                            } else if (target->GetStatus()->CheckCondition(CharaStatus::COND_STONE)) {
                                int num = Inventory::instance_->GetItemNum(ITEM_JEWEL_OF_LIFE);
                                if (num > 0) {
                                    const db::Item* item = db::GetItem(ITEM_JEWEL_OF_LIFE);
                                    items.push_back(item);
                                    if (!found) {
                                        help.mItemNum = num;
                                        help.mItem = item;
                                        help.mAction = GameUI::IconInfo::ICON_RESTORE_STONE;
                                    }
                                }
                            }
                            if (Config::instance_->GetPlayerConfig().mTouchHelp != 0 ||
                                Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT) != 0) {
                                if (help.mAction == GameUI::IconInfo::ICON_REVIVE) {
                                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_REVIVAL);
                                    if (!target->IsDead()) {
                                        target->GetStatus()->SetCondition(CharaStatus::COND_DEAD, 0);
                                    }
                                    Battle::ApplyResult result;
                                    Battle::ApplySkillChara(&result, skill, this, target, 0, Battle::gNullFactor, 0, 0);
                                    BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_REVIVE, target, 0, 0);
                                    const db::Skill* effect = db::GetSkill(db::SKILL_ID_CURE_BOOST);
                                    if (effect != 0) {
                                        target->AddBufferedSkill(effect, 0, effect->mEffect.mDuration, this, 0);
                                        if ((target->IsPlayer() || target->IsFriend()) &&
                                            PopupTask::instance_ != 0) {
                                            wchar_t text[2] = {0};
                                            atn::Vector3 position(0.0f, 2.0f, 0.0f);
                                            if (target->GetModel()->GetNodeMatrix("hips") != 0) {
                                                position += target->GetModel()->GetNodeMatrix("hips")->GetTranslation();
                                            }
                                            PopupTask::instance_->AddPopup(PopupTask::TYPE_POWERED, text, position, 0,
                                                                           0, 1, false, 0, 0, PopupTask::SIZE_NORMAL,
                                                                           -1, -1);
                                        }
                                    }
                                    done = true;
                                } else if (items.size() != 0) {
                                    for (unsigned int i = 0; i < items.size(); i++) {
                                        if (IsUnlimitedItem(items[i]) == 0) {
                                            Inventory::instance_->SubItem(items[i]->mId, 1);
                                        }
                                        Battle::ApplyResult result;
                                        ApplyItem(&result, items[i], this, target, 0);
                                        if (items[i]->mId != ITEM_JEWEL_OF_LIFE) {
                                            BattleTask::instance_->PopupDamage(
                                                result, target->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f), this,
                                                0, AttackInfo::FLAG_HIDDEN, 0);
                                        }
                                    }
                                    mTouchHelpWait = 60;
                                    done = true;
                                }
                            }
                        }
                    }
                }
            }
        }
        GameUI* ui = GameUI::instance_;
        if (ui->mButtonLHelp.mAction == GameUI::IconInfo::ICON_SEEK ||
            (ui->mButtonLHelp.mAction == -1 && !GetCrouch() && !IsHidingAtSide() && !GetHide() &&
             Config::instance_->GetKeyInput().IsPadDisable() == 0)) {
            if (GameTask::instance_ != 0 && GameUI::instance_ != 0) {
                GameScene* scene = GameTask::instance_->GetCurrentScene();
                if (scene != 0 && scene->IsEventRunning() == 0 && scene->CountLookTargets() > 0 && !mInWater) {
                    ui->mButtonLHelp.mAction = GameUI::IconInfo::ICON_OBJ_CHANCE;
                    GameUI::instance_->mButtonLHelp = ui->mButtonLHelp;
                }
            }
        }
        if (task->GetGlobalFlag(TUTORIAL_SEEK_MODE) == 1 && task->GetGlobalFlag(TUTORIAL_SEEK_MODE_CONTROLS) == 0 &&
            (GetCrouch() || IsHidingAtSide()) && mModel.mMotionSets[0].mBlend >= 0.99f) {
            GameTask::instance_->SetGlobalFlag(TUTORIAL_SEEK_MODE_CONTROLS, 1, 0);
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
        case CTRL_SUB_WALL_UP:
            help.mAction = GameUI::IconInfo::ICON_SLASH;
            break;
        case CTRL_SUB_SHOOT:
            if (mCrouch && camera->GetMode() == camera->GetPrevMode()) {
                atn::Vector3 rotation = mRotation;
                rotation.y = (float)M_PI + camera->GetCamera().GetRotation().y;
                mRotation = rotation;
            }
            help.mAction = GameUI::IconInfo::ICON_BOWGUN;
            break;
        case CTRL_SUB_RIDE:
            help.mAction = GameUI::IconInfo::ICON_DASH;
            break;
        }
    } else if (mCtrlMode == CONTROL_MODE_AI) {
        done = true;
    }
    if (Config::instance_->GetKeyInput().IsPadDisable() == 0) {
        GameUI::instance_->mButtonRHelp = help;
    }
    if (Config::instance_->GetKeyInput().IsPadDisable() == 0 &&
        (mCtrlMode == CONTROL_MODE_PLAYER || mCtrlMode == CONTROL_MODE_PROGRAM)) {
        if (mStatus.CheckCondition(CharaStatus::COND_PARALYSIS) || mStatus.CheckCondition(CharaStatus::COND_SHADE) ||
            (mStatus.CheckCondition(CharaStatus::COND_STONE) && mStoneTime == 0) ||
            mStatus.CheckCondition(CharaStatus::COND_DIZZY) || mStatus.CheckCondition(CharaStatus::COND_PSYCHO)) {
            GameUI::instance_->mIsLeverShown = 1;
        }
    }
    if (!done) {
        switch (mActionMode) {
        default:
            if (mMainArms != 0) {
                if (mMainArms->GetCategory() == ArmsParam::CATEGORY_SWORD) {
                    ControlSwordButtons(task, helpAction, helpHasPriority);
                } else if (mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
                    ControlCrossbowButtons(task, helpAction, helpHasPriority);
                }
            } else if (GetCrouch()) {
                if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CROUCH) == 0) {
                    SetCrouch(0);
                }
            } else if (!GetHide()) {
                mGuard = 0;
                if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ROLL_BACK) != 0) {
                    camera->StartRollBack(0, 1, -1.0f);
                    mLookTarget = 0;
                }
                if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CROUCH) != 0) {
                    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
                        if (mCtrlModeSub == 60 || mCtrlModeSub == CTRL_SUB_SITTING) {
                            SetControlMode(mPrevCtrlMode);
                            SetCrouch(1);
                        }
                    } else if (!mInWater) {
                        SetCrouch(1);
                    }
                }
            }
            break;
        case ACTION_MODE_STONE:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                EndStone();
            }
            break;
        case ACTION_MODE_PARALYZED:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                StartRestoreParalyzed();
            }
            break;
        }
    }
}

// 0x800E589C
void BattleCharaTask::ExecActionMode() {
    Config* config = Config::instance_;
    int wasReviving = IsReviving();
    switch (mActionMode) {
    case ACTION_MODE_NORMAL:
        if (GetCtrlMode() == CONTROL_MODE_PLAYER && mModel.GetMotion(MOTION_ID::CH_FACE_DFB00) != 0) {
            mFaceControl.SetMotion(MOTION_ID::CH_FACE_DFB00, false, false, false, 1.0f, 0.0f);
        }
        ControlAction();
        if (wasReviving && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_REVIVAL) &&
            GameTask::instance_ != 0 &&
            GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_BIRD_VIEW) {
            GameTask::instance_->EndBirdView(1);
            GameTask::instance_->GetCamera().mBirdViewMovable = 1;
        }
        break;
    case ACTION_MODE_ATTACK: {
        atn::Vector3 rotation = mRotation;
        if (IsAttackEnd()) {
            if (!(mCtrlMode == CONTROL_MODE_PROGRAM &&
                  (mCtrlModeSub == CTRL_SUB_CHARGE || mCtrlModeSub == CTRL_SUB_CHANT))) {
                ClearChant();
            }
            mNextAttackTime = 0;
            mHasNextAttack = 0;
            mActionMode = ACTION_MODE_NORMAL;
            if (IsAttackAction()) {
                SetControlMode(CONTROL_MODE_PLAYER);
            }
        } else if (mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_ATTACK_NEXT) {
            float limit = 12.0f;
            if (GetCharaId() == db::CHARA_ID_MP_ZANGURG || GetCharaId() == db::CHARA_ID_MP_BERITH) {
                limit = mModel.GetMotionEndFrame(0) - 5.0f;
            }
            if (mNextAttackTime > 0 && mModel.GetMotionFrame(0) >= limit) {
                BattleTask::LockOnPoint point;
                mNextAttackTime--;
                float frame = GetAttackEndFrame();
                if (mCtrlModeSub == CTRL_SUB_ATTACK && config->GetPlayerConfig().mAttackEndWait != 0 &&
                    mModel.GetMotionFrame(0) >= frame) {
                    float speed = 4.0f / mSkill->mEffect.mInterval;
                    if ((mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
                        speed *= BattleTask::instance_->GetSpeedUpMotionRate();
                    }
                    mModel.SetMotionSpeed(0, speed);
                }
                int button = CheckAttackButton(1, -1, 0);
                if (mModel.GetMotionFrame(0) > 13.0f && !mHide) {
                    int timer = mNextAttackTime;
                    mNextAttackTime = 0;
                    if (SetConfig::instance_->IsAutoAttack() || button != 0) {
                        if (FindLockOnTarget(point, 1) != 0) {
                            mHasNextAttack = 1;
                            mNextAttackPosition = point.mPosition;
                        } else if (button != 0) {
                            mHasNextAttack = 1;
                            CharaTask* target = BattleTask::Order()->FindTargetInDirection(
                                this, GetStickRotation(), 0, 0, config->GetPlayerConfig().mBtnAtkCorrectRadius,
                                config->GetPlayerConfig().mBtnAtkCorrectTheta * 0.5f);
                            if (target != 0) {
                                point.mChara = target;
                                mNextAttackPosition = target->GetPosition();
                            } else {
                                point.mChara = 0;
                                mNextAttackPosition.Set(0.0f, 0.0f, 10.0f);
                                mNextAttackPosition.Transform(atn::RotMatrixY(GetStickRotation().y));
                                mNextAttackPosition += mPosition;
                            }
                        }
                    }
                    mNextAttackTime = timer;
                }
                if (mAttackGuarded && config->GetPlayerConfig().mAttackGuardWait > 0.0f) {
                    if (mModel.GetMotionNo(0) == MOTION_ID::CH_ATS08_00) {
                        frame = mModel.GetMotionEndFrame(0) - 5.0f;
                    } else {
                        frame = mModel.GetMotionEndFrame(0) - 2.0f;
                    }
                }
                if (SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL &&
                    MP::Manager2::instance_ != 0) {
                    if (mModel.GetMotionNo(0) == MOTION_ID::CH_ATS08_00) {
                        frame = 18.0f;
                    } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_ATS08_01) {
                        frame = 18.0f;
                    }
                }
                if (mHasNextAttack && mModel.GetMotionFrame(0) >= frame &&
                    (button != 0 || Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD) == 0)) {
                    StartSkill(db::SKILL_ID_MELEE, 0, point.mChara, &mNextAttackPosition, 0, ATTACK_BONUS_NONE);
                }
            } else {
                mUnk13B4 = 0.0f;
            }
        }
        UpdateAttackSpeed();
        ControlAction();
        if (BattleTask::instance_ != 0 && IsHitFrame() && mCtrlModeSub != CTRL_SUB_WALL_SLASH) {
            if (mControl && mControl->GetHitIndex() > mHitCount) {
                mHitCount = mControl->GetHitIndex();
                mRestHitNum = 1;
                mHitId = BattleTask::instance_->GetHitId();
            }
            if (mRestHitNum != 0) {
                CalcBaseMatrix();
                AttackResult results[8];
                int num = BattleTask::instance_->Attack(results, 8, this, mSkill, mHitId,
                                                        mHide ? (float)M_PI : 0.0f, 30, mRestHitNum);
                if (num > 0) {
                    if (mRestHitNum > 0) {
                        mRestHitNum -= num;
                    }
                    if (HasGuardedHit(results, num) &&
                        (mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_ATTACK_NEXT)) {
                        mAttackGuarded = 1;
                    }
                }
            }
        }
        break;
    }
    case ACTION_MODE_DEAD:
        ControlDead();
        break;
    case ACTION_MODE_STONE:
    case ACTION_MODE_PARALYZED:
        ControlAction();
        break;
    }
}

// 0x800E610C
void BattleCharaTask::StartDiveByStick() {
    atn::Vector3 stick(0.0f, 0.0f, 1.0f);
    stick.Transform(atn::RotMatrixY(GetStickRotation().y));
    atn::Vector3 front = GetDirection();
    float limit = cos(atn::math::DegreeToRadian(30.0f));
    if (front.Dot(stick) < limit || SwapWithFrontChara(front) == 0) {
        int mode = Config::instance_->GetSurround().mode;
        if (!mSurrounded || mode != 1) {
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            direction.Transform(atn::RotMatrixY(GetStickRotation().y));
            StartDive(direction);
            if (mSurrounded && mode == 2) {
                if (mSurrounded) {
                    for (SurroundChara* it = mSurroundCharas.begin(); it != mSurroundCharas.end(); ++it) {
                        it->mChara->StartDive(direction);
                    }
                }
            }
        }
    }
}

// 0x800E62AC
void BattleCharaTask::ControlSwordButtons(GameTask* task, int helpAction, int helpHasPriority) {
    Config* config = Config::instance_;
    GameCamera* camera;
    bool charge;
    bool canCharge = true;
    if (MP::Manager2::instance_ == 0 && GameTask::instance_->IsBattle() &&
        fabsf(mStatus.GetMPRate() - 1.0f) < FLT_EPSILON &&
        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_COMMAND_MODE_OFF) == 0 &&
        Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_BATTLE_VIEW) != 0) {
        bool start = false;
        if (mCtrlMode == CONTROL_MODE_PLAYER) {
            start = true;
        } else if (mCtrlMode == CONTROL_MODE_PROGRAM &&
                   (mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_DIVE ||
                    mCtrlModeSub == CTRL_SUB_OTTOTTO)) {
            if (mControl) {
                mControl->Cancel();
                boost::function<void()> next = mControl->GetNextFunc();
                mControl.reset();
                if (next) {
                    next();
                }
            }
            start = true;
        }
        if (mInWater || mCarriedChara != 0 || mCannonball != 0) {
            start = false;
        }
        if (start) {
            GameTask::instance_->OpenBattleView();
            return;
        }
    }
    if (mCtrlMode != CONTROL_MODE_PLAYER) {
        bool guard = false;
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            if (mCtrlModeSub == CTRL_SUB_GUARD) {
                guard = true;
            } else if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
                guard = true;
                if (mModel.GetMotionFrame(0) > 9.0f && mModel.GetMotionFrame(0) < 12.0f) {
                    static_cast<chr::ControlGuardCounter*>(mControl.get())->SetGuarded(1);
                    if (IsMainChara()) {
                        StartSkill(GetSkillIdFromGrowthId(db::SKILL_GROWTH_GUARD_COUNTER), 0, 0, 0, 0,
                                   ATTACK_BONUS_NONE);
                    } else {
                        StartSkill(db::SKILL_ID_GUARD_COUNTER, 0, 0, 0, 0, ATTACK_BONUS_NONE);
                    }
                }
            }
        }
        mGuard = guard;
        bool release = Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD) == 0;
        if (mCtrlMode == CONTROL_MODE_PROGRAM &&
            ((mCtrlModeSub >= CTRL_SUB_GUARD && mCtrlModeSub <= CTRL_SUB_KNOCKDOWN) ||
             (mCtrlModeSub >= CTRL_SUB_REVIVAL && mCtrlModeSub <= CTRL_SUB_CHANT) ||
             mCtrlModeSub == CTRL_SUB_FALL_DEAD ||
                               mCtrlModeSub == CTRL_SUB_WALL_UP || mCtrlModeSub == CTRL_SUB_GUARD_COUNTER)) {
            release = true;
        }
        if (release) {
            mLookTarget = 0;
        }
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            switch (mCtrlModeSub) {
            case CTRL_SUB_ATTACK:
            case CTRL_SUB_ATTACK_NEXT:
            case CTRL_SUB_MULTI_ATTACK:
                break;
            default:
                return;
            }
        } else {
            return;
        }
        canCharge = mModel.GetMotionFrame(0) >= config->GetPlayerConfig().mBtnAtkChargeStart;
    } else {
        if (mNextAttackTime > 0) {
            mNextAttackTime--;
        }
        camera = &task->mCamera;
        if (GetAttractHateCharging()) {
            mLookTarget = 0;
            mGuard = 0;
            canCharge = false;
        } else if (IsHidingAtSide()) {
            mLookTarget = 0;
            mGuard = 0;
            if (CheckAttackButton(0, helpAction, helpHasPriority) != 0) {
                canCharge = false;
            }
        } else if (GetCrouch()) {
            mLookTarget = 0;
            mGuard = 0;
            if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CROUCH) == 0) {
                SetCrouch(0);
            } else if (mCharaId == db::CHARA_ID_MP_ZANGURG || mCharaId == db::CHARA_ID_MP_BERITH) {
                if (Config::instance_->GetKeyInput().Repeat(CharaPadData::ACTION_BOLT_PREVIOUS) != 0) {
                    CrossbowMenuTask::instance_->MoveSelection(-1, 1);
                    atn::SE::Play(SE_NAMES[4], 1.0f, 0, -1);
                } else if (Config::instance_->GetKeyInput().Repeat(CharaPadData::ACTION_BOLT_NEXT) != 0) {
                    CrossbowMenuTask::instance_->MoveSelection(1, 1);
                    atn::SE::Play(SE_NAMES[4], 1.0f, 0, -1);
                } else if (Config::instance_->GetKeyInput().Repeat(CharaPadData::ACTION_BOLT_RESET) != 0) {
                    CrossbowMenuTask::instance_->ResetCursor();
                    atn::SE::Play(SE_NAMES[4], 1.0f, 0, -1);
                } else {
                    Config::instance_->GetKeyInput().Repeat(27);
                }
                if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_SHOOT) != 0 && mShootWait <= 0 &&
                    mReloadTime <= 0) {
                    mHasChanted = 0;
                    ShootCrossbow();
                }
            }
        } else if (mCannonball != 0 || GetInWater() || mDragTarget != 0 || mCarriedChara != 0) {
            mLookTarget = 0;
            mGuard = 0;
            canCharge = false;
            if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ROLL_BACK) != 0) {
                camera->StartRollBack(0, 1, -1.0f);
            }
        } else if (GetGuard()) {
            if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DIVE) != 0) {
                StartDiveByStick();
            }
            if (mHide) {
                mLookTarget = 0;
            } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CHANGE_TARGET) != 0) {
                if (mLockOnTarget != 0) {
                    SetPlayerTarget(BattleTask::Order()->FindTargetInDirection(this, GetStickRotation(), 0, 1,
                                                                       config->GetPlayerConfig().mLockOnLen,
                                                                       config->GetPlayerConfig().mLockOnTheta), 0);
                    mLookTarget = mLockOnTarget;
                } else {
                    SetPlayerTarget(mLookTarget, 0);
                }
            } else {
                BattleTask::instance_->UpdateLookTarget(this);
            }
            mGuard = 1;
            if (CheckAttackButton(0, helpAction, helpHasPriority) != 0) {
                canCharge = false;
            }
            if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD) == 0 && !mProvoking) {
                mGuard = 0;
            }
        } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DIVE) != 0 &&
                   ((helpHasPriority == 0 && helpAction == -1) ||
                    Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT) == 0)) {
            StartDiveByStick();
            canCharge = false;
        } else {
            canCharge = ControlAttackButtons(task, helpAction, helpHasPriority);
        }
    }
    charge = canCharge && GetStickLength() < 0.3f;
    switch (mParam->mJobType) {
    case CharaParam::JOB_TYPE_SWORD:
    case CharaParam::JOB_TYPE_ARCHER:
    case CharaParam::JOB_TYPE_DOUBLE_SWORD:
        charge = charge && !mCrouch;
        break;
    case CharaParam::JOB_TYPE_ATTACK_MAGIC:
    case CharaParam::JOB_TYPE_HEAL_MAGIC:
        charge = charge && !mStatus.CheckCondition(CharaStatus::COND_SILENCE);
        break;
    }
    if (charge) {
        int time = mHide ? 12 : 6;
        if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHARGE) != 0 && task->IsChargeEnabled() &&
            CanAct() && mStatus.FindBuffSP(db::wp::SP_TYPE_OVERWEIGHT) == 0 && task->mChargeEnabled != 0) {
            if (mChantFrame >= time) {
                switch (db::GetPlayerTypeFromCharaId(mCharaId)) {
                case db::PLAYER_TYPE_ELZA:
                    if (GetCharaSkill(this, PlayerSkillParam::SKILL_AI_ATTACK_1) != 0 && task->IsBattle() &&
                        mStatus.GetMPRate() >= 0.25f &&
                        !mStatus.CheckCondition(CharaStatus::COND_SILENCE)) {
                        if (MP::Manager2::instance_ == 0) {
                            StartCharge(GetCharaSkill(this, PlayerSkillParam::SKILL_AI_ATTACK_1), 0, 0);
                        } else {
                            StartCharge(db::GetSkill(mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0]), 0, 0);
                        }
                    }
                    break;
                case db::PLAYER_TYPE_QUARK:
                case db::PLAYER_TYPE_SEIREN:
                    // Only the commands of the player start their attack in the story: the second player has none.
                    if ((MP::Manager2::instance_ != 0 || (CoopPlayers::IsActive() && task->IsBattle())) &&
                        mSkillPackNo < (int)mStatus.GetSkillPacks().size() &&
                        mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0] > 0 &&
                        mStatus.GetMPRate() >= 0.25f && !mStatus.CheckCondition(CharaStatus::COND_SILENCE)) {
                        StartCharge(db::GetSkill(mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0]), 0, 0);
                    }
                    break;
                case db::PLAYER_TYPE_JACKAL:
                    if (mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0] !=
                        GetPlayerSkillId(this, PlayerSkillParam::SKILL_AI_BUFFER)) {
                        ChantSelectedSkill();
                    }
                    break;
                case db::PLAYER_TYPE_KANAN:
                case db::PLAYER_TYPE_YURIS:
                case db::PLAYER_TYPE_MANAMIA:
                    ChantSelectedSkill();
                    break;
                default:
                    if (mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0] > 0) {
                        switch (mParam->mJobType) {
                        case CharaParam::JOB_TYPE_SWORD:
                        case CharaParam::JOB_TYPE_ARCHER:
                        case CharaParam::JOB_TYPE_DOUBLE_SWORD:
                            if (mCharaId == db::CHARA_ID_MP_ZEFA) {
                                if (!mStatus.CheckCondition(CharaStatus::COND_SILENCE)) {
                                    ChantSelectedSkill();
                                }
                            } else if (mCharaId == db::CHARA_ID_MP_ZANGURG || mCharaId == db::CHARA_ID_MP_BERITH) {
                                SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlZanTackle(this));
                            } else if (mStatus.GetMPRate() >= 0.25f &&
                                       !mStatus.CheckCondition(CharaStatus::COND_SILENCE)) {
                                StartCharge(db::GetSkill(mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0]), 0, 0);
                            }
                            break;
                        default:
                            ChantSelectedSkill();
                            break;
                        }
                    }
                    break;
                }
            }
            mChantFrame += 1.0f;
        } else {
            charge = false;
        }
    }
    if (!charge && mChantFrame > 0.0f) {
        ClearChant();
    }
    CheckAutoTensionSkill();
}

// 0x800E70EC
int BattleCharaTask::CheckAttackButton(int checkOnly, int helpAction, int helpHasPriority) {
    if (mNextAttackTime == 0 || checkOnly != 0) {
        SetConfig* setConfig = SetConfig::instance_;
        Config* config = Config::Order();
        if (!setConfig->IsAutoAttack() && !mProvoking && helpHasPriority == 0 &&
            config->GetKeyInput().Press(CharaPadData::ACTION_ATTACK) != 0 &&
            !mHide) {
            if (checkOnly == 0) {
                CharaTask* target =
                    BattleTask::Order()->FindTargetInDirection(this, GetStickRotation(), 0, 0,
                                                               config->GetPlayerConfig().mBtnAtkCorrectRadius,
                                                           config->GetPlayerConfig().mBtnAtkCorrectTheta);
                if (target != 0) {
                    StartSkill(db::SKILL_ID_MELEE, 1, target, &target->GetPosition(), 0, ATTACK_BONUS_NONE);
                } else {
                    StartSkill(db::SKILL_ID_MELEE, 1, 0, 0, 0, ATTACK_BONUS_NONE);
                }
            }
            return 1;
        }
    }
    return 0;
}

// 0x800E7214
int BattleCharaTask::FindLockOnTarget(BattleTask::LockOnPoint& point, int forNextAttack) {
    Config* config = Config::instance_;
    if (mHide || mProvoking) {
        return 0;
    }
    if (SetConfig::instance_->GetController().mAttackType == SetConfig::ATTACK_TYPE_NORMAL) {
        if (GetStickLength() < 0.4f || mNextAttackTime > 0) {
            return 0;
        }
    } else {
        return 0;
    }
    float length = config->GetPlayerConfig().mLockOnSearchLength;
    atn::Vector3 rotation = GetStickRotation();
    bool front = true;
    if (mHide) {
        front = atn::Fabs(atn::NormalizeAngle(rotation.y - mRotation.y)) > (float)M_PI / 2.0f;
    }
    if (forNextAttack != 0) {
        length *= 1.2f;
    }
    if (front) {
        if (BattleTask::instance_->FindLockOnPoint(point, this, rotation, length,
                                                   config->GetPlayerConfig().mLockOnSearchAngle)) {
            if (forNextAttack == 0 || mLastTarget != point.mChara ||
                SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL) {
                mLastTarget = point.mChara;
                return 1;
            }
        }
        if (BattleTask::instance_->FindOtherLockOnPoint(point, this, rotation, config->mPlayer.mLockOnSearchLength,
                                                        config->GetPlayerConfig().mLockOnSearchAngle) != 0) {
            return 1;
        }
    }
    return 0;
}

// 0x800E73EC
bool BattleCharaTask::ControlAttackButtons(GameTask* task, int helpAction, int helpHasPriority) {
    Config* config = Config::instance_;
    GameCamera* camera = &task->GetCamera();
    bool result = true;
    if (config->GetKeyInput().Press(CharaPadData::ACTION_ROLL_BACK) != 0) {
        camera->StartRollBack(0, 1, -1.0f);
        mLookTarget = 0;
    }
    if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CROUCH) != 0 && !mSwallowed) {
        if (!mHide) {
            SetCrouch(1);
        }
    } else if ((Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD) != 0 || mProvoking) &&
               (!mHide || !mHideLow) &&
               !mSwallowed) {
        atn::SE::Play(SE_NAMES[0], mPosition, 1.0f, 0, -1);
        if (GameTask::instance_->GetGlobalFlag(TUTORIAL_VAULT_GO_ON) == 0 &&
            GameTask::instance_->GetGlobalFlag(TUTORIAL_VAULT_GUARD) == 1) {
            GameTask::instance_->SetGlobalFlag(TUTORIAL_VAULT_GO_ON, 1, 0);
        }
        if (mLookTarget == 0) {
            if (mLockOnTarget != 0) {
                mLookTarget = mLockOnTarget;
            } else {
                BattleTask* battle = BattleTask::instance_;
                mLookTarget =
                    battle->FindTargetInDirection(this, GetStickRotation(), 0, 1, config->GetPlayerConfig().mLockOnLen,
                                                  config->GetPlayerConfig().mLockOnTheta);
            }
        }
        mGuard = 1;
    } else if (CheckAttackButton(0, helpAction, helpHasPriority) != 0) {
        result = false;
    } else {
        mLookTarget = 0;
        mGuard = 0;
        BattleTask::LockOnPoint point;
        if (FindLockOnTarget(point, 0) != 0) {
            StartSkill(db::SKILL_ID_MELEE, 0, point.mChara, &point.mPosition, 0, GetAttackBonus(0, this, point.mChara));
        }
    }
    return result;
}

// 0x800E7650
void BattleCharaTask::ControlCrossbowButtons(GameTask* task, int, int) {
    Config* config = Config::instance_;
    GameCamera* camera = &task->mCamera;
    mGuard = 0;
    if (mCtrlMode != CONTROL_MODE_PLAYER) {
        mGuardStance = 0;
        mLookTarget = 0;
        return;
    }
    if (mAttractHateCharging) {
        mLookTarget = 0;
        mGuardStance = 0;
    } else if (mCannonball != 0 || mInWater || mDragTarget != 0 || mCarriedChara != 0) {
        mLookTarget = 0;
        mGuard = 0;
        mGuardStance = 0;
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ROLL_BACK) != 0) {
            camera->StartRollBack(0, 1, -1.0f);
        }
    } else if (mHide) {
        mLookTarget = 0;
        mGuardStance = 0;
    } else if (mCrouch) {
        mLookTarget = 0;
        mGuardStance = 0;
        if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CROUCH) == 0) {
            SetCrouch(0);
        }
    } else if (mGuardStance) {
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DIVE) != 0) {
            int mode = Config::instance_->GetSurround().mode;
            if (!mSurrounded || mode != 1) {
                atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                direction.Transform(atn::RotMatrixY(GetStickRotation().y));
                StartDive(direction);
                if (mSurrounded && mode == 2) {
                    if (mSurrounded) {
                        for (SurroundChara* it = mSurroundCharas.begin(); it != mSurroundCharas.end(); ++it) {
                            it->mChara->StartDive(direction);
                        }
                    }
                }
            }
        }
        if (mHide) {
            mLookTarget = 0;
        } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CHANGE_TARGET) == 0) {
            BattleTask::instance_->UpdateLookTarget(this);
        }
        mGuardStance = 1;
        if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD) == 0) {
            mGuardStance = 0;
        }
    } else {
        mLookTarget = 0;
        mGuardStance = 0;
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ROLL_BACK) != 0) {
            camera->StartRollBack(0, 1, -1.0f);
            mLookTarget = 0;
        } else if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD) != 0) {
            atn::SE::Play(SE_NAMES[0], mPosition, 1.0f, 0, -1);
            if (GameTask::instance_->GetGlobalFlag(TUTORIAL_VAULT_GO_ON) == 0 &&
                GameTask::instance_->GetGlobalFlag(TUTORIAL_VAULT_GUARD) == 1) {
                GameTask::instance_->SetGlobalFlag(TUTORIAL_VAULT_GO_ON, 1, 0);
            }
            if (mLookTarget == 0) {
                mLookTarget = BattleTask::Order()->FindTargetInDirection(
                    this, GetStickRotation(), 0, 1, config->GetPlayerConfig().mLockOnLen,
                    config->GetPlayerConfig().mLockOnTheta);
            }
            mGuardStance = 1;
            camera->StartRollBack(0, 1, -1.0f);
        } else if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CROUCH) != 0) {
            SetCrouch(1);
        }
    }
    if (Config::instance_->GetKeyInput().Repeat(CharaPadData::ACTION_BOLT_PREVIOUS) != 0) {
        CrossbowMenuTask::instance_->MoveSelection(-1, 1);
        atn::SE::Play(SE_NAMES[4], 1.0f, 0, -1);
    } else if (Config::instance_->GetKeyInput().Repeat(CharaPadData::ACTION_BOLT_NEXT) != 0) {
        CrossbowMenuTask::instance_->MoveSelection(1, 1);
        atn::SE::Play(SE_NAMES[4], 1.0f, 0, -1);
    } else if (Config::instance_->GetKeyInput().Repeat(CharaPadData::ACTION_BOLT_RESET) != 0) {
        CrossbowMenuTask::instance_->ResetCursor();
        atn::SE::Play(SE_NAMES[4], 1.0f, 0, -1);
    } else {
        Config::instance_->GetKeyInput().Repeat(27);
    }
    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_SHOOT) != 0 &&
        (!mHide || mHideSide != CharaPointMove::HIDE_SIDE_NONE) &&
        mShootWait <= 0 &&
        mReloadTime <= 0) {
        mHasChanted = 0;
        ShootCrossbow();
    }
    CheckAutoTensionSkill();
}

// 0x800E7BB0
void BattleCharaTask::CheckAutoTensionSkill() {
    if (mMainArms == 0) {
        return;
    }
    int skillId = 0;
    if (mType == TYPE_PLAYER || mType == TYPE_FRIEND) {
        if (mStatus.FindBuffSP(db::wp::SP_TYPE_METEOR) != 0) {
            skillId = db::SKILL_ID_METEOR;
        } else if (mStatus.FindBuffSP(db::wp::SP_TYPE_LIFE_RECOVER) != 0) {
            skillId = db::SKILL_ID_LEVEL_BOOST;
        } else if (mStatus.mTension >= 1.0f && GetCharaSkill(this, PlayerSkillParam::SKILL_TENSION_MAX) != 0) {
            skillId = mStatus.mSkillPacks[3].mSkillIds[0];
        }
    }
    bool start = false;
    if (IsNormalMode(0) && skillId > 0) {
        if (skillId == db::SKILL_ID_ACCELERATE || skillId == db::SKILL_ID_OVERDRIVE) {
            if (mType == TYPE_PLAYER || (mAIData.mBattleMode > 0 && mAIData.mTarget != 0)) {
                const db::Skill* skill = db::GetSkill(skillId);
                AiTarget* target = AIManager::instance_ != 0 ? AIManager::instance_->FindTarget(this, skill) : 0;
                if (Config::instance_->mAutoTensionSkillFriend != 0 || target != 0) {
                    start = true;
                }
            }
        } else if (mType == TYPE_PLAYER || (mAIData.mBattleMode > 0 && mAIData.mTarget != 0)) {
            const db::Skill* skill = db::GetSkill(skillId);
            AiTarget* target = AIManager::instance_ != 0 ? AIManager::instance_->FindTarget(this, skill) : 0;
            if (Config::instance_->mAutoTensionSkillFriend != 0 || target != 0) {
                start = true;
            }
        }
    }
    if (start && skillId > 0) {
        switch (skillId) {
        case db::SKILL_ID_ACCELERATE:
        case db::SKILL_ID_OVERDRIVE:
            if (GameTask::instance_ != 0 && GameTask::instance_->RequestActionCamera(this)) {
                SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlOverdrive(this, skillId));
            }
            break;
        case db::SKILL_ID_SONIC_BLADE:
        case 6022:
        case db::SKILL_ID_FLARE_BLADE:
        case db::SKILL_ID_DEATH_SENTENCE:
        case db::SKILL_ID_SHADOW_STITCH:
        case 6034:
            if (mType != TYPE_PLAYER) {
                StartCharge(db::GetSkill(skillId), 0, 0);
            }
            break;
        case db::SKILL_ID_BERSERKER_SEIREN:
        case db::SKILL_ID_BARBARIAN:
            StartUseSkill(&mStatus.mSkillPacks[3], this, MOTION_ID::CH_SKS01A, 0, 10.0f);
            break;
        default:
            if (!mStatus.IsSilence()) {
                const db::Skill* skill = db::GetSkill(skillId);
                SetSkill(skill);
                mSkillTarget = this;
                mProgramAction.mTarget = mPosition;
                if (mType != TYPE_PLAYER) {
                    StartChantControl(mProgramAction.mTarget, this, skill);
                }
            }
            break;
        }
    } else if (mType == TYPE_PLAYER) {
        int playerType = db::GetPlayerTypeFromCharaId(mCharaId);
        if (playerType == db::PLAYER_TYPE_ELZA || playerType == db::PLAYER_TYPE_QUARK) {
            CheckAttractHateButton();
        }
    }
}

// 0x800E7F04
void BattleCharaTask::CheckAttractHateButton() {
    Config* config = Config::instance_;
    GetHateParam(config->mAttractHate.mParamIndex);  // the result is not used
    if (mAttractChara != 0 && mAttractChara->GetAttractHate()) {
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ATTRACT_HATE) != 0 && mAttractHateWait <= 0 &&
            config->mAttractHate.mButtonReset != 0) {
            const db::Skill* skill = 0;
            int playerType = db::GetPlayerTypeFromCharaId(mCharaId);
            if (config->mAttractHate.mExplosion != 0 && mStatus.IsLearnedSkill(db::SKILL_GROWTH_GATHERING_BURST_1, 0) &&
                mStatus.GetExplosionStage() > 0 &&
                BattleTask::instance_ != 0) {
                int stage = mStatus.GetExplosionStage();
                if (stage == 1) {
                    skill = db::GetSkill(playerType == db::PLAYER_TYPE_QUARK ? db::SKILL_ID_RED_GATHERING_EXPLOSION_1
                                                                             : db::SKILL_ID_GATHERING_EXPLOSION_1);
                } else if (stage == 2) {
                    skill = db::GetSkill(playerType == db::PLAYER_TYPE_QUARK ? db::SKILL_ID_RED_GATHERING_EXPLOSION_2
                                                                             : db::SKILL_ID_GATHERING_EXPLOSION_2);
                } else {
                    skill = db::GetSkill(playerType == db::PLAYER_TYPE_QUARK ? db::SKILL_ID_RED_GATHERING_EXPLOSION_3
                                                                             : db::SKILL_ID_GATHERING_EXPLOSION_3);
                }
            }
            if (skill != 0) {
                BattleTask* battle = BattleTask::instance_;
                battle->Explode(this, skill, battle->GetHitId(), mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                BattleTask::instance_->PlayExplodeEfp(skill->mId, 0, 0, mAttractChara->GetModel(),
                                                      atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                                                      atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                BattleTask::instance_->PlayExplodeSe(skill->mId, mAttractChara->GetPosition(), 1.0f);
                const db::Skill* bullet = skill->mEffect.mSubSkillId > 0 ? db::GetSkill(skill->mEffect.mSubSkillId) : 0;
                if (bullet != 0) {
                    atn::static_vector<CharaTask*, 32> targets;
                    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0;
                         enemy = enemy->GetNext()) {
                        if (enemy->IsLiving() && !enemy->IsUntargetable() && IsSameSide(enemy, 1) == 0 &&
                            enemy->GetStatus()->CheckCondition(CharaStatus::COND_HATE)) {
                            targets.push_back(enemy);
                        }
                    }
                    int num = targets.size() < 7 ? 7 : targets.size();
                    int hitId = BattleTask::instance_->GetHitId();
                    for (int i = 0; i < num; i++) {
                        atn::Vector3 direction = GetDirection() * atn::RotMatrixY(i * (2.0f * (float)M_PI / num));
                        direction.y += 0.4f;
                        if (targets.size() != 0) {
                            HomingParam homing;
                            homing.mTarget = targets[i % targets.size()];
                            homing.mTurnAngleMax = 0.4f * (float)M_PI;
                            homing.mStraightTime = 0.0f;
                            homing.mHitId = hitId;
                            BattleTask::Order()->Throw(this, bullet, GetCapsuleCenter(), direction, &homing,
                                                       Bullet::FLAG_ONLY_CHARAS | Bullet::FLAG_STAY |
                                                       Bullet::FLAG_ONLY_TARGET, 0,
                                                             0.0f, 1.0f);
                        } else {
                            BattleTask::Order()->Throw(this, bullet, GetCapsuleCenter(), direction, 0,
                                                       Bullet::FLAG_ONLY_CHARAS, 0, 0.0f,
                                                       1.0f);
                        }
                    }
                }
            }
            mAttractChara->EndAttractHate(skill == 0);
            mAttractChara = 0;
            mUnk14A8_08 = 1;
        }
    } else if ((mAttractChara == 0 || !mAttractChara->mAttractHateCharging) && IsNormalMode(1) &&
               mAttractHateWait <= 0 && mStatus.IsLearnedSkill(db::SKILL_GROWTH_GATHERING, 0) &&
               MP::Manager2::instance_ == 0) {
        bool start = false;
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ATTRACT_HATE) != 0) {
            start = true;
        }
        if (start) {
            mAttractChara = this;
            if (mAttractChara != 0) {
                mAttractChara->StartAttractHateCharge();
                mUnk14A8_08 = 1;
                mAttractHateWait = config->mAttractHate.mCoolDownFrame;
            }
            BattleTask::instance_->AddAttractHateMorale();
        }
    }
    if (mAttractHateWait > 0) {
        mAttractHateWait--;
    }
}

// 0x800E854C
void BattleCharaTask::DamagedSub(AttackInfo& info) {
    if (mType == TYPE_PLAYER) {
        if (IsDead()) {
            EndAttractHate(1);
            if (mCtrlMode != CONTROL_MODE_PROGRAM ||
                (mCtrlModeSub != CTRL_SUB_KNOCKDOWN && mCtrlModeSub != CTRL_SUB_FALL_DEAD &&
                 mCtrlModeSub != CTRL_SUB_DAMAGE_LAST_ONE)) {
                StartKnockdown(info.mDirection * 5.0f, -1, 0);
            }
            SetDead();
        }
    } else {
        DamageReaction(info);
    }
}

// 0x800E8630
void BattleCharaTask::SetDead() {
    CharaTask::SetDead();
    if (!mIsRevivable) {
        mDeadTime = 30;
    }
    if (GameTask::instance_ != 0) {
        GameTask::instance_->IsBattle();  // the result is not used
    }
    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
}

// 0x800E8688
void BattleCharaTask::StartSkill(int skillId, int byButton, CharaTask* target, const atn::Vector3* position,
                                 int jumpKind, int bonus) {
    if (mCrouch) {
        return;
    }
    mUnk1460 = 0;
    if (target != 0 && skillId == db::SKILL_ID_MELEE) {
        float distance = (target->GetPosition() - mPosition).GetLength() - target->GetCollisionRadius();
        if (distance < target->GetSpecialAttackLimit()) {
            int type = target->GetAttackedSpecialType(this);
            if (type != 0) {
                target->StartAttackedSpecialType(type, this);
                switch (type) {
                case ATTACKED_SPECIAL_ZAN_GURG: {
                    atn::Vector3 direction = target->GetPosition() - mPosition;
                    direction.y = 0.0f;
                    direction.Normalize();
                    mHitId = BattleTask::instance_->GetHitId();
                    mRestHitNum = 1;
                    mHitCount = 0;
                    mIsAttackNext = 0;
                    mIsMultiAttack = 0;
                    mIsStrongAttack = 1;
                    mIsGuardCounter = 0;
                    mAttackPowerRate = 1.0f;
                    SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlAttackLastOne(
                        this, direction, target, 9, db::GetSkill(db::SKILL_ID_FINISHING_SLASH)));
                    mGuard = 0;
                    mActionMode = ACTION_MODE_ATTACK;
                    return;
                }
                case 9:
                case 10:
                case ATTACKED_SPECIAL_THROWN_AWAY:
                case 12: {
                    atn::Vector3 direction = target->GetPosition() - mPosition;
                    direction.y = 0.0f;
                    direction.Normalize();
                    mHitId = BattleTask::instance_->GetHitId();
                    mRestHitNum = 1;
                    mHitCount = 0;
                    mIsAttackNext = 0;
                    mIsMultiAttack = 0;
                    mIsStrongAttack = 1;
                    mIsGuardCounter = 0;
                    mAttackPowerRate = 1.0f;
                    SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlAttackLastOne(
                        this, direction, target, type, db::GetSkill(db::SKILL_ID_FINISHING_SLASH)));
                    mGuard = 0;
                    mActionMode = ACTION_MODE_ATTACK;
                    return;
                }
                }
            }
        }
    }
    if (bonus == ATTACK_BONUS_STRONG) {
        mIsStrongAttack = 1;
    } else {
        mIsStrongAttack = 0;
    }
    Config* config = Config::instance_;
    float radius = 0.0f;
    int jump = 0;
    if (skillId == db::SKILL_ID_SLASH || skillId == db::SKILL_ID_VERTICAL_SLICE) {
        jump = 1;
    }
    bool found = false;
    atn::Vector3 goal;
    if (position != 0) {
        goal = *position;
        found = true;
    }
    if (!found) {
        CharaTask* chara = mLockOnTarget != 0 ? mLockOnTarget : mLookTarget;
        if (chara != 0) {
            goal = chara->mColliSphere.mCenter;
            found = true;
            goal.y = chara->GetPosition().y;
            radius = chara->mColliSphere.mRadius;
        }
    }
    if (!found && mHide) {
        if (mHideSide == CharaPointMove::HIDE_SIDE_START || mHideSide == CharaPointMove::HIDE_SIDE_END) {
            mPosition += mHideSide == CharaPointMove::HIDE_SIDE_START ? mHideDirection * -5.0f : mHideDirection * 5.0f;
            atn::Vector3 direction = GameTask::instance_->GetCamera().GetCamera().GetDirection();
            direction *= 80.0f;
            goal = mPosition + direction;
            found = true;
            jump = 1;
            EndHide();
        } else if (mHideSide == CharaPointMove::HIDE_SIDE_OVER) {
            atn::Vector3 direction = GameTask::instance_->GetCamera().GetCamera().GetDirection();
            direction *= 80.0f;
            goal = mPosition + direction;
            found = true;
            jumpKind = 2;
            jump = 1;
            EndHide();
        } else {
            goal.Set(0.0f, 0.0f, 1.0f);
            goal.Transform(atn::RotMatrixY(mRotation.y));
            goal += mPosition;
            found = true;
        }
    }
    atn::Vector3 rotation = GetStickRotation();
    if (mGuard) {
        rotation = mRotation;
    }
    if (!found) {
        if (jump != 0) {
            goal.Set(0.0f, 0.0f, 80.0f);
        } else {
            goal.Set(0.0f, 0.0f, 1.0f);
        }
        goal.Transform(atn::RotMatrixY(rotation.y));
        goal += mPosition;
    }
    if (mHide) {
        skillId = db::SKILL_ID_WALL_CLING_SLASH;
    }
    const db::Skill* skill = db::GetSkill(skillId);
    if (skillId == db::SKILL_ID_MELEE && mMainArms != 0) {
        skill = mMainArms->GetSkill(0);
    }
    mActionMode = ACTION_MODE_ATTACK;
    if (BattleTask::instance_ != 0) {
        mHitId = BattleTask::instance_->GetHitId();
    }
    mGuard = 0;
    if (skillId == db::SKILL_ID_GUARD_COUNTER || skillId == db::SKILL_ID_GUARD_COUNTER_ENEMY) {
        mRestHitNum = -1;
        mIsMultiAttack = 0;
        mIsAttackNext = 0;
        mIsGuardCounter = 1;
        if (mMainArms != 0) {
            mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
        }
        SetSkill(skill);
    } else if (mHasNextAttack) {
        mRestHitNum = config->GetPlayerConfig().mAttackNextHitNum;
        StartAttackNext(skill, goal, radius);
    } else {
        mRestHitNum = skillId == db::SKILL_ID_MELEE ? config->GetPlayerConfig().mAttackHitNum : -1;
        if (bonus == ATTACK_BONUS_MULTI) {
            StartMultiAttack(skill, goal, radius);
        } else if (bonus == ATTACK_BONUS_SIDE_WALL) {
            StartSideWallAttack(skill, goal, radius);
        } else if (target != 0 && bonus == ATTACK_BONUS_SWAP) {
            StartSwapAttack(skill, target);
        } else {
            StartAttackTo(skill, goal, jumpKind, radius, jump, byButton, 0);
        }
    }
    mHitCount = 0;
    if (config->GetPlayerConfig().mUseManualPower != 0) {
        bool manual = false;
        if (IsPlayer() && SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL) {
            manual = true;
        }
        if (manual && skillId == db::SKILL_ID_MELEE) {
            mAttackPowerRate = config->GetPlayerConfig().mManualPower;
        } else {
            mAttackPowerRate = 1.0f;
        }
    } else {
        mAttackPowerRate = 1.0f;
    }
    mHasNextAttack = 0;
    mAttackGuarded = 0;
    mNextAttackTime = skill != 0 ? skill->mEffect.mInterval : db::GetSkill(db::SKILL_ID_MELEE)->mEffect.mInterval;
}

// 0x800E8FB8
void BattleCharaTask::ShootCrossbow() {
    if (mMainArms == 0) {
        return;
    }
    atn::Vector3 position;
    atn::Vector3 direction;
    CalcShotPosition(position, direction, 1);
    int skillId = CrossbowMenuTask::instance_->GetSelectedSkillId();
    const db::wp::BuffSP* buff = mStatus.FindBuffSP(db::wp::SP_TYPE_BOOST_ARROW);
    if (buff != 0 && db::GetSkill(buff->mSP->mValue) != 0 &&
        CrossbowMenuTask::instance_->mItemIds[CrossbowMenuTask::instance_->mCursor] == ITEM_ARROW) {
        skillId = buff->mSP->mValue;
    }
    if (MP::Manager2::instance_ != 0 &&
        CrossbowMenuTask::instance_->mItemIds[CrossbowMenuTask::instance_->mCursor] == ITEM_ARROW) {
        if (mParam->mJobType == CharaParam::JOB_TYPE_ATTACK_MAGIC || mCharaId == db::CHARA_ID_MP_ZEFA) {
            const db::Skill* skill = db::GetSkill(mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0]);
            if (skill != 0 && skill->mWeakSkillId > 0) {
                skillId = skill->mWeakSkillId;
            }
        } else if (mCharaId == db::CHARA_ID_MP_ZANGURG || mCharaId == db::CHARA_ID_MP_BERITH) {
            skillId = mStatus.mSkillPacks[1].mSkillIds[0];
        }
    }
    if (skillId > 0) {
        StartShoot(skillId, position, direction);
    }
}

// 0x800E9110
void BattleCharaTask::ChantSelectedSkill() {
    const db::Skill* skill = db::GetSkill(mStatus.GetSkillPacks()[mSkillPackNo].mSkillIds[0]);
    atn::Vector3 position = mPosition;
    atn::Vector3 offset(0.0f, 0.0f, 50.0f);
    if (mHide && mHideSide != CharaPointMove::HIDE_SIDE_NONE) {
        atn::Vector3 start;
        atn::Vector3 direction;
        CalcShotPosition(start, direction, 1);
        offset = direction * 50.0f;
    } else {
        offset.Transform(atn::RotMatrixY(mRotation.y));
    }
    position += offset;
    if (skill->mLaunchKind == db::SkillBase::LAUNCH_PLACE || skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
        position = mPosition + GetDirection() * 0.1f;
    }
    if (mCrouch) {
        GameTask::instance_->GetCamera().SetMode(GameCamera::MODE_SHOOT);
    }
    StartChantControl(position, 0, skill);
    mLookTarget = 0;
    mGuardStance = 0;
}

// 0x800E932C
void BattleCharaTask::CalcShotPosition(atn::Vector3& position, atn::Vector3& direction, int fromArms) {
    atn::Vector3 shot = mPosition;
    if (mMainArms != 0 && mMainArms->GetCategory() != ArmsParam::CATEGORY_SWORD) {
        shot = mMainArms->GetShotPosition();
    }
    if (mCrouch) {
        if (mCharaId == db::CHARA_ID_MP_ZANGURG) {
            shot = mModel.GetNodeMatrix("ef_locater01")->GetTranslation();
        } else if (mCharaId == db::CHARA_ID_MP_BERITH) {
            shot = mModel.GetNodeMatrix("rightwepoint")->GetTranslation();
        }
    }
    if (mHide) {
        if (mHideSide == CharaPointMove::HIDE_SIDE_NONE) {
            int side = FindHideSide();
            if (side == CharaPointMove::HIDE_SIDE_NONE) {
                atn::Matrix3x4 matrix = atn::RotMatrixY(mRotation.y);
                direction.Set(0.0f, 0.0f, 1.0f);
                direction.Transform(matrix);
                atn::Vector3 offset(-3.0f, 15.0f, 4.0f);
                offset.Transform(matrix);
                position = mPosition;
                position += offset;
            } else {
                direction.Set(0.0f, 0.0f, -1.0f);
                direction.Transform(atn::RotMatrixY(mRotation.y));
                float offset = 0.0f;
                switch (side) {
                case CharaPointMove::HIDE_SIDE_START:
                    offset = 5.0f;
                    break;
                case CharaPointMove::HIDE_SIDE_END:
                    offset = -5.0f;
                    break;
                }
                position = mPosition;
                position += direction * (mCollisionRadius + 0.1f);
                position.y += mCollisionHeight;
                position.x += offset * cosf(mRotation.y);
                position.z += -offset * sinf(mRotation.y);
            }
        } else {
            atn::Camera& camera = GameTask::Order()->GetCamera().mDrawCamera;
            direction = camera.GetDirection();
            position = GetNearestViewRayPoint();
            if (mMainArms != 0 && mMainArms->GetCategory() != ArmsParam::CATEGORY_SWORD) {
                atn::ColliResult entry;
                if (atn::ColliList::instance_->FindSegmentHit(&entry, position, position + direction * 800.0f,
                                                              atn::ColliAttribute::FLAG_PASS_SHOT, &mColliCapsule,
                                                 0) !=
                    0) {
                    if (fromArms != 0) {
                        direction = entry.mContact - shot;
                    } else {
                        const atn::Matrix3x4* matrix = mModel.GetNodeMatrix("spine1");
                        direction = entry.mContact -
                                    (matrix != 0 ? matrix->GetTranslation() : mMainArms->GetShotPosition());
                    }
                    if (direction.GetSquareLength() < 0.0001f) {
                        direction = camera.GetDirection();
                    } else {
                        direction.Normalize();
                    }
                    if (direction.Dot(camera.GetDirection()) < 0.25881904f) {
                        direction = camera.GetDirection();
                    }
                }
            }
        }
    } else if (mCrouch) {
        atn::Camera& camera = GameTask::instance_->GetCamera().mDrawCamera;
        direction = camera.GetDirection();
        position = GetNearestViewRayPoint();
        if (mMainArms != 0) {
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, position, position + direction * 800.0f,
                                                          atn::ColliAttribute::FLAG_PASS_SHOT, &mColliCapsule,
                                             0) != 0) {
                if (fromArms != 0) {
                    direction = entry.mContact - shot;
                } else if (mAimFromLeftShoulder) {
                    const atn::Matrix3x4* matrix = mModel.GetNodeMatrix("leftshoulder");
                    direction = entry.mContact -
                                (matrix != 0 ? matrix->GetTranslation() : mMainArms->GetShotPosition());
                } else {
                    const atn::Matrix3x4* matrix = mModel.GetNodeMatrix("spine1");
                    direction = entry.mContact -
                                (matrix != 0 ? matrix->GetTranslation() : mMainArms->GetShotPosition());
                }
                if (direction.GetSquareLength() < 0.0001f) {
                    direction = camera.GetDirection();
                } else {
                    direction.Normalize();
                }
                if (direction.Dot(camera.GetDirection()) < 0.25881904f) {
                    direction = camera.GetDirection();
                }
            }
        }
    } else {
        atn::Matrix3x4 matrix = atn::RotMatrixY(mRotation.y);
        direction.Set(0.0f, 0.0f, 1.0f);
        direction.Transform(matrix);
        atn::Vector3 offset(-3.0f, 15.0f, 4.0f);
        offset.Transform(matrix);
        position = mPosition;
        position += offset;
    }
    if ((mMainArms != 0 && mMainArms->mCategory != ArmsParam::CATEGORY_SWORD) || mCharaId == db::CHARA_ID_MP_ZANGURG ||
        mCharaId == db::CHARA_ID_MP_BERITH) {
        position = shot;
    }
}

// 0x800E9ED8
void BattleCharaTask::ExecActionModeNpc() {
    switch (mActionMode) {
    case ACTION_MODE_NORMAL:
        if (mCtrlMode == CONTROL_MODE_PROGRAM &&
            (mCtrlModeSub == CTRL_SUB_DIVE || mCtrlModeSub == CTRL_SUB_MOUNTLE ||
             (mCtrlModeSub >= CTRL_SUB_CAUGHT && mCtrlModeSub < CTRL_SUB_DUCK_UNDER_A &&
              mCtrlModeSub != CTRL_SUB_GUARD) || mCtrlModeSub == CTRL_SUB_ONE_MOTION ||
             mCtrlModeSub == CTRL_SUB_BETRAY_SHADE || mCtrlModeSub == CTRL_SUB_BETRAY_CHARM ||
             mCtrlModeSub == CTRL_SUB_ABSORBED || mCtrlModeSub == CTRL_SUB_STICK_SWORD_SP ||
             mCtrlModeSub == CTRL_SUB_STOOL ||
             mCtrlModeSub == CTRL_SUB_SLIP ||
             (mCtrlModeSub >= CTRL_SUB_MAT_HOLD && mCtrlModeSub < CTRL_SUB_CRAWLING) ||
             (mCtrlModeSub >= CTRL_SUB_JUMP_AT && mCtrlModeSub < CTRL_SUB_HIT_BACK_BULLET) ||
             mCtrlModeSub == CTRL_SUB_DAMAGE_LAST_ONE)) {
            mAIData.mStuckCount = 0;
            ControlAction();
        } else if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
            if (mModel.GetMotionFrame(0) > 9.0f && mModel.GetMotionFrame(0) < 12.0f) {
                if (mControl) {
                    chr::ControlGuardCounter* control =
                        static_cast<chr::ControlGuardCounter*>(mControl.get());
                    if (control != 0) {
                        control->SetGuarded(1);
                        if (IsMainChara()) {
                            AttackAITarget(GetSkillIdFromGrowthId(db::SKILL_GROWTH_GUARD_COUNTER));
                        } else {
                            AttackAITarget(mType == TYPE_ENEMY ? db::SKILL_ID_GUARD_COUNTER_ENEMY
                                                               : db::SKILL_ID_GUARD_COUNTER);
                        }
                    }
                }
            }
        } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            atn::Vector3 move = mPosition;
            ControlAction();
            move -= mPosition;
            if (mInertia > 0.4f && fabsf(move.x) < 0.2f && fabsf(move.y) < 0.2f &&
                fabsf(move.z) < 0.2f) {
                mAIData.mStuckCount++;
                if (mAIData.mStuckCount > 1) {
                    if (HasLowWallInFront()) {
                        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                        direction.Transform(atn::RotMatrixY(mRotation.y));
                        StartMountle(direction);
                        mAIData.mStuckCount = 0;
                    } else if (ClimbOverGuard(mPosition, mVelocity, 0)) {
                        mAIData.mStuckCount = 0;
                    }
                }
            } else {
                mAIData.mStuckCount = 0;
            }
        } else if (mAIData.mActMode == CharaAIData::ACT_NEAR_ATTACK && mAIData.mActModeSub == 2) {
            if (mType == TYPE_ENEMY && mModel.GetMotion(MOTION_ID::CH_SKS01A) != 0 &&
                Config::instance_->mAttackSetupTime > 0 &&
                !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_ATTACK_SETUP)) {
                mActionMode = ACTION_MODE_ATTACK_SETUP;
                StartAttackSetup(Config::instance_->mAttackSetupTime);
            } else {
                int skillId = 0;
                if (mMainArms != 0 && mMainArms->GetParam() != 0) {
                    skillId = mMainArms->GetParam()->mSkillIds[0];
                }
                AttackAITarget(skillId);
            }
        } else if (mAIData.mActMode == CharaAIData::ACT_FAR_ATTACK && mAIData.mActModeSub >= 1) {
            ExecAiShoot();
        } else {
            atn::Vector3 move = mPosition;
            if (MP::Manager2::instance_ == 0) {
                ControlAction();
            } else if (mType == TYPE_FRIEND && PlayerManager::instance_ != 0 &&
                       PlayerManager::instance_->GetCharaTop() == this) {
                int wasReviving = IsReviving();
                ControlAction();
                if (wasReviving && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_REVIVAL) &&
                    GameTask::instance_ != 0 &&
                    GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_BIRD_VIEW) {
                    GameTask::instance_->EndBirdView(1);
                    GameTask::instance_->GetCamera().mBirdViewMovable = 1;
                }
            } else {
                ControlAction();
            }
            move -= mPosition;
            if (mInertia > 0.4f && fabsf(move.x) < 0.2f && fabsf(move.y) < 0.2f &&
                fabsf(move.z) < 0.2f) {
                mAIData.mStuckCount++;
                if (mAIData.mStuckCount > 1) {
                    CharaTask* guard = 0;
                    if (HasLowWallInFront()) {
                        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                        direction.Transform(atn::RotMatrixY(mRotation.y));
                        StartMountle(direction);
                        mAIData.mStuckCount = 0;
                    } else if (!mIsComPlayer && ClimbOverGuard(mPosition, mVelocity, &guard)) {
                        if (mAIData.mActMode == CharaAIData::ACT_NEAR_ATTACK && mAIData.mActModeSub == 1 &&
                            mAIData.mTargetGimmick == 0 && mAIData.mTarget != 0) {
                            mHideDirection = GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
                            mActionMode = ACTION_MODE_ATTACK;
                            if (BattleTask::instance_ != 0) {
                                mHitId = BattleTask::instance_->GetHitId();
                            }
                            mRestHitNum = -1;
                            CharaTask* target = mAIData.mTarget;
                            StartAttackTo(db::GetSkill(db::SKILL_ID_MELEE), target->mPosition, 1,
                                          target->GetCollisionRadius(), 1, 0, guard);
                        }
                        mAIData.mStuckCount = 0;
                    }
                }
            } else {
                mAIData.mStuckCount = 0;
            }
        }
        break;
    case ACTION_MODE_ATTACK:
        if (IsAttackEnd()) {
            mActionMode = ACTION_MODE_NORMAL;
            if (mCtrlModeSub != CTRL_SUB_GUARDED && mCtrlModeSub != CTRL_SUB_DAMAGE &&
                mCtrlModeSub != CTRL_SUB_KNOCKDOWN && mCtrlModeSub != CTRL_SUB_STOOL &&
                mCtrlModeSub != CTRL_SUB_DAMAGE_LAST_ONE && mCtrlMode != CONTROL_MODE_POINT_MOVE) {
                ResetControl(1, 1, 1);
            }
        }
        UpdateAttackSpeed();
        ControlAction();
        if (BattleTask::instance_ != 0 && IsHitFrame()) {
            if (mControl && mControl->GetHitIndex() > mHitCount) {
                mHitCount = mControl->GetHitIndex();
                mRestHitNum = 1;
                mHitId = BattleTask::instance_->GetHitId();
            }
            if (mRestHitNum != 0) {
                CalcBaseMatrix();
                AttackResult results[8];
                int num = BattleTask::instance_->Attack(results, 8, this, mSkill, mHitId, 0.0f, 30, mRestHitNum);
                if (num > 0) {
                    if (mRestHitNum > 0) {
                        mRestHitNum -= num;
                    }
                    if (HasGuardedHit(results, num) &&
                        (mCtrlModeSub == CTRL_SUB_ATTACK || mCtrlModeSub == CTRL_SUB_ATTACK_NEXT)) {
                        mAttackGuarded = 1;
                    }
                }
            }
        }
        break;
    case ACTION_MODE_ATTACK_SETUP:
        if (mCtrlMode != CONTROL_MODE_PROGRAM || mCtrlModeSub != CTRL_SUB_ATTACK_SETUP) {
            mActionMode = ACTION_MODE_NORMAL;
            ControlAction();
        } else {
            ControlAction();
            if (static_cast<chr::ControlAttackSetup*>(mControl.get())->IsEnd()) {
                int skillId = 0;
                if (mMainArms != 0 && mMainArms->GetParam() != 0) {
                    skillId = mMainArms->GetParam()->mSkillIds[0];
                }
                AttackAITarget(skillId);
            }
        }
        break;
    case ACTION_MODE_DEAD:
        if (MP::Manager2::instance_ == 0) {
            ControlDeadNpc();
        } else if (mType == TYPE_FRIEND && PlayerManager::instance_ != 0 &&
                   PlayerManager::instance_->GetCharaTop() == this) {
            ControlDead();
        } else {
            ControlDeadNpc();
        }
        break;
    case ACTION_MODE_STONE:
    case ACTION_MODE_PARALYZED:
        ControlAction();
        break;
    }
    CheckAutoTensionSkill();
}

// 0x800EA9D4
void BattleCharaTask::ControlDead() {
    if (!IsControlEnd()) {
        ControlAction();
        mReviveTime = 0;
        return;
    }
    if (mDragger == 0 && !IsCaughtByThread() &&
        !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHASE_HELD)) {
        if (MP::Manager2::instance_ != 0) {
            if (mReviveTime == 0) {
                EventHookList::GetInstance()->Call(EventHookList::EVENT_DEFEAT, this, 0);
                mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                SetTaskPause(1);
                mReviveTime = 1;
            }
        } else if (mReviveTime > 0) {
            mReviveTime--;
            if (mReviveTime == 0) {
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_REVIVAL);
                if (!IsDead()) {
                    mStatus.SetCondition(CharaStatus::COND_DEAD, 0);
                }
                Battle::ApplyResult result;
                Battle::ApplySkillChara(&result, skill, this, this, 0, Battle::gNullFactor, 0, 0);
            }
        } else {
            EventHookList::GetInstance()->Call(EventHookList::EVENT_DEFEAT, this, 0);
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            if (mStatus.mLife <= 0) {
                SetTaskPause(1);
                if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_NO_GAME_OVER) == 0) {
                    GameTask::instance_->RequestGameOver();
                }
            } else {
                mReviveTime = 30;
            }
        }
    } else {
        ControlAction();
    }
}

// 0x800EACEC
void BattleCharaTask::ControlDeadNpc() {
    if (!IsControlEnd()) {
        ControlAction();
        mReviveTime = 0;
        return;
    }
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    if (IsRevivable()) {
        if (mDragger == 0 && !IsCaughtByThread() &&
            !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHASE_HELD)) {
            if (mReviveTime > 0) {
                if (GameTask::instance_ == 0 || GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SHOW_GATHERING) == 0) {
                    mReviveTime--;
                }
                if (mReviveTime == 0) {
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_REVIVAL);
                    if (!IsDead()) {
                        mStatus.SetCondition(CharaStatus::COND_DEAD, 0);
                    }
                    Battle::ApplyResult result;
                    Battle::ApplySkillChara(&result, skill, this, this, 0, Battle::gNullFactor, 0, 0);
                    if (mType == TYPE_FRIEND && GameTask::instance_ != 0 &&
                        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_GATHERING_OFF) == 0) {
                        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_AUTO_REVIVAL);
                    }
                }
            } else if (mStatus.mLife <= 0) {
                SetTaskPause(1);
            } else {
                mReviveTime = 600;
            }
        } else {
            ControlAction();
        }
    } else {
        mInactive = 1;
        UpdateDeadTime();
    }
}

// 0x800EAECC
void BattleCharaTask::UpdateDeadTime() {
    if (mDeadTime > 0) {
        if (!mRemote) {
            if (mDeadTime == 30) {
                AddDefeatExp();
            } else if (mDeadTime == 15) {
                if (mSpecialType != SpecialEnemyBase::TYPE_EM315) {
                    BattleTask::instance_->PlayVanishEfp(&mModel);
                    atn::SE::Play(SE_NAMES[2], mPosition, 1.0f, 0, -1);
                }
                StopModelEfp(1);
            }
        }
        mDeadTime--;
    } else {
        if (!mDeadDone && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_FALL_DEAD)) {
            NotifyDefeat();
        }
        mDeadDone = 1;
        Deactivate();
    }
}

// 0x800EAFD4
void BattleCharaTask::DamageReaction(AttackInfo& info) {
    if (mRemote) {
        return;
    }
    if (mCtrlMode != CONTROL_MODE_AI && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHANT)) {
        ClearAiAction(0, 1, 1, 1);
    }
    if (IsDead()) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM ||
            (mCtrlModeSub != CTRL_SUB_KNOCKDOWN && mCtrlModeSub != CTRL_SUB_FALL_DEAD &&
             mCtrlModeSub != CTRL_SUB_DAMAGE_LAST_ONE)) {
            StartKnockdown(info.mDirection * 5.0f, -1, 0);
        }
        SetDead();
        return;
    }
    if (mType == TYPE_FRIEND && info.mResult.mAmount > 0) {
        float before = (mStatus.mHP + info.mResult.mAmount) / mStatus.GetMaxHP();
        float after = mStatus.mHP / mStatus.GetMaxHP();
        if (before > 0.3f && after < 0.3f) {
            GameUI::instance_->PlayOneshotIcon(GameUI::OneshotParam::TYPE_HELP, this);
        }
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DOPPEL_GANGER_OUTSIDE) == 1 && info.mAttacker != 0 &&
            info.mAttacker->IsPlayer() &&
            GameTask::instance_->GetLocalFlag(250) == 0) {
            GameTask::Order()->SetLocalFlag(250, db::GetPlayerTypeFromCharaId(mCharaId));
        }
    }
    if (mType == TYPE_ENEMY && !mStatus.CheckCondition(CharaStatus::COND_STONE) &&
        mAIData.mPick.mState >= PickData::STATE_WATCH) {
        if (info.mAttacker != 0 && info.mAttacker->GetAttractHate()) {
            mAIData.mPick.SetState(this, PickData::STATE_FOUND);
        } else if (mAIData.mPick.mWarpPointId >= 0 && mAIData.mPick.mState >= PickData::STATE_WATCH) {
            if (info.mKind == AttackInfo::KIND_BULLET) {
                mAIData.mPick.SetState(this, PickData::STATE_APPROACH);
            } else {
                mAIData.mPick.SetState(this, PickData::STATE_FOUND);
            }
        }
    }
}

// 0x800EB270
void BattleCharaTask::AttackAITarget(int skillId) {
    Config* config = Config::instance_;
    mActionMode = ACTION_MODE_ATTACK;
    if (BattleTask::instance_ != 0) {
        mHitId = BattleTask::instance_->GetHitId();
    }
    mRestHitNum = skillId == db::SKILL_ID_MELEE ? config->GetPlayerConfig().mAttackHitNum : -1;
    mHitCount = 0;
    mAttackGuarded = 0;
    atn::Vector3 position;
    if (skillId == db::SKILL_ID_GUARD_COUNTER || skillId == db::SKILL_ID_GUARD_COUNTER_ENEMY) {
        mRestHitNum = -1;
        mIsMultiAttack = 0;
        mIsAttackNext = 0;
        mIsGuardCounter = 1;
        if (mMainArms != 0) {
            mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
        }
        const db::Skill* skill = db::GetSkill(skillId);
        SetSkill(skill);
    } else if (mAIData.mTargetGimmick != 0) {
        position = mAIData.mTargetGimmick->GetCenterPosition();
        StartAttackTo(db::GetSkill(skillId), position, 0, 0.0f, 0, 0, 0);
    } else if (mAIData.mTarget != 0) {
        position = mAIData.mTarget->GetPosition();
        if (GetAttackBonus(0, this, mAIData.mTarget) == ATTACK_BONUS_MULTI &&
            mModel.GetMotion(MOTION_ID::CH_ATS07) != 0) {
            StartMultiAttack(db::GetSkill(skillId), position, mAIData.mTarget->mColliSphere.mRadius);
        } else {
            StartAttackTo(db::GetSkill(skillId), position, 0, mAIData.mTarget->mColliSphere.mRadius, 0, 0, 0);
        }
    } else {
        StartAttackFront(db::GetSkill(skillId));
    }
}

// 0x800EB49C
void BattleCharaTask::Die() {
    SetDead();
}

// 0x800EB4AC
void BattleCharaTask::ExecAiShoot() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM && mMainArms != 0 &&
        mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
        atn::Vector3 direction = GetDirection();
        atn::Vector3 position;
        atn::Vector3 goal;
        atn::Vector3 look;
        look = direction;
        position = mMainArms->GetShotPosition();
        if (mAIData.mTargetGimmick != 0) {
            goal = mAIData.mTargetGimmick->GetCenterPosition();
            direction = (goal - position).GetNormalize();
            look = direction;
        } else if (mAIData.mTarget != 0) {
            CharaTask* target = mAIData.mTarget;
            goal = target->GetColliCapsule()->GetEnd();
            direction = (goal - position).GetNormalize();
            look = (target->GetColliCapsule()->GetStart() - mColliCapsule.GetStart()).GetNormalize();
        }
        SetAimDirection(look);
        if (mAIData.mActModeSub == 2 && mShootWait <= 0 && mReloadTime <= 0) {
            const db::Skill* skill = mMainArms->GetSkill(0);
            int skillId = skill != 0 ? skill->mId : 0;
            const db::wp::BuffSP* buff = mStatus.FindBuffSP(db::wp::SP_TYPE_BOOST_ARROW);
            if (buff != 0 && db::GetSkill(buff->mSP->mValue) != 0) {
                skillId = buff->mSP->mValue;
            }
            StartShoot(skillId, position, direction);
        }
    }
    ControlAction();
}

// 0x800EB7A0
void BattleCharaTask::AddDefeatExp() {
    if ((GameTask::instance_ == 0 || GameTask::instance_->IsRevisitedDungeon() == 0) &&
        Config::instance_->GetPlayerConfig().mAddExpImmediately != 0 && MP::Manager2::instance_ == 0 && !mIsRevivable &&
        mType == TYPE_ENEMY && !mStatus.CheckCondition(CharaStatus::COND_SHADE) &&
        !mStatus.CheckCondition(CharaStatus::COND_CHARM) &&
        (mLastAttacker == 0 || !mLastAttacker->IsEnemy() ||
         mLastAttacker->GetStatus()->CheckCondition(CharaStatus::COND_CHARM))) {
        int level = mStatus.CalcLevel(0);
        int starNum = mStatus.mBaseParam.mStarNum;
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        int baseExp = 0;
        int bonusExp = 0;
        int gameLevel = 4;
        Inventory::CalcReward(baseExp, bonusExp, level, starNum, 0, 1.0f);
        if (GameTask::instance_ != 0) {
            gameLevel = GameTask::instance_->GetAdditionalLevel();
        }
        if (level > gameLevel && Config::instance_->mCurrentLevel == Config::LEVEL_VERY_HARD) {
            gameLevel = level;
        }
        Inventory::AdjustReward(baseExp, bonusExp, player->GetStatus()->mNakedParam.mLv, gameLevel);
        baseExp += bonusExp;
        int color = 0;
        float rate = 1.0f;
        atn::Vector3 position = mColliCapsule.GetStart() + atn::Vector3(0.0f, 2.0f * mCollisionRadius, 0.0f);
        if ((mAIData.mPick.mFlags & PickData::FLAG_FOUND_SAFE) == PickData::FLAG_FOUND_SAFE ||
            (!mAIData.mPick.IsNotSearching() && (mAIData.mPick.mFlags & PickData::FLAG_SAFE) == PickData::FLAG_SAFE)) {
            color = 2;
            rate *= Config::instance_->GetPlayerConfig().mPickSucceedBounus;
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_ALONE_BONUS);
            }
        }
        if (IsSummoned()) {
            color = 2;
            rate *= Config::instance_->GetPlayerConfig().mSummonExpBounus;
        }
        if (PopupTask::instance_ != 0) {
            wchar_t text[64];
            swprintf(text, 32, L"%d", baseExp);
            PopupTask::instance_->AddPopup(PopupTask::TYPE_EXP, text, position, color, 0, 1, false, 0, 0,
                                           PopupTask::SIZE_NORMAL, -1, -1);
        }
        Inventory::instance_->AddExp(mLastAttacker, level, starNum, 0, rate);
    }
}

// 0x800EBA5C
void BattleCharaTask::ResetState() {
    Deactivate();
    StopMove();
    if (mHide) {
        EndHide();
    }
    if (mCrouch) {
        SetCrouch(0);
    }
    if (IsUntargetable()) {
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
    }
    if (GetInWater()) {
        mInWater = 0;
    }
    EndAttractHate(0);
    mCharaFlags &= ~CHARA_FLAG_SWIM;
    mActionMode = ACTION_MODE_NORMAL;
    mMoveSpeed = 1.0f;
    mStatus.SetLevelOffset(0);
    mStatus.ResetHpMp();
    mStatus.mLife = mStatus.mBaseParam.mMaxLife;
    mStatus.mTensionTime = 0.0f;
    ClearAttackers();
    mAIData.Clear();
    mPointMove.Reset();
    mModel.mScene = 0;
    mModel.CalcMatrixStack(0);
    mModel.ResetPBones();
    for (unsigned int i = 0; i < mArms.size(); i++) {
        mArms[i]->mModel.mScene = 0;
    }
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->GetModel()->mScene = 0;
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        mProtectors[i]->mModel.mScene = 0;
    }
    mAttractChara = 0;
    mUnk142C = 0;
    mUnk14A8_08 = 0;
    mLookTarget = 0;
    SetPlayerTarget(0, 1);
    SetCarriedChara(0, 0);
    mSwallowed = 0;
    LeaveSeat(1);
    mCannonball = 0;
    mNoCollisionCount = 0;
    mCurseEffectPlaying = 0;
    mAttachMatrix = 0;
}

// 0x800EBD00
void BattleCharaTask::LoadSceneMotions(int mapType, int oldMapType) {
    if (mapType != oldMapType) {
        if (mapType == MapTask::MAP_TYPE_TOWN) {
            PlayerManager::instance_->GetCharaTop()->RemoveArms(0);
            mModel.SetActiveSetNum(1);
            mModel.SetMotion(0, MOTION_ID::CH_WTN00, 1.0f, 1, 0, 0.1f, 1);
            for (int i = 0; i < MOTION_ID::NUM_MOTIONS; i++) {
                mModel.ReleaseMotion(i);
            }
            mMotionSet.LoadRequest("/database/chara/motion/na000_00_town.mchr");
        } else {
            PlayerManager::instance_->GetCharaTop()->ChangeArms(0, 0, 0);
            for (int i = 0; i < MOTION_ID::NUM_MOTIONS; i++) {
                mModel.ReleaseMotion(i);
            }
            mMotionSet.LoadRequest("/database/chara/motion/na000_00.mchr");
        }
        ParseModelLod();
        mLoadState = LOAD_STATE_MOTIONS;
    } else if (mapType != MapTask::MAP_TYPE_TOWN) {
        const unsigned char* used = GetUsedMotions();
        for (int i = 0; i < MOTION_ID::NUM_MOTIONS; i++) {
            if (!used[i]) {
                mModel.ReleaseMotion(i);
            }
        }
        mMotionSet.LoadUnshared("/database/chara/motion/na000_00.mchr");
        mLoadState = LOAD_STATE_MOTIONS;
    }
}

// 0x800EBE84
int BattleCharaTask::IsLoadingSceneMotions() {
    if (mLoadState == LOAD_STATE_MOTIONS) {
        if (mModel.IsLoading()) {
            return 1;
        }
        if (mMotionSet.IsLoading()) {
            return 1;
        }
        mMotionSet.LoadMotion(mModel);
        if ((mCharaFlags & CHARA_FLAG_ONE_MOTION_SET) != CHARA_FLAG_ONE_MOTION_SET) {
            mMotionSetEx.LoadMotion(mModel);
        }
        mLoadState = LOAD_STATE_READY;
    }
    return 0;
}

// 0x800EBF1C
void BattleCharaTask::AnalyzePointUserData(const char* data, const GameScene* scene) {
    CharaTask::AnalyzePointUserData(data, scene);

    typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;
    std::string text(data);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "pick=", 5) == 0) {
            std::string option(it->c_str());
            atn::Csv csv(option.c_str() + 5, option.length());
            mAIData.mPick.mState = PickData::STATE_WATCH;
            mAIData.mPick.mDetectRadius = atn::atof(csv.GetNextCell());
            mAIData.mPick.mWarnRadius = atn::atof(csv.GetNextCell());
            mAIData.mPick.mWarpPointId = atoi(csv.GetNextCell());
            mAIData.mPick.mSafeAreaId = atoi(csv.GetNextCell());
            mAIData.mPick.mSightRadius = atn::atof(csv.GetNextCell());
            mAIData.mPick.mUnsafeAreaId = atoi(csv.GetNextCell());
            SetShowHateLine(0);
        } else if (strncmp(it->c_str(), "magicPointId=", 13) == 0) {
            std::string option(it->c_str());
            atn::Csv csv(option.c_str() + 13, option.length());
            mMagicPoint = scene->FindPoint(atoi(csv.GetNextCell()));
        } else if (strncmp(it->c_str(), "movePointType=", 14) == 0) {
            std::string option(it->c_str());
            atn::Csv csv(option.c_str() + 14, option.length());
            mPointMove.SetMovePointType(atoi(csv.GetNextCell()));
        }
    }
}

// 0x800EE180
bool BattleCharaTask::CanDrawHateLine() {
    if (!mShowHateLine) {
        return false;
    }
    if (!IsLiving() || (mType != TYPE_PLAYER && mAIData.mBattleMode == 0)) {
        return false;
    }
    if (IsUntargetable() || mDeadDone) {
        return false;
    }
    if (mAIData.mTarget == 0 || !mAIData.mTarget->IsLiving()) {
        return false;
    }
    if (mAIData.mState == 14) {
        return false;
    }
    if (mStatus.CheckCondition(CharaStatus::COND_DARKNESS)) {
        return false;
    }
    if (GameTask::instance_ != 0 && !GameTask::instance_->IsGatheringEnabled()) {
        return false;
    }
    return true;
}

// 0x800EE360
void BattleCharaTask::NotifyDefeat() {
    if (MP::Manager2::instance_ != 0 && MP::Manager2::instance_->IsHost() == 0) {
        return;
    }
    if (mBoss != 1 && GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_LAST_DUNGEON_4) > 0) {
        return;
    }
    if (mParam->CheckParamFlag(CharaParamBase::FLAG_BATTLE_RESULT)) {
        if (BattleResult::instance_ != 0) {
            BattleResult::instance_->AddTreasure(mParam->mTreasureId);
        }
    } else if (mGimmick != 0 && mGimmick->IsFreezeTask()) {
        mGimmick->MeltTask();
        gmk::ScriptParam param;
        param.mState = 3;
        param.mChara = this;
        mGimmick->ScriptTrigger(&param);
    }
}

// 0x800EE494
bool BattleCharaTask::GetMagicApplyPosRot(atn::Vector3& position, atn::Vector3& rotation) {
    if (mMagicPoint != 0) {
        position = mMagicPoint->mPosition;
        rotation.Set(0.0f, mMagicPoint->mRotationY, 0.0f);
        return true;
    }
    return false;
}

// 0x800EE4D8
bool BattleCharaTask::IsAboutToAttack() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl && mControl->IsAboutToAttack()) {
        return true;
    }
    return false;
}

// 0x800EE5AC
void BattleCharaTask::UpdateArmsEfp(Arms* arms) {
    if (arms == 0 || arms->GetParam() == 0) {
        return;
    }
    int start = 0;
    if (IsArmsShown() != 0) {
        start = arms->IsEffectActive(this);
    }
    if (start != 0) {
        arms->PlayEfp();
    } else {
        arms->StopEfp(1);
    }
}

// 0x800EE640
bool BattleCharaTask::IsActiveFriend(const CharaTask* target) const {
    if (target == 0) {
        return false;
    }
    if (target->IsFreezeTask() || target->IsUntargetable() ||
        (target->mStatus.mBaseParam.mMaxLife > 0 && target->mStatus.mLife <= 0) || target->GetParam() == 0) {
        return false;
    }
    if (target->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
        switch (target->GetCtrlModeSub()) {
        case CTRL_SUB_CAUGHT:
        case 18:
        case 82:
        case CTRL_SUB_STICK_BY_QUARK:
        case CTRL_SUB_DRAGGED_START:
        case CTRL_SUB_DRAGGED:
        case 109:
        case CTRL_SUB_MAT_HOLD:
        case CTRL_SUB_MAT_HOLD_DAMAGE:
        case CTRL_SUB_MAT_HOLD_RELEASE:
        case CTRL_SUB_THROWN:
        case CTRL_SUB_THROWN_AWAY:
        case CTRL_SUB_THROWN_AVOID:
        case CTRL_SUB_THREAD_CATCH:
        case CTRL_SUB_THREAD_CATCH_2:
        case CTRL_SUB_THREAD_DEAD:
        case CTRL_SUB_THREAD_RELEASE:
        case CTRL_SUB_BOUND_SHADE:
            return false;
        }
    }
    if (this != 0) {
        if (target->IsSameSide(this, 1) == 0) {
            return false;
        }
        if (mAIData.mAreaID > 0 && target->mAIData.mAreaID > 0 && mAIData.mAreaID != target->mAIData.mAreaID) {
            return false;
        }
    }
    return true;
}

// 0x800EE794
int BattleCharaTask::MoveToMagicCircle(SkillEffect* effect) {
    if (!IsLiving()) {
        return 0;
    }
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    float radius;
    if (effect == 0 && SkillEffectManager::instance_ != 0) {
        float min = 1e16f;
        for (int i = 0; i < 32; i++) {
            SkillEffect* other = SkillEffectManager::instance_->GetEffect(i);
            if (IsActiveFriend(other->mOwner)) {
                const db::Skill* skill = other->mSkill;
                if (skill != 0 && IsRecoverCircle(skill) &&
                    (skill->mFlags & db::Skill::FLAG_AI_IGNORE) != db::Skill::FLAG_AI_IGNORE) {
                    float squareLength = (other->GetPosition() - mPosition).GetSquareLength();
                    if (squareLength < min) {
                        min = squareLength;
                        effect = other;
                    }
                }
            }
        }
        for (int i = 0; i < 32; i++) {
            SkillEffect* other = SkillEffectManager::instance_->GetEffect(i);
            if (IsActiveFriend(other->mOwner)) {
                const db::Skill* skill = other->mSkill;
                if (skill != 0 && IsRecoverCircle(skill) &&
                    (skill->mFlags & db::Skill::FLAG_REFLECT_SHOTS) == db::Skill::FLAG_REFLECT_SHOTS &&
                    (skill->mFlags & db::Skill::FLAG_AI_IGNORE) != db::Skill::FLAG_AI_IGNORE) {
                    effect = other;
                    break;
                }
            }
        }
    }
    if (effect != 0) {
        position = effect->GetPosition();
        radius = effect->GetRadius();
    } else {
        PlayerTask* target = 0;
        if (PlayerManager::instance_ != 0) {
            float min = 1e16f;
            for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (IsActiveFriend(player)) {
                    const db::Skill* skill = player->GetStatus()->mSkillPacks[0].mSkillIds[0] > 0
                                                 ? db::GetSkill(player->GetStatus()->mSkillPacks[0].mSkillIds[0])
                                                 : 0;
                    if (skill != 0 && IsRecoverCircle(skill)) {
                        float squareLength = (mPosition - player->GetPosition()).GetSquareLength();
                        if (squareLength < min) {
                            min = squareLength;
                            target = player;
                        }
                    }
                }
            }
            if (target == 0) {
                int keys[] = {5, 1, 4, 6};
                for (unsigned int i = 0; i < 4; i++) {
                    PlayerTask* player = PlayerManager::instance_->FindByPlayerType(keys[i]);
                    if (IsActiveFriend(player)) {
                        target = player;
                        break;
                    }
                }
            }
            if (target == 0) {
                float min = 1e16f;
                for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                     player = player->GetNext()) {
                    if (IsActiveFriend(player) &&
                        (player->GetParam()->mJob == CharaParam::JOB_MAGIC ||
                         player->GetParam()->mJob == CharaParam::JOB_HEAL)) {
                        float squareLength = (mPosition - player->GetPosition()).GetSquareLength();
                        if (squareLength < min) {
                            min = squareLength;
                            target = player;
                        }
                    }
                }
            }
            if (target == 0) {
                target = PlayerManager::instance_->GetCharaTop();
            }
        }
        if (target != 0 && target != this) {
            position = target->GetPosition();
            radius = 25.0f;
        } else {
            return 0;
        }
    }
    atn::Vector3 direction = mPosition - position;
    direction.y = 0.0f;
    if (direction.GetLength() > radius) {
        direction.Normalize();
        NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP);
        command.mDelay = rand() % 10;
        command.mPosition = position + direction * radius * 0.7f;
        atn::Vector3 start = command.mPosition;
        atn::Vector3 end = start + atn::Vector3(0.0f, -400.0f, 0.0f);
        start.y += 10.0f;
        atn::ColliResult entry;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
            command.mPosition = entry.mContact;
        }
        start = position;
        end = command.mPosition;
        start.y += 10.0f;
        end.y += 10.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
            command.mPosition = entry.mContact;
        }
        start = command.mPosition;
        end = command.mPosition;
        start.y += 10.0f;
        end.y -= 10.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
            command.mPosition = entry.mContact;
        }
        start = command.mPosition;
        start.y += 5.0f;
        if (atn::ColliList::GetInstance()->FindSphereHit(&entry, start, atn::Vector3(0.0f, 0.0f, 0.0f), 5.0f,
                                                         GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                      0) != 0) {
            command.mPosition = entry.mPosition;
            command.mPosition.y -= 5.0f;
        }
        SetNextAction(command);
        mAIData.mTargetEffect = effect;
        mAIData.mTargetEffectTime = 150;
        return 1;
    }
    return 0;
}

// 0x800EEFDC
bool BattleCharaTask::IsLimitAttackers() {
    if (mCharaId == db::CHARA_ID_TASHA && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (map->GetMapType() == MapTask::MAP_TYPE_DUNGEON && map->GetMapId() == db::DUNGEON_HARBOR) {
            return false;
        }
    }
    return !mAttractHate && !mProvoking && MP::Manager2::instance_ == 0;
}
