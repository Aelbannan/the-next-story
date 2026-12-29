#include "gmk/OnOff.h"
#include "Config.h"
#include "GimmickManager.h"
#include "MapPartsBase.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsLocatorSet.h"
#include "MapPartsModel.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

#include <string.h>

namespace gmk {

OnOff* OnOff::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) OnOff(parent, id, no);
    }
    return 0;
}

OnOff* OnOff::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        OnOff* gimmick =
            new (MEMORY_TAG_12, "", "", 0) OnOff(parent, point->mGimmickId + point->mIntParams[0], point->mNo);
        if (gimmick != 0) {
            gimmick->SetPosition(point->mPosition);
            gimmick->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
            gimmick->SetScale(atn::Vector3(1.0f, 1.0f, 1.0f));
            gimmick->mPoint = point;
        }
        return gimmick;
    }
    return 0;
}

OnOff::OnOff(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 32),
      mHasModel(0),
      mColliObject(),
      mHasColliObject(0),
      mColliBox(),
      mHasColliBox(0),
      mColliSphere(),
      mHasColliSphere(0),
      mEff(),
      mEfp(),
      mMap(0),
      mIsOn(0),
      mMotion(0),
      mColliBoxOffset(0.0f, 0.0f, 0.0f),
      mColliBoxRotation(0.0f, 0.0f, 0.0f),
      mColliBoxHalfSize(0.0f, 0.0f, 0.0f),
      mColliSphereOffset(0.0f, 0.0f, 0.0f),
      mColliSphereRadius(0.0f),
      mInit(1),
      mOnOffFlags(0),
      mPoint(0) {
    mState = 0;
}

OnOff::~OnOff() {}

bool OnOff::Query() {
    if (CheckCommonState() == 0) {
        if (mHasModel != 0) {
            ApplyLightMap(&mModel);
        }
        if (mMap != 0) {
            for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
                switch (part->GetType()) {
                case MapPartsBase::TYPE_MODEL: {
                    MapPartsModel* modelPart = static_cast<MapPartsModel*>(part);
                    atn::Model& model = modelPart->GetModel();
                    atn::Matrix3x4 mtx = model.GetMatrix();
                    mtx.PreMultiply(atn::EulerMatrix(mRotation));
                    mtx.SetTranslation(mtx.GetTranslation() + mPosition);
                    model.SetMatrix(mtx);
                    model.CalcMatrixStack(0);
                    break;
                }
                case MapPartsBase::TYPE_LOCATOR_SET: {
                    MapPartsLocatorSet* locSet = static_cast<MapPartsLocatorSet*>(part);
                    for (int i = 0; i < locSet->GetBuildingNum(); i++) {
                        MapLocatorInstance* building = locSet->GetBuildings()[i];
                        atn::Matrix3x4 mtx = building->mInstance.mMtx;
                        mtx.PreMultiply(atn::EulerMatrix(mRotation));
                        mtx.SetTranslation(mtx.GetTranslation() + mPosition);
                        building->mInstance.SetMatrix(mtx);
                    }
                    break;
                }
                case MapPartsBase::TYPE_GIMMICK_LOC: {
                    MapPartsGimmickLoc* gimmickLoc = static_cast<MapPartsGimmickLoc*>(part);
                    gimmickLoc->MoveEffects(mPosition, mRotation);
                    for (GimmickCommon* gmk = GimmickManager::instance_->GetHead(); gmk != 0; gmk = gmk->GetNext()) {
                        if (gmk->GetParent() == gimmickLoc) {
                            gmk->SetPosition(gmk->GetPosition() + mPosition);
                            gmk->SetRotation(gmk->GetRotation() + mRotation);
                        }
                    }
                    break;
                }
                }
            }
        }
        return true;
    }
    return false;
}

void OnOff::Start() {
    ClearCommands();
    if (mHasModel != 0) {
        Update(mModel, 1);
    }
    UpdateCollision();

    ScriptParam param(mInit);
    if (mLocData != 0) {
        param.mState = 2;
    }
    ScriptTrigger(&param);
}

