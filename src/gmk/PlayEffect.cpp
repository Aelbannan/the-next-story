#include "gmk/PlayEffect.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/SE.h"

#include <string.h>



namespace gmk {

PlayEffect* PlayEffect::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) PlayEffect(parent, id, no);
    }
    return 0;
}

PlayEffect::~PlayEffect() {
    mSound.Stop(0, 0);
    if (mModel != 0) {
        delete mModel;
    }
}

bool PlayEffect::Query() {
    return !CheckCommonState();
}

void PlayEffect::Execute() {
    if (mState == 0) {
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        mSound.Stop(10, 0);
        mIsOn = 0;
        Start();
    }

    if (mModel != 0) {
        Update(*mModel, 1);
    }
    switch (mState) {
    case 1:
        if (mIsOn != 0) {
            UpdateEffect(1);
        }
        break;
    case 2:
    case 3:
        if (mIsOn == 0) {
            UpdateEffect(0);
        }
        break;
    default:
        break;
    }
}

void PlayEffect::Draw() {
    if (Config::instance_->mDrawGimmickName != 0) {
        DrawName();
    }
}

bool PlayEffect::IsLoadingResource() {
    for (int i = 0; i < 2; i++) {
        if (mItems[i].mEff.IsLoading() || mItems[i].mEfp.IsLoading()) {
            return true;
        }
    }
    if (mModel != 0) {
        if (mModel->IsLoading()) {
            return true;
        }
    }
    return false;
}

void PlayEffect::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char* token;

    do {
        token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel = new (MEMORY_TAG_12, "", "", 0) atn::Model(8, 0x20);
                mModel->LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(mModel, &csv);
            } else if (strcmp(token, "EFF") == 0) {
                for (int i = 0; i < 2; i++) {
                    if (strlen(csv.GetNextCell()) != 0) {
                        mItems[i].mEff.LoadRequest(csv.mCell);
                    }
                }
            } else if (strcmp(token, "EFP") == 0) {
                for (int i = 0; i < 2; i++) {
                    if (strlen(csv.GetNextCell()) != 0) {
                        mItems[i].mEfp.LoadRequest(csv.mCell);
                    }
                }
            } else if (strcmp(token, "SE") == 0) {
                for (int i = 0; i < 2; i++) {
                    mItems[i].mName = csv.GetNextCell();
                }
            } else if (strcmp(token, "FLAG") == 0) {
                token = csv.GetNextCell();
                while (token[0] != 0) {
                    if (strcmp(token, "EFF_REFLECT") == 0) {
                        mEffectFlags |= FLAG_EFF_REFLECT;
                    }
                    token = csv.GetNextCell();
                }
            } else if (strcmp(token, "INIT") == 0) {
                mInitState = (strcmp(csv.GetNextCell(), "ON") == 0) ? 3 : 1;
            }
        }
    } while (csv.NextLine());
}

void PlayEffect::Start() {
    ClearCommands();
    ScriptParam param;
    param.mState = (mLocData == 0) ? mInitState : 3;
    ScriptTrigger(&param);
}

int PlayEffect::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    int state = param->mState;
    mState = state;
    return state;
}

void PlayEffect::UpdateEffect(int mode) {
    atn::EffectManager::instance_->GroupClear(this, 0, 1);
    mSound.Stop(10, 0);
    PlayEffectElem* elem = &mItems[mode];
    if (mode == 0) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
    }
    atn::eff::nbEffGroup(this, 0);
    if (elem->mEff.mData != 0) {
        if (mModel != 0) {
            atn::EffectManager::instance_->PlayEx(&elem->mEff, -1, 4, mModel, 0, 0, 1.0f, 0, 0, -1, 1);
        } else {
            atn::EffectManager::instance_->PlayEx(&elem->mEff, -1, 0, 0, &mPosition, &mRotation, 1.0f, 0, 0, -1, 1);
        }
    }
    if (mModel != 0) {
        atn::EffectManager::instance_->PlayEfp(elem->mEfp, mModel, 1.0f);
    } else {
        atn::EffectManager::instance_->PlayEfp(elem->mEfp, mPosition, mRotation, 1.0f);
    }
    if ((mEffectFlags & FLAG_EFF_REFLECT) == FLAG_EFF_REFLECT) {
        atn::EffectManager::instance_->GroupSetFlag(this, 0, atn::eff::NB_EMIT::FLAG_REFLECT);
    }
    if (mode == 0) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }
    atn::SoundHandle sound = atn::SE::Play(elem->mName.c_str(), mPosition, 1.0f, 0, -1);
    if (mode == 0) {
        mSound = sound;
    }
    mIsOn = (mode == 0);
}

void PlayEffect::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

} // namespace gmk
