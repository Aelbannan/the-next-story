#include "LastCocoonEgg.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <string.h>

#include <boost/tokenizer.hpp>

#include "BattleTask.h"
#include "Event/CommonData.h"
#include "GameScene.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "PopupTask.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Keyboard.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"


typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

static atn::Color sLightColor(0.8f, 0.8f, 0.8f, 1.0f);

inline void LastCocoonEgg::ResetAction(int action) {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void LastCocoonEgg::EndAction() {
    ResetAction(ACTION_MODE_NORMAL);
    mScreenEffectIndex = 0;
    mIsFloating = 1;
}

inline void LastCocoonEgg::SetCatchMotion(int motionNo, float blend, int loop, float speed) {
    mIvyModel.SetActiveSetNum(1);
    mIvyModel.SetMotionWeight(0, 1.0f);
    mIvyModel.SetMotionSpeed(0, speed);
    mIvyModel.SetMotion(0, motionNo, blend, loop, 1, 0.1f, 1);
}

inline void LastCocoonEgg::ReleaseChara() {
    if (mCaughtChara != 0) {
        if (mCaughtChara->IsLiving()) {
            atn::Vector3 direction = mCaughtChara->GetPosition() - mPosition;
            direction.y = 0.0f;
            direction.Normalize();
            direction *= 8.0f;
            mCaughtChara->SetPushVelocity(direction);
            mCaughtChara->StartRelease(-1);
        } else {
            mCaughtChara->SetAttachMatrix(0);
        }
        mCaughtChara = 0;
    }
    mCatchTimer = 0;
    mCatchState = CATCH_NONE;
}

inline void LastCocoonEgg::PlayGuardEffect() {
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBs039dEfp, &mModel, 1.0f);
}

inline LastCocoonEgg::DrainEffect* LastCocoonEgg::FindUnusedDrain() {
    for (int i = 0; i < 32; i++) {
        if (mDrainEffects[i].mUsed == 0) {
            return &mDrainEffects[i];
        }
    }
    return 0;
}

inline void LastCocoonEgg::SetCaughtChara(CharaTask* chara) {
    mCaughtChara = chara;
    if (chara != 0 && mCatchPointMatrix != 0) {
        atn::Vector3 direction = chara->GetPosition() - mPosition;
        direction.y = 0.0f;
        direction.Normalize();
        mIvyPosition = mCaughtChara->GetPosition() - direction * 30.0f;
        mIvyRotation = atn::GetRotationFromDirection(direction);
        mIvyMatrix = atn::TransMatrix(mIvyPosition);
        mIvyMatrix.RotateYXZ(mIvyRotation);
        mIvyGoalPosition = mCaughtChara->GetPosition();
        mIvyGoalPosition += direction * mModelScale * 2.0f;
        mIvyGoalPosition.y += 30.0f;
        mCaughtChara->StartCaught(mCatchPointMatrix, 10, MOTION_ID::CH_DMA06B02, -1);
    }
}

inline atn::Vector3 LastCocoonEgg::GetCenter() const {
    return atn::Vector3(mPosition.x, 10.0f + mPosition.y, mPosition.z);
}

