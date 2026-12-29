#include "Np131LivingArmor.h"

#include <math.h>
#include <stdlib.h>

#include "BattleTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"
#include "std/vector.h"

// Set by the first armor of a frame that looked for the gimmick near the player.
static int sGimmickChecked;

// One of the usable gimmicks at random.
static inline GimmickCommon* ChooseGimmick() {
    std::vector<GimmickCommon*> gimmicks;
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetId() == 5009 && gimmick->GetState() == 2) {
            gimmicks.push_back(gimmick);
        }
    }
    return gimmicks.size() == 0 ? 0 : gimmicks[rand() % gimmicks.size()];
}

Np131LivingArmor::Np131LivingArmor(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mUnk14B0(0),
      mUnk14B4(0),
      mExplodeState(EXPLODE_NONE),
      mUnk14E4(0),
      mCountDownFrame(0),
      mWasPlayerHide(0),
      mWasGimmickUsable(0) {
    mCharaFlags |= CHARA_FLAG_NO_ATTRACT_HATE;
    mStartEff.LoadRequest("ef_uc069.eff");
    mFlyEff.LoadRequest("gm005_009a_01.eff");
    mGimmickEfp.LoadRequest("ef_uc068.efp");
    mDrawCountDown = 1;
}

Np131LivingArmor::~Np131LivingArmor() {}

bool Np131LivingArmor::Query() {
    if (mStartEff.IsLoading() || mFlyEff.IsLoading() || mGimmickEfp.IsLoading()) {
        return false;
    }
    if (BattleCharaTask::Query()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_STONE | CharaStatus::COND_CHARM;
        mRestoreHP = 0.8f * mStatus.GetMaxHP();
        return true;
    }
    return false;
}

inline void Np131LivingArmor::PlayStartEffect() {
    atn::Color color(0.8f, 0.8f, 0.8f, 0.5f);
    atn::eff::nbEffGroup(&mStartEff, 0);
    atn::EffectManager::instance_->PlayEx(&mStartEff, -1, 5, &mModel.GetPose(), 0, 0, 1.0f, &color, 0, -1, 1);
}

void Np131LivingArmor::ControlGimmickAction() {
    ControlAction();
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        mActionMode = ACTION_MODE_NORMAL;
        if (mPosition.y > 90.0f) {
            mPushVelocity = GetDirection() * 3.0f;
        }
        ResetControl(0, 0, 0);
        ClearAiAction(0, 1, 1, 1);
    }
    Update();
    UpdateStatus();
}

