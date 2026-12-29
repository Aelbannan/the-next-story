#include "gmk/AutomaticDoor.h"
#include "Config.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "MemoryTag.h"
#include "atn/Camera.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Frustum.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace gmk {

AutomaticDoor* AutomaticDoor::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) AutomaticDoor(parent, id, no);
    }
    return 0;
}

AutomaticDoor::AutomaticDoor(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 0x20),
      mCollisionBeforeFrame(0.0f),
      mCollisionAfterFrame(0.0f),
      mHasCollisionBefore(0),
      mHasCollisionAfter(0),
      mMotionActive(0),
      mKnobOffset(0),
      mHasReflectPlane(0),
      mReflectPlaneNode(-1),
      mColliImediate(0),
      mIsColliImediate(0),
      mHasProjectEffect(0) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            mStateParams[i].mMotionIds[j] = -1;
        }
    }
}

AutomaticDoor::~AutomaticDoor() {
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
    }
}

bool AutomaticDoor::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        if (mProjectEffect.IsValid()) {
            mModel.CreateTextureProjectEffect();
        }
        if (!mBoundCenterNode.empty() && mModel.mBoundNodeNo < 0) {
            mModel.SetBoundNodes(mModel.GetNodeNoByName(mBoundCenterNode.c_str(), 0), -1);
        }
        return true;
    }
    return false;
}

void AutomaticDoor::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
    mCollisionAfter.SetMatrix(mModel.GetMatrix());
    mColli.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionBefore);
    mCollisionAfter.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    if (mLocData == 0) {
        mState = STATE_CLOSED;
        ScriptParam param(STATE_CLOSED);
        ScriptTrigger(&param);
    } else if (mLocData == 1) {
        mState = STATE_OPEN;
        ScriptParam param(STATE_OPEN);
        ScriptTrigger(&param);
    } else if (mLocData == 2) {
        mState = STATE_HALF_OPEN;
        ScriptParam param(STATE_HALF_OPEN);
        ScriptTrigger(&param);
    }
}

void AutomaticDoor::Execute() {
    if (mState == STATE_INIT) {
        Start();
    } else if (mState == STATE_OPEN_REQUEST) {
        if (mStateParams[0].mMotionIds[1] >= 0) {
            ScriptParam param(STATE_OPEN);
            mState = STATE_CLOSED;
            ScriptTrigger(&param);
        } else if (mStateParams[2].mMotionIds[1] >= 0) {
            ScriptParam param(STATE_OPEN);
            mState = STATE_HALF_OPEN;
            ScriptTrigger(&param);
        }
    } else if (mState == STATE_OPEN) {
        if (mModel.TestAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER) &&
            mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
        }
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
    mCollisionAfter.SetMatrix(mModel.GetMatrix());
    if (mMotionActive != 0 && GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    UpdateProjectEffect();
    if (mIsColliImediate != 0) {
        if (mState == STATE_CLOSED) {
            mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
            mCollisionAfter.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mIsOpen = 0;
        } else {
            mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mCollisionAfter.SetFlags(atn::ColliBase::FLAG_ACTIVE);
            mIsOpen = 1;
        }
    } else if (mState == STATE_CLOSED) {
        if (mModel.GetMotionSpeed(0) > 0.0f) {
            if (mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0) - mCollisionBeforeFrame) {
                mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            } else {
                mColli.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionBefore);
                mIsOpen = 0;
            }
            if (mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0) - mCollisionAfterFrame) {
                mCollisionAfter.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionAfter);
            } else {
                mCollisionAfter.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            }
        } else {
            if (mModel.GetMotionFrame(0) < mCollisionBeforeFrame) {
                mColli.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionBefore);
                mIsOpen = 0;
            } else {
                mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            }
            if (mModel.GetMotionFrame(0) < mCollisionAfterFrame) {
                mCollisionAfter.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            } else {
                mCollisionAfter.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionAfter);
            }
        }
    } else if (mState == STATE_OPEN) {
        if (mModel.GetMotionFrame(0) < mCollisionBeforeFrame) {
            mColli.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionBefore);
        } else {
            mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mIsOpen = 1;
        }
        if (mModel.GetMotionFrame(0) < mCollisionAfterFrame) {
            mCollisionAfter.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mCollisionAfter.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionAfter);
        }
    }
    if (mHasReflectPlane != 0 && mReflectPlaneNode != -1) {
        atn::Scene* scene = atn::RenderManager::Order()->FindScene(mModel.GetBoundSphere());
        if (scene != 0) {
            static int sEnableReflect = 1;  // 0x8087DF50, name descriptive: switch of the reflection, always 1
            if (sEnableReflect != 0) {
                atn::Plane2 plane;
                plane.mNormal = mReflectPlaneNormal;
                plane.mDistance = mReflectPlaneDistance;
                const atn::Matrix3x4* nodeMtx = mModel.GetNodeMatrix(mReflectPlaneNode);
                atn::Matrix3x4 invTrans = atn::GetInverse(*nodeMtx);
                invTrans.Transpose();
                if (!(atn::Abs(plane.mNormal.GetSquareLength()) < FLT_EPSILON)) {
                    plane.mNormal.Normalize();
                }
                plane.mNormal.Transform(invTrans);
                if (!(atn::Abs(plane.mNormal.GetSquareLength()) < FLT_EPSILON)) {
                    plane.mNormal.Normalize();
                }
                atn::Vector3 trans = nodeMtx->GetTranslation();
                plane.mDistance = -plane.mNormal.Dot(trans);
                scene->SetReflect(1);
                scene->SetReflectPlane(plane);
            }
        }
    }
}