LastCocoonEgg::LastCocoonEgg(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mUnk14C4(0), mFloatTimer(0),
      mIsFloating(1), mModelScale(1.0f), mScaleSpeed(0.05f), mLightPhase(0.0f), mLightSpeed(1.0f), mLightOn(0),
      mCatchState(CATCH_NONE), mIvyModel(0, 0x23A), mLastCaughtChara(0), mLastCaughtTimer(0),
      mIvyGoalPosition(0.0f, 0.0f, 0.0f),
      mExplosionCount(2), mShieldBroken(0), mUnk1984(0), mScreenEffectIndex(0), mScreenEffectRate(0.1f), mDebugDisp(0),
      mThrowPower(40.0f), mGrowScaling(1) {
    mBoss = 1;
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_KYORO);
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_OTTOTTO);
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_FALL);
    Event::String path("database/chara/special/");
    Event::String name("db_last_cocoon.csv");
    Event::String text(point->mUserData);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mIvyModel.LoadTexturesOrSkip(1);
    mIvyModel.LoadRequest("/data/model/em314_00_bs00.model", 0);
    mIvyModel.LoadMotion(MOTION_ID::CH_SK01A, "/data/motion/em314_atn00a_00.motion");
    mIvyModel.LoadMotion(MOTION_ID::CH_SK01B, "/data/motion/em314_atn00b_00.motion");
    mIvyModel.LoadMotion(MOTION_ID::CH_SK01C, "/data/motion/em314_atn00c_00.motion");
    mIvyPosition = atn::constant::VEC3_ZERO;
    mIvyRotation = atn::constant::VEC3_ZERO;
    mIvyMatrix.SetIdentity();
    mCatchPointMatrix = 0;
    mCaughtChara = 0;
    mPlayerStates.clear();
    mShieldEffectOn = 0;
    mShieldHitsLeft = 30;
    mBs039aEfp.LoadRequest("ef_bs039a.efp");
    mBs039dEfp.LoadRequest("ef_bs039d.efp");
    mBs039eEfp.LoadRequest("ef_bs039e.efp");
    mBs040aEfp.LoadRequest("ef_bs040a.efp");
    mBs040cEfp.LoadRequest("ef_bs040c.efp");
    mBs034cEfp.LoadRequest("ef_bs034c.efp");
    mBs034b01Eff.LoadRequest("ef_bs034b_01.eff");
    mBs045aEfp.LoadRequest("ef_bs045a.efp");
    mBs045eEfp.LoadRequest("ef_bs045e.efp");
}

LastCocoonEgg::~LastCocoonEgg() {}

bool LastCocoonEgg::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mIvyModel.IsLoading() && !mBs039aEfp.IsLoading() &&
        !mBs039dEfp.IsLoading() && !mBs039eEfp.IsLoading() && !mBs040aEfp.IsLoading() && !mBs040cEfp.IsLoading() &&
        !mBs034cEfp.IsLoading() && !mBs034b01Eff.IsLoading() && !mBs045aEfp.IsLoading() && !mBs045eEfp.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GUARD_BREAK | CharaStatus::COND_GATHERING_SLOW |
                                    CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        CreateMindows();
        if (mParamFile.GetBuffer() != 0 && GameTask::Order() != 0) {
            if (GameTask::Order()->GetCurrentScene() != 0) {
                // Nothing is read from the file.
                atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
                do {
                    csv.GetNextCell();
                } while (csv.NextLine());
            }
        }
        mCatchPointMatrix = mIvyModel.GetNodeMatrix("catch_point");
        mStatus.mHP = 1.0f;
        SetTargetMode(TARGET_MODE_NONE);
        PlayerState state;
        state.mBulletCount = 0.0f;
        state.mFrame = 0;
        state.mHitCount = 0;
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            state.mChara = player;
            state.mWasPsycho = 0;
            switch (db::GetPlayerTypeFromCharaId(player->GetCharaId())) {
                case db::PLAYER_TYPE_ELZA:
                    state.mFlagId = 180;
                    break;
                case db::PLAYER_TYPE_SEIREN:
                    state.mFlagId = 181;
                    break;
                case db::PLAYER_TYPE_YURIS:
                    state.mFlagId = 182;
                    break;
                case db::PLAYER_TYPE_MANAMIA:
                    state.mFlagId = 184;
                    break;
                case db::PLAYER_TYPE_JACKAL:
                    state.mFlagId = 183;
                    break;
                default:
                    state.mFlagId = 180;
                    break;
            }
            mPlayerStates.push_back(state);
        }
        mDefaultScreenEffect.mBloom = atn::RenderConfig::Order()->GetBloom();
        mDefaultScreenEffect.mColor = atn::RenderConfig::Order()->GetColorMatrix();
        mCurrentScreenEffect.mBloom = mDefaultScreenEffect.mBloom;
        mCurrentScreenEffect.mColor = mDefaultScreenEffect.mColor;
        for (int i = 0; i < 4; i++) {
            mScreenEffects[i].mBloom = mDefaultScreenEffect.mBloom;
            mScreenEffects[i].mColor = mDefaultScreenEffect.mColor;
        }
        mScreenEffects[0].mBloom.mScale[0] = 2;
        mScreenEffects[0].mBloom.mScale[1] = 2;
        mScreenEffects[0].mBloom.mScale[2] = 2;
        mScreenEffects[0].mBloom.mColor[0] = atn::Color(0xFF234794);
        mScreenEffects[0].mColor.mRow[0] = atn::Vector4(0.9f, 0.1f, 0.1f, 0.0f);
        mScreenEffects[0].mColor.mRow[1] = atn::Vector4(0.1f, 0.9f, 0.1f, 0.0f);
        mScreenEffects[0].mColor.mRow[2] = atn::Vector4(0.1f, 0.1f, 1.0f, 0.0f);
        mScreenEffects[1].mBloom.mScale[0] = 2;
        mScreenEffects[1].mBloom.mScale[1] = 2;
        mScreenEffects[1].mBloom.mScale[2] = 2;
        mScreenEffects[1].mBloom.mColor[0] = atn::Color(0xFF800000);
        mScreenEffects[1].mColor.mRow[0] = atn::Vector4(2.0f, 0.1f, 0.1f, 0.0f);
        mScreenEffects[1].mColor.mRow[1] = atn::Vector4(0.1f, 0.7f, 0.1f, 0.0f);
        mScreenEffects[1].mColor.mRow[2] = atn::Vector4(0.1f, 0.1f, 0.7f, 0.0f);
        mScreenEffects[2].mBloom.mScale[0] = 2;
        mScreenEffects[2].mBloom.mScale[1] = 2;
        mScreenEffects[2].mBloom.mScale[2] = 2;
        mScreenEffects[2].mBloom.mColor[0] = atn::Color(0xFFFFFFFF);
        mScreenEffects[2].mColor.mRow[0] = atn::Vector4(0.9f, 0.1f, 0.1f, 0.0f);
        mScreenEffects[2].mColor.mRow[1] = atn::Vector4(0.1f, 0.9f, 0.1f, 0.0f);
        mScreenEffects[2].mColor.mRow[2] = atn::Vector4(0.1f, 0.1f, 1.0f, 0.0f);
        mScreenEffects[3].mBloom.mScale[0] = 2;
        mScreenEffects[3].mBloom.mScale[1] = 2;
        mScreenEffects[3].mBloom.mScale[2] = 2;
        mScreenEffects[3].mBloom.mColor[0] = atn::Color(0xFF004000);
        mScreenEffects[3].mColor.mRow[0] = atn::Vector4(0.9f, 0.1f, 0.1f, 0.0f);
        mScreenEffects[3].mColor.mRow[1] = atn::Vector4(0.1f, 0.9f, 0.1f, 0.0f);
        mScreenEffects[3].mColor.mRow[2] = atn::Vector4(0.1f, 0.1f, 1.0f, 0.0f);
        return true;
    }
    return false;
}

