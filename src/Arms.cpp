#include "Arms.h"

#include <stdio.h>
#include <string.h>

#include "BattleTask.h"
#include "CharaTask.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "ReplayBuffer.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/File.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Item.h"
#include "db/Skill.h"

Arms::Arms(int category, int number, int c, CharaTask* owner, int unused)
    : mCategory(category), mNumber(number), mUnk00C(c), mModel(0x505), mParentMtx(0), mRotation(0.0f, 0.0f, 0.0f),
      mScale(1.0f, 1.0f, 1.0f), mOwner(owner), mShotNodeNo(-1), mState(STATE_READY), mUseNum(-1), mIsUseLimited(0),
      mEfpPlaying(0),
      mEffect(0) {
    mMtx.SetIdentity();
    mParam = GetArmsParam(mCategory, mNumber);
    mEffect = GetWeaponEffect(mCategory, mNumber);
    if (!mParam->mFileName.empty()) {
        std::string name = atn::FileGetNameWithoutExtension(mParam->mFileName.c_str());
        char path[256];
        sprintf(path, "/database/equipment/%s.chr", name.c_str());
        mFile.LoadRequest(path);
        mState = STATE_FILE;
    }
    for (int i = 0; i < 3; i++) {
        mSkills[i] = db::GetSkill(mParam->mSkillIds[i]);
    }
}

Arms::~Arms() {
    StopEfp(0);
}

int Arms::IsLoading() {
    switch (mState) {
    case STATE_FILE:
        if (mFile.IsLoading()) {
            return 1;
        }
        mState = STATE_PARSE;
        // fall through
    case STATE_PARSE:
        ReadChrFile();
        mFile.Release();
        mState = STATE_MODEL;
        // fall through
    case STATE_MODEL:
        if (mModel.IsLoading()) {
            return 1;
        }
        if (mEfp && mEfp.get()->IsLoading()) {
            return 1;
        }
        mShotNodeNo = mModel.GetNodeNoByName("shot", 0);
        mState = STATE_READY;
        break;
    }
    return 0;
}

void Arms::ReadChrFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char name[256];
    char material[256];
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "MODEL") == 0) {
            strcpy(name, csv.GetNextCell());
            strcpy(material, csv.GetNextCell());
            if (strcmp(material, "") == 0) {
                mModel.LoadRequest(name, 0);
            } else {
                mModel.LoadRequest(name, material);
            }
        } else if (strcmp(cell, "MODEL_LOD") == 0) {
            strcpy(name, csv.GetNextCell());
            // BUG: material is not set yet when MODEL_LOD stands in front of MODEL.
            if (strcmp(material, "") == 0) {
                mModel.AddLod(name, 0, atn::atof(csv.GetNextCell()));
            } else {
                mModel.AddLod(name, material, atn::atof(csv.GetNextCell()));
            }
        } else if (strcmp(cell, "ROTATION") == 0) {
            mRotation.x = atn::atof(csv.GetNextCell());
            mRotation.y = atn::atof(csv.GetNextCell());
            mRotation.z = atn::atof(csv.GetNextCell());
            mRotation.x = atn::math::DegreeToRadian(mRotation.x);
            mRotation.y = atn::math::DegreeToRadian(mRotation.y);
            mRotation.z = atn::math::DegreeToRadian(mRotation.z);
        } else if (strcmp(cell, "SCALE") == 0) {
            mScale.x = atn::atof(csv.GetNextCell());
            mScale.y = atn::atof(csv.GetNextCell());
            mScale.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "EFP") == 0) {
            mEfp.reset(new (MEMORY_TAG_1, "", "", 0) atn::EfpFile);
            mEfp->LoadRequest(csv.GetNextCell());
        }
    } while (csv.NextLine());

    if (mEfp.get() == 0 && mEffect != 0) {
        mEfp.reset(new (MEMORY_TAG_1, "", "", 0) atn::EfpFile);
        char path[256];
        sprintf(path, "%s.efp\0", mEffect->mName.c_str());
        mEfp->LoadRequest(path);
    }
}

void Arms::UpdateMatrix() {
    if (mState != STATE_READY) {
        IsLoading();
        return;
    }
    atn::Matrix3x4 matrix = mParentMtx != 0 ? *mParentMtx : atn::constant::MTX34_IDENTITY;
    matrix = matrix * mMtx;
    matrix.RotateYXZ(mRotation);
    matrix.Scale(mScale);
    mModel.SetMatrix(matrix);
    if (mModel.mLod[0].mChunk != 0) {
        mModel.CalcMatrixStack(0, 0);
    }
}