void Np131LivingArmor::Execute() {
    mShowHateLine = 1;
    mShowStatus = 1;
    switch (mActionMode) {
    case ACTION_MODE_FLY_TO_GIMMICK:
        UpdateFlyToGimmick();
        mShowHateLine = 0;
        mShowStatus = 0;
        mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
        break;
    case ACTION_MODE_GIMMICK_ACTION:
        ControlGimmickAction();
        mShowHateLine = 0;
        mShowStatus = 0;
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
        break;
    case ACTION_MODE_DEAD:
        if (mExplodeState == EXPLODE_COUNTDOWN) {
            mCountDownFrame++;
            mPosition.y += 0.2f;
            mRotation.y += (float)M_PI / 10.0f;
            mScale *= 0.99f;
            float brightness = atn::Lerp(0.8f, 1.0f, mCountDownFrame / 60.0f);
            float alpha = atn::Lerp(0.5f, 1.0f, mCountDownFrame / 60.0f);
            atn::Color color(brightness, brightness, brightness, alpha);
            atn::EffectManager::instance_->GroupSetColor(&mStartEff, 0, &color);
            Update();
            UpdateStatus();
            if (mCountDownFrame > 60) {
                atn::Vector3 position = mPosition;
                position.y += 8.0f;
                atn::EffectManager::instance_->GroupClear(&mStartEff, 0, 1);
                BattleTask* battle = BattleTask::instance_;
                // BUG: the raised position is not used.
                battle->Explode(this, db::GetSkill(db::SKILL_ID_SOUL_EXPLOSION), battle->GetHitId(), mPosition,
                                mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                SetDead();
                mExplodeState = EXPLODE_EXPLODED;
            }
        } else if (mExplodeState == EXPLODE_EXPLODED) {
            ControlDeadNpc();
            Update();
            UpdateStatus();
        } else if (!IsControlEnd()) {
            ControlDeadNpc();
            Update();
            UpdateStatus();
        } else {
            BattleTask::instance_->PlayVanishEfp(&mModel);
            GimmickCommon* gimmick = ChooseGimmick();
            SetVisible(0);
            mActionGimmick = gimmick;
            mActionMode = ACTION_MODE_FLY_TO_GIMMICK;
            PlayStartEffect();
            mPosition.y += 4.0f;
            CalcBaseMatrix();
            mStatus.ResetHpMp();
            mStatus.mHP = mRestoreHP;
            mAIData.mBattleMode = 1;
            mUnk14B4 = 0;
            mFlyFrame = 0;
            if (GameTask::instance_->GetLocalFlag(250) == 0) {
                GameTask::instance_->SetLocalFlag(250, mScriptID);
            }
        }
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
        break;
    default:
        ExecuteChara();
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
        break;
    }
    if (sGimmickChecked == 0) {
        UpdateNearGimmick();
        sGimmickChecked = 1;
    }
}

void Np131LivingArmor::Draw() {
    sGimmickChecked = 0;
    DrawRegister();
    if (Config::instance_->mDrawCharaColli != 0) {
        atn::DrawHelper::instance_->DrawFan(mPosition.x, 3.0f + mPosition.y, mPosition.z, mRotation.y, 0.0f, 12.0f,
                                            (float)M_PI / 2.0f, 20, 0xFFFF0000);
    }
}

void Np131LivingArmor::DrawCountDownUI(GameUI* ui) {
    if (mActionMode == ACTION_MODE_DEAD && mExplodeState == EXPLODE_COUNTDOWN) {
        float rest = 1.0f - mCountDownFrame / 60.0f;
        rest *= 90.0f;
        atn::Vector3 position = mPosition + atn::Vector3(0.0f, 10.0f, 0.0f);
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
        if (0.0f < screen.z && screen.z < 1.0f) {
            int count = 0.999f + rest;
            if (count < 0) {
                count = 0;
            }
            ui->DrawCountDown(2, count, screen, 1, 0);
        }
    }
}

void Np131LivingArmor::UpdateFlyToGimmick() {
    if (mActionGimmick != 0 && mActionGimmick->GetState() != 2) {
        mActionGimmick = ChooseGimmick();
    }
    if (mActionGimmick == 0) {
        mExplodeState = EXPLODE_COUNTDOWN;
        mCountDownFrame = 0;
        SetDead();
        return;
    }
    mFlyFrame++;
    atn::Vector3 target = mActionGimmick->GetPosition();
    target.y += 10.0f;
    atn::Vector3 direction = target - mPosition;
    float squareLength = direction.x * direction.x + direction.z * direction.z;
    if (squareLength > 625.0f) {
        direction.y = 0.0f;
    }
    if (direction.GetLength() < 4.0f) {
        atn::EffectManager::instance_->GroupClear(&mStartEff, 0, 1);
        mActionGimmick->SetGimmickState(1);
        mPosition = mActionGimmick->GetPosition();
        mRotation = mActionGimmick->mRotation;
        mActionMode = ACTION_MODE_GIMMICK_ACTION;
        mStatus.ResetHpMp();
        mStatus.mLife = 0;
        mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        ClearAiAction(0, 1, 1, 1);
        mAIData.mBattleMode = 1;
        StartOneMotion(MOTION_ID::CH_WTN00, 0, 0, -1.0f, -1.0f);
        mModel.SetMotionBlend(0, 1.0f);
        SetVisible(1);
        mInactive = 0;
        Update();
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEx(&mFlyEff, &mPosition, &mRotation, 1.0f);
        mUnk14E4++;
        Update();
    } else {
        direction.Normalize();
        float speed = mFlyFrame > 30 ? 1.2f : 0.8f;
        mPosition += direction * (speed * mStatus.GetMotionSpeedRate());
        mRotation = atn::GetRotationFromDirection(direction);
        CalcBaseMatrix();
        Update();
        atn::Capsule shape;
        shape.mStart = mPosition;
        shape.mEnd = mPosition;
        shape.mEnd.y += 0.1f;
        shape.mRadius = 3.0f;
        mColliCapsule.mShape = shape;
        mDamageSpheres[0].mPosition = mPosition;
        mDamageSpheres[0].mRadius = 3.0f;
    }
}

void Np131LivingArmor::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_FLY_TO_GIMMICK) {
        info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
        info.mIsPopupShown = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mResult.mAmount = 0;
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Np131LivingArmor::DamagedSub(AttackInfo& info) {
    BattleCharaTask::DamagedSub(info);
}

void Np131LivingArmor::UpdateNearGimmick() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    GimmickCommon* nearest = 0;
    float nearestDistance = 1e16f;
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetId() == 5009 && gimmick->GetState() == 2) {
            atn::Vector3 difference = player->GetPosition() - gimmick->GetPosition();
            if (difference.GetLength() < nearestDistance) {
                nearestDistance = difference.GetLength();
                nearest = gimmick;
            }
        }
    }
    if (nearest == 0) {
        return;
    }
    int usable = 0;
    atn::Vector3 direction = nearest->GetPosition() - player->GetPosition();
    direction.y = 0.0f;
    // BUG: direction is not normalized.
    if (nearestDistance < 30.0f && direction.Dot(player->GetDirection()) > cosf((float)M_PI / 4.0f)) {
        if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
            if (player->GetCtrlModeSub() == CTRL_SUB_ATTACK) {
                usable = 1;
            }
        } else if (player->IsNormalMode(0) && mWasPlayerHide == 0 && !player->GetCrouch() && !player->GetHide()) {
            usable = 1;
        }
    }
    if (mWasGimmickUsable != 0) {
        if (GameUI::instance_ != 0) {
            GameUI::IconInfo& help = GameUI::instance_->mButtonRHelp;
            help.mAction = GameUI::IconInfo::ICON_TALK;
            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_ATTACK;
            help.mItemNum = -1;
            help.mTarget = 0;
            help.mItem = 0;
            help.mHasPriority = 0;
            help.mReactionIndex = 0;
        }
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            player->StartBreakArmor(nearest, this);
            nearest->SetGimmickState(3);
            atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
            if (GameUI::instance_ != 0) {
                GameUI::instance_->ClearButtonHelp();
            }
        }
    }
    mWasPlayerHide = player->GetHide();
    mWasGimmickUsable = usable;
}

void Np131LivingArmor::PlayGimmickEffect(const GimmickCommon* gimmick) {
    if (gimmick != 0) {
        atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mGimmickEfp, gimmick->GetPosition(), gimmick->mRotation, 1.0f, color);
        atn::SE::Play("SE_NP132_002", 1.0f, 0, -1);
    }
}