void LastCocoonEgg::Execute() {
    SelectTarget();
    if (mDebugDisp != 0) {
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'M') && mCatchState == CATCH_NONE) {
            CatchChara(mTarget);
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'K')) {
            StartExplosion(mTarget);
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'N')) {
            StartShootAll();
        }
    }
    mActionTimer++;
    mCatchTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        mLightOn = 0;
        mActionTimer = 0;
        mCatchTimer = 0;
        if (mAIData.mBattleMode == 0) {
            mStatus.mHP = 1.0f;
        }
    } else {
        if (mShieldEffectOn == 0 && mShieldHitsLeft >= 0) {
            StartShieldEffect();
        }
        if (mShieldBroken == 0 && mStatus.GetHPRate() >= 1.0f) {
            StartShieldBreak();
        }
        mLightOn = 1;
        if (mTarget != 0) {
            switch (mActionMode) {
                case ACTION_MODE_EXPLOSION:
                    UpdateExplosion();
                    break;
                case ACTION_MODE_SHOOT_ALL:
                    UpdateShootAll();
                    break;
                case ACTION_MODE_SHIELD_BREAK:
                    UpdateShieldBreak();
                    break;
                default:
                    UpdateDefaultAction();
                    if (mCtrlMode == CONTROL_MODE_ACTION) {
                        StartNextAction();
                    }
                    break;
            }
        }
        switch (mCatchState) {
            case CATCH_START:
                UpdateCatchStart();
                break;
            case CATCH_HOLD:
                UpdateCatchHold();
                break;
            case CATCH_THROW:
                UpdateCatchThrow();
                break;
            default:
                if (mActionMode != ACTION_MODE_SHIELD_BREAK) {
                    if (mLastCaughtTimer > 0) {
                        mLastCaughtTimer--;
                        if (mLastCaughtTimer == 0) {
                            mLastCaughtChara = 0;
                        }
                    }
                    for (unsigned int i = 0; i < mPlayerStates.size(); i++) {
                        if ((mPlayerStates[i].mChara->GetPosition() - mPosition).GetSquareLength() < 50.0f * 50.0f &&
                            mLastCaughtChara != mPlayerStates[i].mChara) {
                            CatchChara(mPlayerStates[i].mChara);
                            mLastCaughtChara = mPlayerStates[i].mChara;
                            mLastCaughtTimer = 120;
                            break;
                        }
                    }
                }
                break;
        }
        if (mActionMode != ACTION_MODE_SHIELD_BREAK) {
            mModelScale = 1.0f + mStatus.GetHPRate();
            mModelScale = floorf(2.0f * mModelScale) / 2.0f;
        }
        UpdateDrain();
        mShake.Update();
    }
    UpdateStatus();
    UpdateMove();
    UpdateColliCapsule();
    UpdateIvyModel();
    UpdateLightColor();
}