void AutomaticDoor::UpdateProjectEffect() {
    if (mHasProjectEffect == 0 || GameTask::instance_ == 0 || GameUI::instance_ == 0) {
        return;
    }
    atn::Camera camera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_ORTHO);
    GameCamera& gameCam = GameTask::Order()->GetCamera();
    if (GameUI::Order()->mIsRotateRingShown != 0 &&
        (gameCam.GetMode() == GameCamera::MODE_CROUCH || gameCam.GetMode() == GameCamera::MODE_SHOOT)) {
        float left = -1.0f;
        float right = 1.0f;
        float bottom = -1.0f;
        float top = 1.0f;
        atn::Vector3 camDir = atn::RenderManager::Order()->GetCamera().GetDirection();
        atn::Vector3 pos = mPosition;
        atn::Vector3 dir(0.0f, 0.0f, 1.0f);
        dir.Transform(atn::RotMatrixY(mRotation.y));
        pos += dir * 11.5f;
        float dot = -dir.Dot(camDir);
        if (dot < 0.2f) {
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
            return;
        }
        atn::Vector3 camPos = atn::RenderManager::Order()->GetCamera().GetPosition();
        float length = dir.x * (pos.x - camPos.x) + dir.y * (pos.y - camPos.y) + dir.z * (pos.z - camPos.z);
        atn::Vector3 hitPos = camPos - camDir * (length / dot);
        atn::Vector3 screenPos = hitPos;
        screenPos = atn::RenderManager::Order()->GetScreenPosition(screenPos);
        atn::Vector3 upperScreenPos = hitPos + atn::Vector3(0.0f, 1.0f, 0.0f);
        upperScreenPos = atn::RenderManager::Order()->GetScreenPosition(upperScreenPos);
        if (screenPos.z < 0.0f || 1.0f < screenPos.z || upperScreenPos.z < 0.0f || 1.0f < upperScreenPos.z) {
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
            return;
        }
        float diff = atn::Abs(upperScreenPos.y - screenPos.y);
        float scale = 0.00001f;
        if (diff > 0.0f) {
            scale = GameUI::Order()->GetRotateRingSize() / diff;
        }
        left *= scale;
        right *= scale;
        bottom *= scale;
        top *= scale;
        camera.SetUpVector(gameCam.mDrawCamera.GetUpVector());
        camera.SetPosition(gameCam.mDrawCamera.GetPosition());
        camera.SetTarget(gameCam.mDrawCamera.GetTarget());
        camera.SetTop(top);
        camera.SetBottom(bottom);
        camera.SetLeft(left);
        camera.SetRight(right);
        camera.CalcMatrix();
        atn::TextureProjectEffect proj;
        proj.mCamera = camera;
        proj.mTexture = &mProjectEffect;
        proj.mFlags = atn::TextureProjectEffect::FLAG_REPLACE_COLOR | atn::TextureProjectEffect::FLAG_ALPHA_TEST;
        mModel.SetTextureProjectEffect(proj);
    } else {
        mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
    }
}

void AutomaticDoor::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool AutomaticDoor::IsLoadingResource() {
    if (mModel.IsLoading() != 0) {
        return true;
    }
    if (mColli.IsLoading() != 0 || mCollisionAfter.IsLoading() != 0) {
        return true;
    }
    if (mProjectEffect.IsLoading() != 0) {
        return true;
    }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            if (mStateParams[i].mEfps[j].IsLoading() != 0) {
                return true;
            }
        }
    }
    return false;
}