void Arms::DrawRegister() {
    if (mState == STATE_READY && mModel.mLod[0].mChunk != 0) {
        mModel.DrawRegister();
    }
}

atn::Vector3 Arms::GetShotPosition() const {
    if (mShotNodeNo >= 0) {
        return mModel.GetNodeMatrix(mShotNodeNo)->GetTranslation();
    }
    return mModel.GetMatrix().GetTranslation();
}

const db::Skill* Arms::GetSkill(int index) const {
    return index < 0 ? 0 : mSkills[index];
}

int Arms::IsEffectActive(const CharaTask* chara) const {
    int result = 0;
    if (mEffect != 0) {
        db::wp::SP sp;
        sp.mCondition = mEffect->mCondition;
        sp.mArgument = mEffect->mArgument;
        if (CheckSPCharaCondition(sp, chara)) {
            result = 1;
        }
    } else {
        result = 1;
    }
    return result;
}

void Arms::PlayEfp() {
    if (mEfp && !mEfpPlaying && atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        // The key is only compared; here it is the model, although the declaration says atn::Task.
        atn::eff::nbEffGroup(&mModel, 0);
        atn::EffectManager::instance_->PlayEfp(*mEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mEfpPlaying = 1;
    }
}

void Arms::StopEfp(unsigned int stop) {
    if (mEfpPlaying && atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        atn::EffectManager::instance_->GroupClear(&mModel, 0, stop);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mEfpPlaying = 0;
        if (GameTask::instance_ != 0 && GameTask::instance_->mReplayBuffer != 0) {
            GameTask::instance_->mReplayBuffer->RemoveEffects(*mEfp);
        }
    }
}

int Arms::CheckSPHit(int index, int kind, const atn::Vector3& position, unsigned int flags, const CharaTask* attacker,
                     const CharaTask* target, const db::Skill* skill) const {
    if (mParam == 0) {
        return 0;
    }
    if (index < 0 || 2 <= index) {
        return 0;
    }
    if (target != 0 && (target->IsBoss() == 1 || (target->mStatus.mImmuneCondition & CharaStatus::COND_POISON))) {
        if (mParam->mSPs[index].mType == db::wp::SP_TYPE_DEATH) {
            return 0;
        }
    }
    return CheckSPHitCondition(mParam->mSPs[index], kind, position, flags, attacker, target, skill) != 0;
}

int Arms::CheckSPChara(int index, const CharaTask* chara) const {
    if (mParam == 0) {
        return 0;
    }
    if (index < 0 || 2 <= index) {
        return 0;
    }
    return CheckSPCharaCondition(mParam->mSPs[index], chara) != 0;
}

int CheckSPHitCondition(const db::wp::SP& sp, int kind, const atn::Vector3& position, unsigned int flags,
                        const CharaTask* attacker, const CharaTask* target, const db::Skill* skill) {
    if (attacker == 0 || target == 0) {
        return 0;
    }
    bool isThrust = BattleTask::Order() != 0 ? BattleTask::Order()->IsThrustSkill(skill) : false;
    int mode = attacker->GetCtrlMode();
    int subMode = attacker->GetCtrlModeSub();
    switch (sp.mCondition) {
    case db::wp::SP_COND_ATTACK:
        if ((attacker->HasSwordArms() && (kind == 0 || isThrust)) ||
            (attacker->HasCrossbow() && (kind == 1 || kind == 2))) {
            return 1;
        }
        if (mode == CharaTask::CONTROL_MODE_PROGRAM &&
            (subMode == CharaTask::CTRL_SUB_WALL_SLASH ||
             (subMode >= CharaTask::CTRL_SUB_THRUST && subMode <= CharaTask::CTRL_SUB_THRUST_FOR_GHOUL))) {
            return 1;
        }
        if (skill != 0 && skill->mId == db::SKILL_ID_VERTICAL_SLICE_ARENA_3) {
            return 1;
        }
        break;
    case db::wp::SP_COND_MAGIC:
        if (!attacker->HasCrossbow() && kind == 2 &&
            !(mode == CharaTask::CONTROL_MODE_PROGRAM &&
              ((subMode >= CharaTask::CTRL_SUB_THRUST && subMode <= CharaTask::CTRL_SUB_THRUST_FOR_GHOUL) ||
               subMode == CharaTask::CTRL_SUB_WALL_SLASH)) &&
            !(skill != 0 && skill->mId == db::SKILL_ID_VERTICAL_SLICE_ARENA_3)) {
            return 1;
        }
        break;
    case db::wp::SP_COND_VS_ATTRIBUTE:
        if (sp.mArgument > 0 && sp.mArgument == target->GetParam()->mAttribute) {
            return 1;
        }
        break;
    case db::wp::SP_COND_VS_CLASS: {
        db::wp::SP magic;
        db::wp::SP gatheringBurst;
        magic.mCondition = db::wp::SP_COND_MAGIC;
        gatheringBurst.mCondition = db::wp::SP_COND_GATHERINGBURST;
        if (CheckSPHitCondition(magic, kind, position, flags, attacker, target, skill)) {
            break;
        }
        if (CheckSPHitCondition(gatheringBurst, kind, position, flags, attacker, target, skill)) {
            break;
        }
        if (sp.mArgument > 0 && sp.mArgument == target->GetParam()->mJob) {
            return 1;
        }
        if ((sp.mArgument == CharaParam::JOB_MAGIC && target->GetParam()->mJob == CharaParam::JOB_HEAL) ||
            (sp.mArgument == CharaParam::JOB_HEAL && target->GetParam()->mJob == CharaParam::JOB_MAGIC)) {
            return 1;
        }
        break;
    }
    case db::wp::SP_COND_VS_RACE: {
        db::wp::SP magic;
        db::wp::SP gatheringBurst;
        magic.mCondition = db::wp::SP_COND_MAGIC;
        gatheringBurst.mCondition = db::wp::SP_COND_GATHERINGBURST;
        if (CheckSPHitCondition(magic, kind, position, flags, attacker, target, skill)) {
            break;
        }
        if (CheckSPHitCondition(gatheringBurst, kind, position, flags, attacker, target, skill)) {
            break;
        }
        if (sp.mArgument > 0) {
            if (sp.mArgument == target->GetParam()->mRace) {
                return 1;
            }
            if (sp.mArgument == CharaParam::RACE_BEAST && target->GetParam()->mRace == CharaParam::RACE_MONSTROUS) {
                return 1;
            }
        }
        break;
    }
    case db::wp::SP_COND_VS_ACTION:
        switch (sp.mArgument) {
        case db::wp::SP::ACTION_CHANT:
            if (target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                target->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHANT) {
                return 1;
            }
            break;
        case db::wp::SP::ACTION_GUARD:
            if (target->GetGuard()) {
                return 1;
            }
            break;
        }
        break;
    case db::wp::SP_COND_COMBO:
        if (target->mComboCount > 0) {
            const CharaTask* previous = target->mComboAttacker;
            if (previous != attacker) {
                if (sp.mArgument == 0) {
                    return 1;
                }
                if (previous != 0 && previous->HasSwordArms() &&
                    sp.mArgument == previous->GetMainArms()->GetParam()->mNumber - 300) {
                    return 1;
                }
            }
        }
        break;
    case db::wp::SP_COND_SLASH:
        if (mode == CharaTask::CONTROL_MODE_PROGRAM &&
            (subMode == CharaTask::CTRL_SUB_DASH_ATTACK || subMode == CharaTask::CTRL_SUB_JUMP_ATTACK)) {
            return 1;
        }
        break;
    case db::wp::SP_COND_GUARD_COUNTER:
        if (mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_GUARD_COUNTER) {
            return 1;
        }
        break;
    case db::wp::SP_COND_VS_MALE:
        if (target->GetParam()->mSex == 1) {
            return 1;
        }
        break;
    case db::wp::SP_COND_VS_BAD_CONDITION:
        switch (sp.mArgument) {
        case db::wp::SP::BAD_CONDITION_POISON:
            if (target->mStatus.CheckCondition(CharaStatus::COND_POISON)) {
                return 1;
            }
            break;
        case db::wp::SP::BAD_CONDITION_STONE:
            if (target->mStatus.CheckCondition(CharaStatus::COND_STONE)) {
                return 1;
            }
            break;
        }
        break;
    case db::wp::SP_COND_BACKATTACK:
        if ((flags & AttackInfo::FLAG_BACK) == AttackInfo::FLAG_BACK) {
            return 1;
        }
        break;
    case db::wp::SP_COND_HEADSHOOT:
        if ((flags & AttackInfo::FLAG_HEAD_SHOT) == AttackInfo::FLAG_HEAD_SHOT) {
            return 1;
        }
        break;
    case db::wp::SP_COND_CRITICAL:
        return 1;
    case db::wp::SP_COND_MODEL:
        if (sp.mArgument == target->GetIdNameNumber()) {
            return 1;
        }
        break;
    case db::wp::SP_COND_WALLSLASH:
        if (mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_WALL_SLASH) {
            return 1;
        }
        break;
    case db::wp::SP_COND_GATHERINGBURST:
        if (skill != 0 &&
            ((skill->mId >= db::SKILL_ID_GATHERING_CHAIN_SHOT_1 && skill->mId <= db::SKILL_ID_GATHERING_CHAIN_SHOT_3) ||
             (skill->mId >= db::SKILL_ID_RED_GATHERING_CHAIN_SHOT_1 &&
              skill->mId <= db::SKILL_ID_RED_GATHERING_CHAIN_SHOT_3))) {
            return 1;
        }
        break;
    case db::wp::SP_COND_WIND:
        if (mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_CHARGE_ATTACK &&
            attacker->GetModel()->GetMotionNo(0) == MOTION_ID::CH_ATS02) {
            return 1;
        }
        break;
    case db::wp::SP_COND_AT_DEFEAT:
        return 1;
    }
    return 0;
}

int CheckSPCharaCondition(const db::wp::SP& sp, const CharaTask* chara) {
    if (chara == 0) {
        return 0;
    }
    switch (sp.mCondition) {
    case db::wp::SP_COND_ANY:
        return 1;
    case db::wp::SP_COND_GUARD:
        if (chara->GetGuard()) {
            return 1;
        }
        break;
    case db::wp::SP_COND_TMAX:
        if (chara->mStatus.mTension >= 1.0f || chara->mStatus.HasTensionTime()) {
            return 1;
        }
        break;
    case db::wp::SP_COND_SLASH:
        if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_DASH_ATTACK) {
            return 1;
        }
        break;
    case db::wp::SP_COND_GUARD_COUNTER:
        if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_GUARD_COUNTER) {
            return 1;
        }
        break;
    case db::wp::SP_COND_CON_HATE:
        if (chara->GetAttractHate()) {
            return 1;
        }
        break;
    case db::wp::SP_COND_WALLSLASH:
        if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_SLASH) {
            return 1;
        }
        break;
    case db::wp::SP_COND_ANYBATTLE:
        if (GameTask::instance_ == 0 || GameTask::instance_->IsBattle()) {
            return 1;
        }
        break;
    case db::wp::SP_COND_BARRIER:
        for (unsigned int i = 0; i < chara->mBufferedSkills.size(); i++) {
            const CharaTask::BufferedSkill& buffered = chara->mBufferedSkills[i];
            const db::SkillBase* skill = buffered.mSkill;
            if (buffered.mSourceSkill != 0) {
                skill = buffered.mSourceSkill;
            }
            if (skill != 0 && skill->mStatusChange.mRates[1] >= 50) {
                return 1;
            }
        }
        break;
    }
    return 0;
}

const db::wp::SP* Arms::FindSP(int condition, int argument, int type, int value) const {
    const db::wp::SP* result = 0;
    if (condition >= 0) {
        result = 0;
        bool found = false;
        for (int i = 0; i < 2; i++) {
            const db::wp::SP* sp = &mParam->mSPs[i];
            if (sp->mCondition == condition && (argument < 0 || sp->mArgument == argument)) {
                result = sp;
                found = true;
                break;
            }
        }
        if (!found) {
            return 0;
        }
    }
    if (type >= 0) {
        result = 0;
        bool found = false;
        for (int i = 0; i < 2; i++) {
            const db::wp::SP* sp = &mParam->mSPs[i];
            if (sp->mType == type && (value < 0 || sp->mValue == value)) {
                result = sp;
                found = true;
                break;
            }
        }
        if (!found) {
            return 0;
        }
    }
    return result;
}

void Arms::VFunc04(const atn::Vector3& a, const atn::Vector3& b, int c, int skillId) {}