inline void LastCocoonEgg::UpdateFilter() {
    mCurrentScreenEffect.mBloom.mEnabled = 1;
    mCurrentScreenEffect.mBloom.mColor[0] = Lerp(
        mCurrentScreenEffect.mBloom.mColor[0], mScreenEffects[mScreenEffectIndex].mBloom.mColor[0], mScreenEffectRate);
    atn::RenderConfig::instance_->SetBloom(mCurrentScreenEffect.mBloom);
    mCurrentScreenEffect.mColor.mEnabled = 1;
    mCurrentScreenEffect.mColor.mRow[0] = atn::Lerp(
        mCurrentScreenEffect.mColor.mRow[0], mScreenEffects[mScreenEffectIndex].mColor.mRow[0], mScreenEffectRate);
    mCurrentScreenEffect.mColor.mRow[1] = atn::Lerp(
        mCurrentScreenEffect.mColor.mRow[1], mScreenEffects[mScreenEffectIndex].mColor.mRow[1], mScreenEffectRate);
    mCurrentScreenEffect.mColor.mRow[2] = atn::Lerp(
        mCurrentScreenEffect.mColor.mRow[2], mScreenEffects[mScreenEffectIndex].mColor.mRow[2], mScreenEffectRate);
    atn::RenderConfig::instance_->SetColorMatrix(mCurrentScreenEffect.mColor);
}

void LastCocoonEgg::Draw() {
    DrawRegister();
    if (mAIData.mBattleMode == 1) {
        UpdateFilter();
    }
}

void LastCocoonEgg::Damaged(AttackInfo& info, int unused) {
    DamagedSub(info);
}

void LastCocoonEgg::DamagedSub(AttackInfo& info) {
    if (mShieldBroken != 0) {
        info.mResult.mAmount = 0;
        info.mResult.mKind = Battle::ApplyResult::KIND_HIT;
        info.mIsPopupShown = 1;
        info.mResultFlags |= AttackInfo::FLAG_GUARDED;
        return;
    }
    for (unsigned int i = 0; i < mPlayerStates.size(); i++) {
        if (info.mAttacker == mPlayerStates[i].mChara) {
            mPlayerStates[i].mHitCount++;
        }
    }
    mShieldHitsLeft--;
    if (mShieldHitsLeft < 0) {
        StartShieldBreak();
        atn::Vector3 position = GetDamageSphere(0)->mPosition;
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        PopupTask::instance_->AddPopup(PopupTask::TYPE_DAMAGE, L"Shield Break!!", position, 0, 0, 1, 0, 0, 0,
                                       PopupTask::SIZE_NORMAL, -1, -1);
    } else {
        PlayGuardEffect();
        info.mResult.mAmount = 0;
        info.mResult.mKind = Battle::ApplyResult::KIND_HIT;
        info.mIsPopupShown = 1;
        info.mResultFlags |= AttackInfo::FLAG_GUARDED;
    }
}