void AutomaticDoor::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(cell, "MOTION") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            int motionId = db::GetMotionIdFromMotionName(csv.GetNextCell());
            mModel.LoadMotion(motionId, name);
        } else if (strcmp(cell, "COLLISION_BEFORE") == 0) {
            mCollisionBeforeFrame = atn::atof(csv.GetNextCell());
            mColli.LoadRequest(csv.GetNextCell());
            mHasCollisionBefore = 1;
        } else if (strcmp(cell, "COLLISION_AFTER") == 0) {
            mCollisionAfterFrame = atn::atof(csv.GetNextCell());
            mCollisionAfter.LoadRequest(csv.GetNextCell());
            mHasCollisionAfter = 1;
        } else if (strncmp(cell, "PARAM_CLOSE", strlen("PARAM_CLOSE")) == 0) {
            cell += strlen("PARAM_CLOSE");
            if (strcmp(cell, "_MOTION") == 0) {
                for (int i = 0; i < 3; i++) {
                    mStateParams[0].mMotionIds[i] = db::GetMotionIdFromMotionName(csv.GetNextCell());
                }
            } else if (strcmp(cell, "_EFF") == 0) {
                for (int i = 0; i < 3; i++) {
                    if (strlen(csv.GetNextCell()) != 0) {
                        mStateParams[0].mEfps[i].LoadRequest(csv.GetCurrentCell());
                    }
                }
            }
        } else if (strncmp(cell, "PARAM_OPENHALF", strlen("PARAM_OPENHALF")) == 0) {
            cell += strlen("PARAM_OPENHALF");
            if (strcmp(cell, "_MOTION") == 0) {
                for (int i = 0; i < 3; i++) {
                    mStateParams[2].mMotionIds[i] = db::GetMotionIdFromMotionName(csv.GetNextCell());
                }
            } else if (strcmp(cell, "_EFF") == 0) {
                for (int i = 0; i < 3; i++) {
                    if (strlen(csv.GetNextCell()) != 0) {
                        mStateParams[2].mEfps[i].LoadRequest(csv.GetCurrentCell());
                    }
                }
            }
        } else if (strncmp(cell, "PARAM_OPEN", strlen("PARAM_OPEN")) == 0) {
            cell += strlen("PARAM_OPEN");
            if (strcmp(cell, "_MOTION") == 0) {
                for (int i = 0; i < 3; i++) {
                    mStateParams[1].mMotionIds[i] = db::GetMotionIdFromMotionName(csv.GetNextCell());
                }
            } else if (strcmp(cell, "_EFF") == 0) {
                for (int i = 0; i < 3; i++) {
                    if (strlen(csv.GetNextCell()) != 0) {
                        mStateParams[1].mEfps[i].LoadRequest(csv.GetCurrentCell());
                    }
                }
            }
        } else if (strcmp(cell, "COLLI_IMEDIATE") == 0) {
            mColliImediate = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "PROJECT_EFFECT") == 0) {
            mProjectEffect.LoadRequest(csv.GetNextCell());
            mHasProjectEffect = 1;
        } else if (strcmp(cell, "BOUND_CENTER_NODE") == 0) {
            mBoundCenterNode = csv.GetNextCell();
        }
    } while (csv.NextLine());
}

void AutomaticDoor::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "REFLECT_PLANE") == 0) {
            mHasReflectPlane = 1;
            mReflectPlaneNormal.x = atn::atof(csv.GetNextCell());
            mReflectPlaneNormal.y = atn::atof(csv.GetNextCell());
            mReflectPlaneNormal.z = atn::atof(csv.GetNextCell());
            mReflectPlaneDistance = atn::atof(csv.GetNextCell());
            mReflectPlaneNode = mModel.GetNodeNoByName(csv.GetNextCell(), 0);
        } else if (strcmp(cell, "KNOB_OFFSET") == 0) {
            mKnobOffset = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

int AutomaticDoor::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_CLOSED:
        if (mState == STATE_CLOSED) {
            ChangeMotion(0, 0, 1, 1.0f, 0.0f);
        } else if (mState == STATE_HALF_OPEN) {
            ChangeMotion(2, 0, 0, 1.0f, 0.0f);
        } else {
            ChangeMotion(1, 0, 0, 1.0f, 0.0f);
        }
        break;
    case STATE_OPEN:
        mIsColliImediate = mColliImediate == param->mState;
        if (mState == STATE_OPEN) {
            ChangeMotion(1, 1, 1, 1.0f, 0.0f);
        } else if (mState == STATE_HALF_OPEN) {
            ChangeMotion(2, 1, 0, 1.0f, 0.0f);
        } else {
            ChangeMotion(0, 1, 0, 1.0f, 0.0f);
        }
        break;
    case STATE_HALF_OPEN:
        mIsColliImediate = mColliImediate == param->mState;
        if (mState == STATE_OPEN) {
            ChangeMotion(1, 2, 0, 1.0f, 0.0f);
        } else if (mState == STATE_HALF_OPEN) {
            ChangeMotion(2, 2, 1, 1.0f, 0.0f);
        } else {
            ChangeMotion(0, 2, 0, 1.0f, 0.0f);
        }
        break;
    }
    mState = param->mState;
    return mState;
}

