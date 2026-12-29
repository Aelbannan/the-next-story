#include "gmk/HealPoint.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "SkillEffect.h"
#include "SkillEffectManager.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/StringUtil.h"

#include <boost/bind.hpp>
#include <stdlib.h>
#include <string.h>

namespace gmk {

HealPoint* HealPoint::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) HealPoint(parent, id, no);
    }
    return 0;
}

HealPoint* HealPoint::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) HealPoint(parent, point);
    }
    return 0;
}

HealPoint::~HealPoint() {}

bool HealPoint::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        return true;
    }
    return false;
}

void HealPoint::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
    mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    mRestartTimer = 0;
    ScriptParam param(STATE_ON);
    if (mLocData == 1) {
        param.mState = STATE_OFF;
    }
    ScriptTrigger(&param);
}

void HealPoint::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mRestartTimer > 0) {
        mRestartTimer--;
    }
    if (mState == STATE_ON && mSkillEffect == 0 && mRestartTimer <= 0) {
        StartSkillEffect();
    }
    if (mState == STATE_OFF && mSkillEffect != 0) {
        StopSkillEffect();
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
}

void HealPoint::Draw() {
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

bool HealPoint::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    if (mColli.IsLoading()) {
        return true;
    }
    return mEfp.IsLoading() != 0;
}

void HealPoint::ParseFile() {
    char name[256];
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                strcpy(name, csv.GetNextCell());
                float distance = atn::atof(csv.GetNextCell());
                mModel.AddLod(name, 0, distance);
            } else if (strcmp(token, "COLLI_OBJECT") == 0) {
                mColli.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP") == 0) {
                mEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "PARAM") == 0) {
                mSkill = db::GetSkill(atoi(csv.GetNextCell()));
            }
        }
    } while (csv.NextLine());
}

int HealPoint::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_OFF:
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        StopSkillEffect();
        break;
    case STATE_ON:
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        StartSkillEffect();
        break;
    }
    mState = param->mState;
    return mState;
}

bool HealPoint::IsActive() {
    return mState == STATE_ON && !IsFreezeTask();
}

inline void HealPoint::StartSkillEffect() {
    if (IsActive() && mSkillEffect == 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0 && mSkill != 0 && SkillEffectManager::instance_ != 0) {
            mSkillEffect = SkillEffectManager::instance_->Play(
                mSkill, player, player, mPosition, mRotation, 1.0f,
                boost::bind(&HealPoint::OnEndSkillEffect, this, _1));
        }
    }
}

inline void HealPoint::StopSkillEffect() {
    mRestartTimer = 0;
    if (mSkillEffect != 0) {
        mSkillEffect->Finish();
    }
}

void HealPoint::OnEndSkillEffect(SkillEffect*) {
    mSkillEffect = 0;
    mRestartTimer = 5;
}

atn::Model* HealPoint::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