void OnOff::Execute() {
    if (mPoint != 0 && mPoint->mEnable == 0) {
        if ((mColliBox.GetFlags() & atn::ColliBase::FLAG_ACTIVE) == atn::ColliBase::FLAG_ACTIVE) {
            mColliBox.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        if ((mColliSphere.GetFlags() & atn::ColliBase::FLAG_ACTIVE) == atn::ColliBase::FLAG_ACTIVE) {
            mColliSphere.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        if ((mColliObject.GetFlags() & atn::ColliBase::FLAG_ACTIVE) == atn::ColliBase::FLAG_ACTIVE) {
            mColliObject.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        return;
    }

    if (mState == 0) {
        ScriptParam param(mInit);
        ScriptTrigger(&param);
    }
    if (mIsOn != 0 || (mOnOffFlags & FLAG_FORCE_MOTION_ENABLE) == FLAG_FORCE_MOTION_ENABLE) {
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
    }
    if (mHasModel != 0) {
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
    }
    UpdateCollision();

    if ((mState == 1 && mIsOn != 0) || (mState == 2 && mIsOn == 0)) {
        ScriptParam param(mState);
        ScriptTrigger(&param);
    }

    if (mIsOn != 0) {
        mMatrix = atn::constant::MTX34_IDENTITY;
        atn::Matrix3x4 rot = atn::EulerMatrix(mRotation);
        mMatrix.PreMultiply(atn::ScaleMatrix(mScale));
        mMatrix.PreMultiply(rot);
        mMatrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    }
}

void OnOff::UpdateCollision() {
    if (mHasColliBox != 0) {
        atn::Matrix3x4 mtx = mMatrix;
        atn::Vector3 pos = mtx.GetTranslation();
        mtx.ClearTranslation();
        pos += mColliBoxOffset * mtx;
        mtx.PreMultiply(atn::EulerMatrix(mColliBoxRotation));
        mtx.SetTranslation(pos.x, pos.y, pos.z);
        atn::Box colliBox;
        colliBox.mMatrix = mtx;
        colliBox.mHalfSize = mColliBoxHalfSize;
        mColliBox.SetShape(colliBox);
    }
    if (mHasColliSphere != 0) {
        // BUG: mColliSphereOffset is read from the file, but never added.
        mColliSphere.Set(mMatrix.GetTranslation(), mColliSphereRadius);
    }
    if (mHasColliObject != 0) {
        if (mHasModel != 0) {
            mColliObject.SetMatrix(mModel.GetMatrix());
        } else {
            mColliObject.SetMatrix(mMatrix);
        }
    }
}

void OnOff::Draw() {
    if (mPoint != 0 && mPoint->mEnable == 0) {
        return;
    }
    if (Config::instance_->mDrawMap != 0) {
        if (mHasModel != 0) {
            if (mIsOn != 0 || (mOnOffFlags & FLAG_FORCE_MODEL_ENABLE) == FLAG_FORCE_MODEL_ENABLE) {
                if (GetCurrentModel() != 0) {
                    DrawModel(GetCurrentModel());
                }
            }
        }
    }
    if (Config::instance_->mDrawCollision != 0) {
        if (mHasColliBox == 0 && mHasColliSphere == 0 && mHasColliObject == 0) {
            atn::DrawHelper::instance_->DrawLineSphere(mPosition, 3.0f, 0.0f, 0xFFFFFF00);
        }
    }
}

bool OnOff::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    if (mColliObject.IsLoading()) {
        return true;
    }
    if (mEff.IsLoading()) {
        return true;
    }
    if (mEfp.IsLoading()) {
        return true;
    }
    if (mMap != 0 && !mMap->IsQueriedTask()) {
        return true;
    }
    return false;
}

void OnOff::ParseFile() {
    char name[256];
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
                mHasModel = 1;
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                strcpy(name, csv.GetNextCell());
                float distance = atn::atof(csv.GetNextCell());
                mModel.AddLod(name, 0, distance);
            } else if (strcmp(token, "MOTION") == 0) {
                strcpy(name, csv.GetNextCell());
                mMotion = db::GetMotionIdFromMotionName(csv.GetNextCell());
                mModel.LoadMotion(mMotion, name);
            }
            if (strcmp(token, "COLLI_OBJECT") == 0) {
                mColliObject.LoadRequest(csv.GetNextCell());
                mHasColliObject = 1;
            } else if (strcmp(token, "COLLI_BOX") == 0) {
                mColliBoxOffset.x = atn::atof(csv.GetNextCell());
                mColliBoxOffset.y = atn::atof(csv.GetNextCell());
                mColliBoxOffset.z = atn::atof(csv.GetNextCell());
                mColliBoxRotation.x = atn::atof(csv.GetNextCell());
                mColliBoxRotation.y = atn::atof(csv.GetNextCell());
                mColliBoxRotation.z = atn::atof(csv.GetNextCell());
                mColliBoxHalfSize.x = atn::atof(csv.GetNextCell());
                mColliBoxHalfSize.y = atn::atof(csv.GetNextCell());
                mColliBoxHalfSize.z = atn::atof(csv.GetNextCell());
                mHasColliBox = 1;
            } else if (strcmp(token, "COLLI_SPHERE") == 0) {
                mColliSphereOffset.x = atn::atof(csv.GetNextCell());
                mColliSphereOffset.y = atn::atof(csv.GetNextCell());
                mColliSphereOffset.z = atn::atof(csv.GetNextCell());
                mColliSphereRadius = atn::atof(csv.GetNextCell());
                mHasColliSphere = 1;
            } else if (strcmp(token, "EFF") == 0) {
                mEff.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP") == 0) {
                mEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "MAP") == 0) {
                mMap = MapTask::SetTask(this, csv.GetNextCell());
                if (mMap != 0) {
                    mMap->mIsRenderLocked = 1;
                }
            } else if (strcmp(token, "INIT") == 0) {
                strcpy(name, csv.GetNextCell());
                mInit = strcmp(name, "ON") == 0 ? STATE_ON : STATE_OFF;
            } else if (strcmp(token, "FLAG") == 0) {
                ReadFlags(&csv);
            }
        }
    } while (csv.NextLine());
}