atn::Vector3 LastCocoonEgg::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mPosition;
    } else {
        position = mDamageSpheres[0].mPosition;
    }
    return position;
}

void LastCocoonEgg::UpdateIvyModel() {
    if (mCatchState != CATCH_NONE) {
        mIvyModel.SetMatrix(mIvyMatrix);
        mIvyModel.ResetLodNo();
        mIvyModel.UpdateMotion(1);
        mIvyModel.CalcMatrixStack(0);
    }
}

void LastCocoonEgg::UpdateMove() {
    if (mAIData.mBattleMode != 0) {
        if (mIsFloating != 0) {
            mFloatTimer++;
        }
        if (mFloatTimer >= 240) {
            mFloatTimer = 0;
        }
        float rate = mFloatTimer / 240.0f;
        float y = sinf(2.0f * (float)M_PI * rate);
        y *= 3.0f;
        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(601);
        if (point != 0) {
            mPosition = point->mPosition;
        } else {
            mPosition = atn::constant::VEC3_ZERO;
        }
        mPosition.y = 15.0f + y;
        mPosition += mShake.GetOffset();
        if (mGrowScaling != 0) {
            atn::Vector3 scale(mModelScale, mModelScale, mModelScale);
            mScale = atn::Lerp(mScale, scale, mScaleSpeed);
        }
    }
    CalcBaseMatrix();
    mModel.ResetLodNo();
    mModel.CalcMatrixStack(0);
}

void LastCocoonEgg::UpdateLightColor() {
    const atn::Material* material = mModel.GetMaterialVariation("light");
    if (material != 0) {
        atn::Color color(0.0f, 0.0f, 0.0f, 1.0f);
        if (mLightOn != 0) {
            if (mActionMode == ACTION_MODE_SHIELD_BREAK) {
                atn::Color current = atn::Color(material->GetMatColor());
                color = Lerp(current, atn::Color(1.0f, 1.0f, 1.0f, 1.0f), 0.1f);
            } else {
                mLightPhase += mLightSpeed;
                if (mLightPhase > 120.0f) {
                    mLightPhase -= 120.0f;
                }
                float rate = 0.5f * sinf(2.0f * (float)M_PI * (mLightPhase / 120.0f)) + 0.5f;
                color = sLightColor * rate;
            }
            color.a = 1.0f;
        }
        mModel.SetMaterialColor("light", color, atn::Color(material->GetSpecColor()),
                                atn::Color(material->GetAmbColor()));
    }
}

