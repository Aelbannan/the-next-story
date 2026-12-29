#include "gmk/MotionObject.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "CharaTask.h"
#include "Config.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/MathConstant.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "chr/ControlBreakOpen.h"
#include "db/MapTable.h"
#include "db/Skill.h"

namespace gmk {

MotionObject* MotionObject::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MotionObject(parent, id, no);
    }
    return 0;
}

MotionObject::MotionObject(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no), mPrevState(0), mStateFrame(0), mIsStateEnd(0), mInitState(-1) {
    mState = 0;
    memset(mHasModel, 0, sizeof(mHasModel));
    memset(mMovePlayer, 0, sizeof(mMovePlayer));
}

MotionObject::~MotionObject() {}

bool MotionObject::Query() {
    if (CheckCommonState() == 0) {
        for (int i = 0; i < 8; i++) {
            if (mHasModel[i] != 0) {
                ApplyLightMap(&mModels[i]);
                if (!mBoundCenterNode.empty() && mModels[i].mBoundNodeNo < 0) {
                    mModels[i].SetBoundNodes(mModels[i].GetNodeNoByName(mBoundCenterNode.c_str(), 0), -1);
                }
            }
        }
        return true;
    }
    return false;
}

void MotionObject::Start() {
    ScriptParam param;
    if (mLocData > 0) {
        param.mState = mLocData;
    } else {
        param.mState = mInitState >= 0 ? mInitState : mLocData;
    }
    ScriptTrigger(&param);
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateCollision();
}