void OnOff::ReadFlags(atn::CsvTab* csv) {
    char* token = csv->GetNextCell();
    while (token != 0 && strcmp("", token) != 0) {
        if (strcmp(token, "FORCE_MODEL_ENABLE") == 0) {
            mOnOffFlags |= FLAG_FORCE_MODEL_ENABLE;
        } else if (strcmp(token, "NO_MOTION_LOOP") == 0) {
            mOnOffFlags |= FLAG_NO_MOTION_LOOP;
        } else if (strcmp(token, "EFF_CLEAR_IMMEDIATE") == 0) {
            mOnOffFlags |= FLAG_EFF_CLEAR_IMMEDIATE;
        } else if (strcmp(token, "EFF_NO_OFFSET") == 0) {
            mOnOffFlags |= FLAG_EFF_NO_OFFSET;
        } else if (strcmp(token, "EFF_PARENT_PLAYER") == 0) {
            mOnOffFlags |= FLAG_EFF_PARENT_PLAYER;
        } else if (strcmp(token, "ONOFF_REVERSE_COLLI") == 0) {
            mOnOffFlags |= FLAG_ONOFF_REVERSE_COLLI;
        } else if (strcmp(token, "EFF_REFLECT") == 0) {
            mOnOffFlags |= FLAG_EFF_REFLECT;
        } else if (strcmp(token, "FORCE_MOTION_ENABLE") == 0) {
            mOnOffFlags |= FLAG_FORCE_MOTION_ENABLE;
        } else if (strcmp(token, "FORCE_EFF_ENABLE") == 0) {
            mOnOffFlags |= FLAG_FORCE_EFF_ENABLE;
        } else if (strcmp(token, "MOTION_RESET") == 0) {
            mOnOffFlags |= FLAG_MOTION_RESET;
        }
        token = csv->GetNextCell();
    }
}

int OnOff::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case 2:
        SetOn(1);
        break;
    case 1:
        SetOn(0);
        break;
    case 3:
        SetOn(0);
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEx(&mEff, &mPosition, &mRotation, 1.0f);
        break;
    }
    return mState;
}