void LastCocoonEgg::UpdateDrain() {
    for (unsigned int i = 0; i < mPlayerStates.size(); i++) {
        PlayerState& state = mPlayerStates[i];
        int isPsycho = (state.mChara->GetStatus()->mCondition & CharaStatus::COND_PSYCHO) != 0;
        if (state.mWasPsycho == 0 && isPsycho != 0) {
            GameTask::instance_->SetLocalFlag(state.mFlagId, 1);
        }
        state.mWasPsycho = isPsycho;
        state.mBulletCount = 0.0f;
        if (state.mChara->IsLiving()) {
            state.mBulletCount = BattleTask::instance_->CountHitBullets(state.mChara);
        }
        if (state.mBulletCount <= 0.0f) {
            state.mFrame = 0;
        } else {
            state.mFrame++;
            if (state.mFrame % 40 == 0) {
                Battle::ApplyResult result;
                DrainEffect* effect = FindUnusedDrain();
                if (effect != 0) {
                    float amount = MIN(50.0f * state.mBulletCount, state.mChara->GetStatus()->mHP - 1.0f);
                    result.mKind = Battle::ApplyResult::KIND_HIT;
                    result.mAmount = amount;
                    state.mChara->GetStatus()->ApplyDamage(result.mAmount, 0, 0);
                    BattleTask::instance_->PopupDamage(result,
                                                       state.mChara->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f),
                                                       this, state.mChara, 0, 0);
                    atn::EffectManager::instance_->PlayEfp(mBs034cEfp, state.mChara->GetModel(), 1.0f);
                    effect->mStart = state.mChara->GetModel()->GetNodeMatrix("spine")->GetTranslation();
                    effect->mTarget = mPosition;
                    effect->mTarget.y += 10.0f * mModelScale;
                    effect->mPosition = effect->mStart;
                    effect->mAmount = amount;
                    effect->mMatrix.SetIdentity();
                    effect->mMatrix.SetTranslation(effect->mPosition);
                    effect->mUsed = 1;
                    atn::eff::nbEffGroup(effect, 0);
                    atn::EffectManager::instance_->PlayEx(&mBs034b01Eff, -1, 5, &effect->mMatrix, 0, 0, 1.0f, 0, 0, -1,
                                                          1);
                    atn::SE::Play("SE_EM206_024", mPosition, 1.0f, 0, -1);
                }
            }
        }
    }
    for (int i = 0; i < 32; i++) {
        if (mDrainEffects[i].mUsed != 0) {
            DrainEffect* effect = &mDrainEffects[i];
            atn::Vector3 move = effect->mTarget - effect->mStart;
            move.y = 0.0f;
            move.Normalize();
            atn::Vector3 rest = effect->mTarget - effect->mPosition;
            rest.y = 0.0f;
            if (rest.GetSquareLength() < 1.5f * 1.5f) {
                move *= rest.GetLength();
            } else {
                move *= 1.5f;
            }
            effect->mPosition += move;
            effect->mPosition.y = atn::Lerp(effect->mPosition.y, effect->mTarget.y, 0.2f);
            effect->mMatrix.SetIdentity();
            effect->mMatrix.SetTranslation(effect->mPosition);
            if ((effect->mPosition - effect->mTarget).GetSquareLength() < 1.0f) {
                atn::EffectManager::instance_->GroupClear(effect, 0, 0);
                Battle::ApplyResult result;
                result.mKind = Battle::ApplyResult::KIND_HIT;
                result.mAmount = -effect->mAmount;
                atn::Vector3 position = GetDamageSphere(0)->mPosition;
                position += atn::Vector3(0.0f, 15.0f, 0.0f);
                mStatus.ApplyDamage(result.mAmount, 0, 0);
                BattleTask::instance_->PopupDamage(result, position, this, this, 0, 0);
                effect->mUsed = 0;
            }
        }
    }
}

void LastCocoonEgg::StartShieldEffect() {
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mBs039aEfp, &mModel, 1.0f);
    mShieldEffectOn = 1;
}

void LastCocoonEgg::SelectTarget() {
    mAIData.mPrevTarget = mAIData.mTarget;
    float maxSquareLength = 0.0f;
    CharaTask* target = 0;
    for (unsigned int i = 0; i < mPlayerStates.size(); i++) {
        float squareLength = (mPlayerStates[i].mChara->GetPosition() - mPosition).GetSquareLength();
        if (squareLength > maxSquareLength) {
            if (!mPlayerStates[i].mChara->GetStatus()->CheckCondition(CharaStatus::COND_PSYCHO)) {
                maxSquareLength = squareLength;
                target = mPlayerStates[i].mChara;
            }
        }
    }
    if (target == 0) {
        target = PlayerManager::instance_->GetCharaTop();
    }
    mTargetMode = TARGET_MODE_NONE;
    mTarget = target;
    mAIData.mTarget = target;
}

void LastCocoonEgg::StartNextAction() {
    if (mActionTimer > 45) {
        if (mExplosionCount < 2) {
            mExplosionCount++;
            StartExplosion(mTarget);
        } else {
            mExplosionCount = 0;
            StartShootAll();
        }
    }
}

void LastCocoonEgg::UpdateColliCapsule() {
    mColliSphere.mRadius = mCollisionRadius * mModelScale;
    mColliSphere.mCenter = mPosition + mColliOffset;
    float radius = mColliSphere.mRadius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += MAX(mModelScale * mCollisionHeight - 2.0f * radius, 1.0f);
    mColliCapsule.Set(start, end, radius);
}

void LastCocoonEgg::UpdateDefaultAction() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        SetControlMode(CONTROL_MODE_ACTION);
    }
}