void AutomaticDoor::ChangeMotion(int from, int to, int loop, float speed, float frame) {
    Param& param = mStateParams[from];
    if (param.mMotionIds[to] != -1) {
        mModel.SetMotion(0, param.mMotionIds[to], 0.0f, loop, 0, 0.1f, 1);
        mModel.SetMotionFrame(0, frame);
        mModel.SetMotionSpeed(0, speed);
        mMotionActive = 1;
    } else if (from == to) {
        switch (from) {
        case 0: {
            int motion = mStateParams[0].mMotionIds[2];
            if (motion == -1) {
                motion = mStateParams[0].mMotionIds[1];
            }
            if (motion != -1) {
                mModel.SetMotion(0, motion, 1.0f, 0, 0, 0.1f, 1);
                mModel.SetMotionFrame(0, 0.0f);
                mModel.SetMotionSpeed(0, 0.0f);
                if (GetCurrentModel() != 0) {
                    UpdateMotion(GetCurrentModel());
                }
                mMotionActive = 0;
            }
            mIsOpen = 0;
            break;
        }
        case 1: {
            int motion = mStateParams[0].mMotionIds[1];
            if (motion == -1) {
                motion = mStateParams[2].mMotionIds[1];
            }
            if (motion != -1) {
                mModel.SetMotion(0, motion, 1.0f, 0, 0, 0.1f, 1);
                mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
                mModel.SetMotionSpeed(0, 1.0f);
                if (GetCurrentModel() != 0) {
                    UpdateMotion(GetCurrentModel());
                }
                mMotionActive = 0;
            }
            mIsOpen = 1;
            break;
        }
        case 2: {
            int motion = mStateParams[0].mMotionIds[2];
            if (motion != -1) {
                mModel.SetMotion(0, motion, 1.0f, 0, 0, 0.1f, 1);
                mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
                mModel.SetMotionSpeed(0, 1.0f);
                if (GetCurrentModel() != 0) {
                    UpdateMotion(GetCurrentModel());
                }
                mMotionActive = 0;
            }
            mIsOpen = 0;
            break;
        }
        }
    } else if (from == 1 && to == 0) {
        int motion = mStateParams[0].mMotionIds[1];
        if (motion == -1) {
            motion = mStateParams[0].mMotionIds[2];
        }
        if (motion != -1) {
            mModel.SetMotion(0, motion, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
            mModel.SetMotionSpeed(0, -1.0f);
            mMotionActive = 1;
        }
    } else if (from == 2 && to == 0) {
        int motion = mStateParams[0].mMotionIds[2];
        if (motion != -1) {
            mModel.SetMotion(0, motion, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
            mModel.SetMotionSpeed(0, -1.0f);
            mMotionActive = 1;
        }
    } else if (from == 0 && to == 1) {
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        mModel.SetMotionSpeed(0, 1.0f);
        mMotionActive = 1;
    }

    if (to == 0 && from == to) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
    }
    atn::EffectManager::instance_->GroupClear(this, 1, 1);
    atn::eff::nbEffGroup(this, 1);
    atn::EffectManager::instance_->PlayEfp(param.mEfps[to], &mModel, 1.0f);
    if (to == 0 && from == to) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }
}

void AutomaticDoor::SetGimmickState(int state) {
    ScriptParam param;
    switch (state) {
    case 0:
    case 1:
    case 2:
        mState = STATE_CLOSED;
        param.mState = STATE_CLOSED;
        ScriptTrigger(&param);
        break;
    case 3:
        mState = STATE_OPEN;
        param.mState = STATE_OPEN;
        ScriptTrigger(&param);
        break;
    case 4:
        mState = STATE_HALF_OPEN;
        param.mState = STATE_HALF_OPEN;
        ScriptTrigger(&param);
        break;
    }
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

int AutomaticDoor::GetInfo(int kind) {
    switch (kind) {
    case 0:
        return mIsOpen;
    case 9:
        return mKnobOffset;
    }
    return 0;
}

void AutomaticDoor::SetScene(atn::Scene* scene) {
    mModel.SetScene(scene);
}

atn::Model* AutomaticDoor::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
