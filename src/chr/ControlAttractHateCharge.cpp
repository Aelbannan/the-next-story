#include "chr/ControlAttractHateCharge.h"

#include <macros.h>
#include <stdio.h>
#include <string.h>

#include "AIManager.h"
#include "BattleTask.h"
#include "Config.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MP/Manager2.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "db/VoiceTable.h"

namespace chr {

// 0x8073B1B0, name descriptive: sounds of the charge
static const char* const sChargeSe[] = {
    "SE_BTCOM_026",
    "SE_BTCOM_040",
};

ControlAttractHateCharge::ControlAttractHateCharge(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ATTRACT_HATE);
    atn::Model* model = mOwner->GetModel();
    mOwner->ClearAiAction(0, 1, 1, 1);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SKS01A, 0.0f, 0, 0, 0.1f, 1);
    mTimer = model->GetMotionEndFrame(0);
    atn::SE::Play(sChargeSe[0], mOwner->GetPosition(), 1.0f, 0, -1);
    mOwner->StopMove();
    BattleTask::instance_->PlayAttractHateChargeEfp(mOwner, model);
    BattleTask::instance_->PlayAttractHateStartEfp(mOwner, model, 1);
}

int ControlAttractHateCharge::Execute() {
    int result = 0;
    mTimer -= atn::RenderConfig::instance_->GetFrameStep();
    if (mTimer <= 0.0f) {
        if (mOwner->CanAct()) {
            Config* config = Config::instance_;
            const HateParam* param = GetHateParam(config->mAttractHate.mParamIndex);
            atn::SE::Play(sChargeSe[1], mOwner->GetPosition(), 1.0f, 0, -1);
            mOwner->mAttractHateCharging = 0;
            if (param->mBaseHateNear > 0) {
                CharaTask::AttractHateParam hateParam;
                hateParam.mUnk00 = 1.0f;
                hateParam.mKeepTime = (float)param->mKeepFrame;
                hateParam.mDecayTime = (float)param->mDecayFrame;
                hateParam.mAttackedDelay = (float)config->GetPlayerConfig().mHateAttackedDelayFrame;
                mOwner->StartAttractHate(hateParam);
            }
            BattleTask::instance_->AddAttractHate(0, mOwner, param->mHateNear, param->mHateFar);
            for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                 gimmick = gimmick->GetNext()) {
                switch (gimmick->GetKind()) {
                case GimmickCommon::KIND_ATTRACT_HATE_POINT: {
                    gmk::ScriptParam scriptParam(3);
                    scriptParam.mChara = mOwner;
                    scriptParam.mPosition = mOwner->GetPosition();
                    gimmick->ScriptTrigger(&scriptParam);
                    break;
                }
                case GimmickCommon::KIND_LOTTA_SUMMON: {
                    if (gimmick->IsActive()) {
                        gmk::ScriptParam scriptParam(3);
                        scriptParam.mChara = mOwner;
                        scriptParam.mPosition = mOwner->GetPosition();
                        gimmick->ScriptTrigger(&scriptParam);
                    }
                    break;
                }
                }
            }
        } else {
            mOwner->EndAttractHate(1);
        }
        result = 1;
    }
    return result;
}

void ControlAttractHateCharge::Cancel() {
    BattleTask::instance_->StopAttractHateEfp(mOwner);
    BattleTask::instance_->StopAttractHateStartEfp(mOwner);
}

ControlOverdrive::ControlOverdrive(CharaTask* owner, int skillId)
    : ControlBase(owner), mSkillId(skillId), mApplied(false), mEfpPlayed(false) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_OVERDRIVE);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_ASA19_04, 0.0f, 0, 0, 0.1f, 1);
    mOwner->StopMove();
    mOwner->ClearAiAction(0, 1, 1, 1);
    mOwner->SetGuard(0);
    mOwner->SetLookTarget(0);
    if (!mEfpPlayed) {
        mEfpPlayed = true;
        const db::Skill* skill = db::GetSkill(mSkillId);
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->PlayApplyEfp(skill->mEffectId, 0, 0, mOwner->GetModel(), atn::constant::VEC3_ZERO,
                                                atn::constant::VEC3_ZERO, 1.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        }
    }
    if (mOwner->mVoiceTable != 0 && mOwner->mVoiceTable->GetVoiceName(db::VoiceTable::VOICE_TENSION_MAX_1) != 0) {
        char buf[0x100];
        sprintf(buf, "%s", mOwner->mVoiceTable->GetVoiceName(db::VoiceTable::VOICE_TENSION_MAX_1));
        buf[strlen(buf) - 1] = '\0';
        atn::SE::Play(buf, 1.0f, 0, -1);
    }
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_TENSION_MAX_1, 0, 1.0f, 10.0f);
    }
    mOwner->SetSkill(db::GetSkill(mSkillId));
}

int ControlOverdrive::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    if (mOwner->IsPlayer() && MP::Manager2::instance_ == 0) {
        if (model->GetMotionFrame(0) >= 14.0f && model->GetMotionFrame(0) <= 20.0f) {
            // Not used; the comparison is still in the game (0x801B7A60). The name is descriptive.
            float step = MAX(0.2f, atn::RenderConfig::instance_->GetFrameStep() - 0.1f);
        }
    }
    if (model->GetMotionFrame(0) >= 50.0f && !mApplied) {
        mApplied = true;
        const db::Skill* skill = db::GetSkill(mSkillId);
        mOwner->SetSkill(skill);
        float rate = 1.0f;
        rate += (float)mOwner->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_TENSION_CONT, -1) / 100.0f;
        int time = (int)((float)skill->mEffect.mDuration * rate);
        mOwner->GetStatus()->mTensionTime = (float)time;
        mOwner->GetStatus()->mTensionTimeMax = (float)time;
        BattleTask::Order()->ApplySkillInRange(mOwner, skill, BattleTask::Order()->GetHitId(), mOwner->GetPosition(),
                                               0, 30, -1, 0);
        mOwner->GetStatus()->mTension = 0.0f;
        if (AIManager::Instance() != 0 && AIManager::Instance()->FindTarget(mOwner, skill) != 0) {
            AIManager::Instance()->RemoveTarget(mOwner, skill);
        }
        if (Config::instance_->GetPlayerConfig().mOverdriveExplosion != 0) {
            BattleTask::Order()->Explode(mOwner, db::GetSkill(db::SKILL_ID_OVERDRIVE_EXPLOSION),
                                         BattleTask::Order()->GetHitId(),
                                               mOwner->GetPosition(), mOwner->GetRotation(), 0.0f, 0, 30, -1, -1, 1.0f);
        }
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

}  // namespace chr