void LastCocoonEgg::UpdateExplosion() {
    if (mActionState == 0) {
        if (mActionTimer > 20) {
            mActionTimer = 0;
            mActionState = 1;
            mExplodePosition = mTarget->GetPosition();
            mExplodeRotation = mTarget->GetRotation();
            mExplodeRotation.x = mExplodeRotation.z = 0.0f;
            atn::EffectManager::instance_->PlayEfp(mBs040cEfp, mExplodePosition, mExplodeRotation, 1.0f);
        }
    } else if (mActionTimer > 15) {
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_LAST_COCOON_MIND_NOISE), mHitId, mExplodePosition,
                                     mExplodeRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        EndAction();
    }
}

void LastCocoonEgg::UpdateShootAll() {
    if (mActionState == 0) {
        if (mActionTimer < 60) {
            mLightSpeed = 9.0f * (mActionTimer / 60.0f) + 1.0f;
        } else {
            mActionTimer = 0;
            mActionState = 1;
            mIsFloating = 0;
            atn::eff::nbEffGroup(this, 1001);
            atn::EffectManager::instance_->PlayEfp(mBs045aEfp, &mModel, 1.0f);
        }
    } else if (mActionState == 1) {
        if (mActionTimer < 45) {
            mLightSpeed = 1.0f;
            return;
        }
        atn::EffectManager::instance_->GroupClear(this, 1001, 0);
        atn::EffectManager::GetInstance()->PlayEfp(mBs045eEfp, &mModel, 1.0f);
        atn::SE::Play("SE_EM206_023", mPosition, 1.0f, 0, -1);
        mSpreadReduction = 1.0f;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving()) {
                atn::Vector3 target = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
                atn::Vector3 direction = (target - GetCenter()).GetNormalize();
                atn::Vector3 position = GetCenter();
                atn::ColliResult entry;
                atn::Segment segment;
                segment.mStart = position + atn::Vector3(direction) * 30.0f;
                segment.mEnd = position;
                if (atn::HitSegmentCapsule(&entry, segment, mColliCapsule.GetShape())) {
                    position = entry.mContact;
                }
                BattleTask::Order()->Throw(this, db::GetSkill(db::SKILL_ID_LAST_COCOON_NEEDLE), position, direction, 0,
                                           Bullet::FLAG_STAY | Bullet::FLAG_STICK, 0, 0.0f, 1.0f);
            }
        }
        for (int i = 0; i < 6; i++) {
            float angle = 2.0f * (float)M_PI * i / 6.0f;
            atn::Vector3 front = atn::GetFront(mRotation);
            front.Transform(atn::RotMatrixY(angle));
            atn::Matrix3x4 matrix = atn::EulerMatrix(atn::GetRotationFromDirection(front));
            // The number of bullets comes from another skill than the one that is thrown.
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_NEEDLES);
            for (int j = 0; j < skill->mEffect.mBulletNum; j++) {
                atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                direction.Transform(
                    atn::RotMatrixY(atn::math::DegreeToRadian(mStatus.mBaseParam.mSpread) * RANDOM_RATE()));
                direction.Transform(atn::RotMatrixZ(2.0f * (float)M_PI * RANDOM_RATE()));
                direction.Transform(matrix);
                atn::Vector3 position = GetCenter();
                atn::ColliResult entry;
                atn::Segment segment;
                segment.mStart = position + atn::Vector3(direction) * 50.0f;
                segment.mEnd = position;
                if (atn::HitSegmentCapsule(&entry, segment, mColliCapsule.GetShape())) {
                    position = entry.mContact;
                }
                BattleTask::Order()->Throw(this, db::GetSkill(db::SKILL_ID_LAST_COCOON_NEEDLE), position, direction, 0,
                                           Bullet::FLAG_STAY | Bullet::FLAG_STICK, 0, 0.0f, 1.0f);
            }
        }
        mSpreadReduction = 0.0f;
        EndAction();
    }
}

void LastCocoonEgg::UpdateShieldBreak() {
    if (mActionState == 0) {
        if (mActionTimer > 90) {
            mActionTimer = 0;
            mActionState = 1;
            mScreenEffectIndex = 2;
            mScreenEffectRate = 0.05f;
        }
    } else if (mActionState == 1) {
        if (mActionTimer > 60) {
            GameTask::instance_->SetLocalFlag(90, 1);
        }
    }
}

void LastCocoonEgg::StartExplosion(CharaTask* target) {
    ResetAction(ACTION_MODE_EXPLOSION);
    atn::SE::Play("SE_EM206_027", mPosition, 1.0f, 0, -1);
    atn::EffectManager::instance_->PlayEfp(mBs040aEfp, &mModel, 1.0f);
}