void MotionObject::Execute() {
    if (mIsStateEnd != 0) {
        mIsStateEnd = 0;
        ScriptParam param(mStateSetting[mState].mNextState);
        ScriptTrigger(&param);
    }
    atn::Model* model = GetCurrentModel();
    MotionParam& motion = mMotion[mState];
    ColliParam& colli = mCollisions[mState];
    EfpParam& efp = mEfp[mState];
    StateSetting& setting = mStateSetting[mState];
    if (mState != mPrevState) {
        EfpParam& prevEfp = mEfp[mPrevState];
        ColliParam& prevColli = mCollisions[mPrevState];
        if (mHasModel[mState] != 0) {
            mModels[mState].SetMotion(0, motion.mMotionNo, motion.mBlend, motion.mLoop, motion.mForce, 0.1f, 1);
            mModels[mState].SetMotionFrame(0, motion.mStartFrame);
        } else {
            mMotionCommand.Stop(0);
        }
        if (prevColli.mObject != 0) {
            prevColli.mObject->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        if (colli.mObject != 0) {
            colli.mObject->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        atn::EffectManager::instance_->GroupClear(this, 0, (prevEfp.mFlags & EfpParam::FLAG_EFF_CLEAR_IMMEDIATE) == 0);
        if (efp.mEfp.mCore != 0) {
            if (efp.mEfp.GetEndFrame() <= 0) {
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            }
            atn::eff::nbEffGroup(this, 0);
            if (mHasModel[mState] != 0) {
                atn::EffectManager::instance_->PlayEfp(efp.mEfp, &mModels[mState], 1.0f);
            } else {
                atn::EffectManager::instance_->PlayEfp(efp.mEfp, mPosition, mRotation, mScale.x);
            }
            if ((efp.mFlags & EfpParam::FLAG_EFF_REFLECT) == EfpParam::FLAG_EFF_REFLECT) {
                atn::EffectManager::instance_->GroupSetFlag(this, 0, atn::eff::NB_EMIT::FLAG_REFLECT);
            }
            if (efp.mEfp.GetEndFrame() <= 0) {
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        }
        if (prevColli.mColli != 0) {
            prevColli.mColli->mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        if (colli.mColli != 0) {
            colli.mColli->mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        mPrevState = mState;
        mStateFrame = 0;
    }
    if (GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateCollision();
    UpdateAnime();
    if (model != 0 && setting.mNextState >= 0 && colli.mColli == 0) {
        if (setting.mChangeFrame > 0) {
            if (model->GetMotionEndFrame(0) >= setting.mChangeFrame) {
                if (model->GetMotionFrame(0) >= setting.mChangeFrame) {
                    mIsStateEnd = 1;
                }
            } else if (mStateFrame >= setting.mChangeFrame) {
                mIsStateEnd = 1;
            }
        } else if (model->GetMotionEndFrame(0) > 0.0f && model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            mIsStateEnd = 1;
        }
    }
    if (model != 0 && PlayerManager::instance_ != 0 && colli.mObject != 0 && mMovePlayer[mState] != 0 &&
        model->GetMotionFrame(0) < model->GetMotionEndFrame(0)) {
        atn::Segment line;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            atn::Vector3 pos = player->GetPosition();
            line.mStart = pos;
            line.mEnd = pos;
            line.mStart.y += 10.0f;
            line.mEnd.y -= 10.0f;
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, line.mStart, line.mEnd,
                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0 &&
                entry.mOwner == colli.mObject) {
                player->SetPosition(entry.mContact);
                player->CalcBaseMatrix();
                player->GetModel()->CalcMatrixStack(0);
                player->UpdateEquipModels(0.0f);
            }
        }
    }
    mStateFrame++;
}

atn::Model* MotionObject::GetCurrentModel() {
    if (mHasModel[mState] != 0) {
        return &mModels[mState];
    }
    return 0;
}

void MotionObject::UpdateCollision() {
    atn::Model* model = GetCurrentModel();
    ColliParam& colli = mCollisions[mState];
    if (model != 0 && colli.mObject != 0) {
        if (colli.mNodeMatrix != 0) {
            colli.mObject->SetMatrix(*colli.mNodeMatrix);
        } else {
            colli.mObject->SetMatrix(model->GetMatrix());
        }
    }
    ColliParam::TargetColli* target = colli.mColli;
    if (target != 0) {
        atn::Vector3 pos =
            model != 0 ? model->GetMatrix().GetTranslation() : atn::constant::MTX34_IDENTITY.GetTranslation();
        atn::Sphere sphere;
        sphere.mCenter = pos + target->mBase.mCenter.GetTransformed(atn::RotMatrixY(mRotation.y));
        sphere.mRadius = target->mBase.mRadius;
        target->mColli.SetShape(sphere);
    }
}

void MotionObject::UpdateAnime() {
    atn::Model* model = GetCurrentModel();
    if (model == 0) {
        return;
    }
    for (unsigned int i = 0; i < mMatAlpha[mState].size(); i++) {
        MaterialAlphaRow& item = mMatAlpha[mState][i];
        item.Update(model);
    }
    for (unsigned int i = 0; i < mNodeVis[mState].size(); i++) {
        NodeVisibleRow& item = mNodeVis[mState][i];
        item.Update(model);
    }
}

void MotionObject::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool MotionObject::IsLoadingResource() {
    for (int i = 0; i < 8; i++) {
        if (mModels[i].IsLoading()) {
            return true;
        }
        if (mCollisions[i].mObject != 0 && mCollisions[i].mObject->IsLoading()) {
            return true;
        }
        if (mEfp[i].mEfp.IsLoading()) {
            return true;
        }
    }
    return false;
}

void MotionObject::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int state = 0;
    int alphaNum = 0;
    int visibleNum = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL") == 0) {
            if (alphaNum != 0) {
                mMatAlpha[state].Create(alphaNum, MEMORY_TAG_1, "");
                alphaNum = 0;
            }
            if (visibleNum != 0) {
                mNodeVis[state].Create(visibleNum, MEMORY_TAG_1, "");
                visibleNum = 0;
            }
            state++;
            mModels[state].LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModels[state], &csv);
            mHasModel[state] = 1;
        } else if (strcmp(token, "MODEL_LOD") == 0) {
            strcpy(name, csv.GetNextCell());
            mModels[state].AddLod(name, 0, atn::atof(csv.GetNextCell()));
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            mMotion[state].mMotionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
            mModels[state].LoadMotion(mMotion[state].mMotionNo, name);
            mMotion[state].mBlend = atn::atof(csv.GetNextCell());
            mMotion[state].mLoop = atoi(csv.GetNextCell()) == 1;
            mMotion[state].mForce = atoi(csv.GetNextCell()) == 1;
            mMotion[state].mStartFrame = atn::atof(csv.GetNextCell());
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            ColliParam& colli = mCollisions[state];
            colli.mObject = new (MEMORY_TAG_12, "", "", 0) atn::ColliObject;
            colli.mObject->LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "TARGET_COLLI") == 0) {
            ColliParam& row = mCollisions[state];
            ColliParam::TargetColli* colli = new (MEMORY_TAG_12, "", "", 0) ColliParam::TargetColli;
            row.mColli = colli;
            colli->mBase.mCenter.x = atn::atof(csv.GetNextCell());
            colli->mBase.mCenter.y = atn::atof(csv.GetNextCell());
            colli->mBase.mCenter.z = atn::atof(csv.GetNextCell());
            colli->mBase.mRadius = atn::atof(csv.GetNextCell());
            colli->mColli.SetShape(colli->mBase);
            unsigned int attribute = atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliAttribute::FLAG_PASS_SIGHT |
                                     atn::ColliAttribute::FLAG_PASS_PLAYER | atn::ColliAttribute::FLAG_PASS_FRIEND |
                                     atn::ColliAttribute::FLAG_PASS_ENEMY | atn::ColliAttribute::FLAG_PASS_NPC |
                                     atn::ColliAttribute::FLAG_PASS_CIRCLE;
            if (mId == 28120) {
                attribute |= 6;
            }
            colli->mColli.SetAttributeFlags(attribute);
            colli->mColli.SetFlags(atn::ColliBase::FLAG_GIMMICK);
            colli->mColli.SetOwner(this);
        } else if (strcmp(token, "EFP") == 0) {
            EfpParam& efp = mEfp[state];
            efp.mEfp.LoadRequest(csv.GetNextCell());
            for (const char* opt = csv.GetNextCell(); opt[0] != 0; opt = csv.GetNextCell()) {
                if (strcmp(opt, "EFF_CLEAR_IMMEDIATE") == 0) {
                    efp.mFlags |= EfpParam::FLAG_EFF_CLEAR_IMMEDIATE;
                }
                if (strcmp(opt, "EFF_REFLECT") == 0) {
                    efp.mFlags |= EfpParam::FLAG_EFF_REFLECT;
                }
            }
        } else if (strcmp(token, "PLAYER_ACTION") == 0) {
            mPlayerAction[state].mIsValid = 1;
            mPlayerAction[state].mUnk04 = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mUnk08 = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mUnk0C = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mUnk10 = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mOffset.x = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mOffset.y = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mOffset.z = atn::atof(csv.GetNextCell());
            mPlayerAction[state].mRotationY = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            mHelpAction = GameUI::IconInfo::ICON_TALK;
            mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_NONE;
        } else if (strcmp(token, "MATALPHA") == 0) {
            alphaNum++;
        } else if (strcmp(token, "NODEVIS") == 0) {
            visibleNum++;
        } else if (strcmp(token, "INIT_STATE") == 0) {
            mInitState = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
    if (alphaNum != 0) {
        mMatAlpha[state].Create(alphaNum, MEMORY_TAG_1, "");
    }
    if (visibleNum != 0) {
        mNodeVis[state].Create(visibleNum, MEMORY_TAG_1, "");
    }
}

void MotionObject::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int state = 0;
    int alphaIdx = 0;
    int visibleIdx = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL") == 0) {
            state++;
            alphaIdx = 0;
            visibleIdx = 0;
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            csv.GetNextCell();
            mCollisions[state].mNodeMatrix = mModels[state].GetNodeMatrix(csv.GetNextCell());
            mMovePlayer[state] = atoi(csv.GetNextCell());
        } else if (strcmp(token, "STATE_SETTING") == 0) {
            int stateNo = atoi(csv.GetNextCell());
            mStateSetting[stateNo].mNextState = atoi(csv.GetNextCell());
            mStateSetting[stateNo].mChangeFrame = atoi(csv.GetNextCell());
        } else if (strcmp(token, "BOUND_CENTER_NODE") == 0) {
            mBoundCenterNode = csv.GetNextCell();
        } else if (strcmp(token, "MATALPHA") == 0) {
            mMatAlpha[state][alphaIdx].ReadRow(&csv, &mModels[state]);
            alphaIdx++;
        } else if (strcmp(token, "NODEVIS") == 0) {
            mNodeVis[state][visibleIdx].ReadRow(&csv, &mModels[state]);
            visibleIdx++;
        }
    } while (csv.NextLine());
}