void OnOff::SetOn(int on) {
    mIsOn = on;
    mState = on != 0 ? STATE_ON : STATE_OFF;
    if (mHasModel != 0) {
        if (mIsOn != 0 || (mOnOffFlags & FLAG_FORCE_MOTION_ENABLE) == FLAG_FORCE_MOTION_ENABLE) {
            if (mModel.GetMotionNum() > 0) {
                int loop = (mOnOffFlags & FLAG_NO_MOTION_LOOP) != FLAG_NO_MOTION_LOOP ? 1 : 0;
                int force = (loop == 0 || (mOnOffFlags & FLAG_MOTION_RESET) == FLAG_MOTION_RESET) ? 1 : 0;
                float blend = force != 0 ? 1.0f : 0.0f;
                mModel.SetMotion(0, mMotion, blend, loop, force, 0.1f, 1);
            }
        }
    }
    int colliOn = mIsOn;
    if ((mOnOffFlags & FLAG_ONOFF_REVERSE_COLLI) == FLAG_ONOFF_REVERSE_COLLI) {
        colliOn = colliOn == 0;
    } else if ((mOnOffFlags & FLAG_FORCE_MODEL_ENABLE) == FLAG_FORCE_MODEL_ENABLE) {
        colliOn = 1;
    }
    if (mHasColliObject != 0) {
        if (colliOn != 0) {
            mColliObject.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mColliObject.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
    if (mHasColliBox != 0) {
        if (colliOn != 0) {
            mColliBox.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mColliBox.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
    if (mHasColliSphere != 0) {
        if (colliOn != 0) {
            mColliSphere.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mColliSphere.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
    if (mMap != 0) {
        if (mIsOn != 0) {
            mMap->MeltTask();
        } else {
            mMap->FreezeTask();
        }
        for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
            if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                if (mIsOn != 0) {
                    static_cast<MapPartsGimmickLoc*>(part)->Start();
                } else {
                    static_cast<MapPartsGimmickLoc*>(part)->Stop();
                }
            }
        }
    }
    atn::EffectManager::instance_->GroupClear(this, 0, (mOnOffFlags & FLAG_EFF_CLEAR_IMMEDIATE) == 0);
    if (mIsOn != 0 || (mOnOffFlags & FLAG_FORCE_EFF_ENABLE) == FLAG_FORCE_EFF_ENABLE) {
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        if (mId == 5049) {
            atn::EffectManager::instance_->SetKind(7);
        }
        atn::EffectManager::GetInstance()->PlayEx(&mEff, -1, 5, &mMatrix, 0, 0, 1.0f, 0, 0, -1, 1);

        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if ((mOnOffFlags & FLAG_EFF_PARENT_PLAYER) == FLAG_EFF_PARENT_PLAYER && player != 0) {
            atn::EffectManager::instance_->PlayEfp(mEfp, player->GetModel(), 1.0f);
        } else if (GetCurrentModel() != 0) {
            atn::EffectManager::instance_->PlayEfp(mEfp, GetCurrentModel(), 1.0f);
        } else {
            atn::Vector3 pos(0.0f, 0.0f, 0.0f);
            atn::Vector3 rot(0.0f, 0.0f, 0.0f);
            if ((mOnOffFlags & FLAG_EFF_NO_OFFSET) != FLAG_EFF_NO_OFFSET) {
                pos = mPosition;
                rot = mRotation;
            }
            atn::EffectManager::instance_->PlayEfp(mEfp, pos, rot, mScale.x);
        }
        if ((mOnOffFlags & FLAG_EFF_REFLECT) == FLAG_EFF_REFLECT) {
            atn::EffectManager::instance_->GroupSetFlag(this, 0, atn::eff::NB_EMIT::FLAG_REFLECT);
        }
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }
}

atn::Model* OnOff::GetCurrentModel() {
    if (mHasModel != 0) {
        return &mModel;
    }
    return 0;
}

bool OnOff::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    return false;
}

void OnOff::Operate(CharaTask* chara) {}

void OnOff::SetScene(atn::Scene* scene) {
    mModel.SetScene(scene);
}

}  // namespace gmk