void LastCocoonEgg::StartShootAll() {
    ResetAction(ACTION_MODE_SHOOT_ALL);
    mShake.Start(50, 1.5f * mModelScale, 1.5f * mModelScale);
    mScreenEffectIndex = 1;
}

void LastCocoonEgg::StartShieldBreak() {
    ResetAction(ACTION_MODE_SHIELD_BREAK);
    atn::EffectManager::instance_->GroupClear(this, 1000, 0);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBs039eEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                               atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f);
    mShieldBroken = 1;
    mScreenEffectIndex = 3;
    mScreenEffectRate = 0.3f;
    mModelScale = 4.0f;
    mScaleSpeed = 0.05f;
    mShake.Start(88, 2.0f, 2.0f);
    GameTask::instance_->GetCamera().SetShake(60, 1.5f, 1.5f);
}

void LastCocoonEgg::CatchChara(CharaTask* chara) {
    if (chara != 0) {
        mCatchTimer = 0;
        mCatchState = CATCH_START;
        SetCatchMotion(MOTION_ID::CH_SK01A, 1.0f, 0, 0.7f);
        mIvyModel.SetMotionFrame(0, 21.0f);
        SetCaughtChara(chara);
    }
}

void LastCocoonEgg::UpdateCatchStart() {
    if (mCaughtChara == 0 || !mCaughtChara->IsLiving() || mCaughtChara->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
        mCaughtChara->GetCtrlModeSub() != CTRL_SUB_CAUGHT) {
        ReleaseChara();
    } else if (mIvyModel.GetMotionFrame(0) >= mIvyModel.GetMotionEndFrame(0)) {
        mCatchTimer = 0;
        mCatchState = CATCH_HOLD;
        SetCatchMotion(MOTION_ID::CH_SK01B, 0.0f, 1, 0.7f);
        if (mCaughtChara != 0) {
            mCaughtChara->GetModel()->SetMotion(0, MOTION_ID::CH_DMA06B02, 0.0f, 1, 0, 0.1f, 1);
        }
    } else {
        mIvyPosition = atn::Lerp(mIvyPosition, mIvyGoalPosition, 0.15f);
        mIvyMatrix.SetIdentity();
        mIvyMatrix = atn::TransMatrix(mIvyPosition);
        mIvyMatrix.RotateYXZ(mIvyRotation);
    }
}

void LastCocoonEgg::UpdateCatchHold() {
    if (mCaughtChara == 0 || !mCaughtChara->IsLiving() || mCaughtChara->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
        mCaughtChara->GetCtrlModeSub() != CTRL_SUB_CAUGHT) {
        ReleaseChara();
    } else if (mCatchTimer > 90) {
        mCatchTimer = 0;
        mCatchState = CATCH_THROW;
        SetCatchMotion(MOTION_ID::CH_SK01C, 0.0f, 0, 1.0f);
    }
}

void LastCocoonEgg::UpdateCatchThrow() {
    if (mCaughtChara == 0 || !mCaughtChara->IsLiving() || mCaughtChara->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
        mCaughtChara->GetCtrlModeSub() != CTRL_SUB_CAUGHT) {
        ReleaseChara();
    } else {
        if (mIvyModel.GetMotionFrame(0) >= mIvyModel.GetMotionEndFrame(0)) {
            mCatchTimer = 0;
            mCatchState = CATCH_NONE;
        }
        if (atn::Abs(mIvyModel.GetMotionFrame(0) - 24.0f) < FLT_EPSILON && mCaughtChara != 0) {
            atn::Vector3 direction = atn::GetFront(mRotation) * mThrowPower;
            mCaughtChara->StartRelease(-1);
            mCaughtChara->StartKnockdown(direction, MOTION_ID::CH_DMA03A01, 0);
            mCaughtChara = 0;
        }
    }
}

void LastCocoonEgg::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("LastCocoonEgg");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddBool("GrowScaling", &mGrowScaling, 0, 0);
    folder->AddFloat("ThrowPower", &mThrowPower, 1.0f, 10000.0f, 10.0f, 0, 0);
}