int MotionObject::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < 0 || mState > 7) {
        mState = 0;
    }
    return mState;
}

int MotionObject::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    if (mCollisions[mState].mColli == 0) {
        return 0;
    }
    if (mId == 28120) {
        CharaTask* attacker = param->mAttacker;
        if (attacker == 0 || !attacker->IsPlayer()) {
            return 0;
        }
        if (param->mSkill == 0) {
            return 0;
        }
        if (param->mSkill->mId != db::SKILL_ID_VERTICAL_SLICE && param->mSkill->mId != db::SKILL_ID_CANNONBALL) {
            return 0;
        }
    }
    if (mStateSetting[mState].mNextState >= 0) {
        ScriptParam scriptParam(mStateSetting[mState].mNextState);
        ScriptTrigger(&scriptParam);
    }
    return 0;
}

void MotionObject::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
    atn::Model* model = GetCurrentModel();
    if (model != 0 && !model->IsMotionLoop(0) && model->mMotionSets[0].mMotion != 0) {
        model->SetMotionFrame(0, model->GetMotionEndFrame(0));
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
    }
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

bool MotionObject::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    return false;
}

void MotionObject::Operate(CharaTask* chara) {
    if (mPlayerAction[mState].mIsValid != 0) {
        atn::Vector3 pos = mPlayerAction[mState].mOffset;
        pos.Transform(mModels[mState].GetMatrix());
        atn::Vector3 rot = mRotation;
        rot.y = atn::NormalizeAngle(rot.y + mPlayerAction[mState].mRotationY);
        chara->SetPosition(pos);
        chara->SetRotation(rot);
        chara->SetProgramControl(new (MEMORY_TAG_1, "", "", 0) chr::ControlBreakOpen(chara, this));
    }
}

int MotionObject::IsDamageable() const {
    return mCollisions[mState].mColli != 0;
}

float MotionObject::GetRadius() const {
    if (IsDamageable()) {
        return mCollisions[mState].mColli->mColli.GetRadius();
    }
    return 0.0f;
}

atn::Vector3 MotionObject::GetCenterPosition() const {
    return IsDamageable() ? mCollisions[mState].mColli->mColli.GetCenter() : mPosition;
}

const atn::ColliBase* MotionObject::GetDamageColli() const {
    if (IsDamageable()) {
        return &mCollisions[mState].mColli->mColli;
    }
    return 0;
}

}  // namespace gmk
