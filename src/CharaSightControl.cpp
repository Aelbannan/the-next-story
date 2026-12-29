#include "CharaSightControl.h"

#include "CharaTask.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/ModelBase.h"
#include "atn/NodeChunk.h"

#include <string.h>

// 0x8012980C
CharaSightControl::CharaSightControl()
    : mOwner(0),
      mType(TYPE_NONE),
      mTargetMtx(0),
      mOffset(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mMaxAngle(0.62831855f, 0.7853982f, 0.0f),
      mNeckNodeNo(0),
      mIsHeadTurned(0),
      mIsEyeTurned(0),
      mTurnNodeNum(1),
      mSpeed(0.3f),
      mEyeType(EYE_TYPE_NONE),
      mEyeTargetMtx(0),
      mEyeOffset(0.0f, 0.0f, 0.0f),
      mEyeSpeed(0.3f) {
    mHeadRate = 0.0f;
    mNeckRate = 0.0f;
    mSpine1Rate = 0.0f;
    mSpineRate = 0.0f;
    for (int i = 0; i < 2; i++) {
        mEyeRotations[i].Set(0.0f, 0.0f, 0.0f);
    }
}

// 0x801298AC
CharaSightControl::~CharaSightControl() {}

// 0x801298EC
void CharaSightControl::Init(CharaTask* owner) {
    mOwner = owner;
    mNeckNodeNo = owner->GetModel()->GetNodeNoByName("neck", 0);
}

// 0x80129930
void CharaSightControl::SetTargetPosition(const atn::Vector3& position, float speed) {
    mOffset = position;
    mType = TYPE_POSITION;
    mSpeed = speed;
}

// 0x80129954
void CharaSightControl::SetTargetRotation(const atn::Vector3& rotation, float speed) {
    mOffset = rotation;
    mType = TYPE_ROTATION;
    mSpeed = speed;
}

// 0x80129978
void CharaSightControl::SetTargetNode(atn::ModelBase* model, const char* node, const atn::Vector3& offset,
                                      float speed) {
    if (node != 0) {
        mTargetMtx = model->GetNodeMatrix(node);
        mOffset = offset;
        mType = TYPE_NODE;
        mSpeed = speed;
    } else {
        mTargetMtx = &model->GetMatrix();
        mOffset = offset;
        mType = TYPE_NODE;
        mSpeed = speed;
    }
}

// 0x80129A48
void CharaSightControl::ClearTarget(float speed) {
    mTargetMtx = 0;
    mOffset.Set(0.0f, 0.0f, 0.0f);
    mType = TYPE_NONE;
    mSpeed = speed;
}

// 0x80129A6C
void CharaSightControl::Update() {
    atn::Vector3 targetRot(0.0f, 0.0f, 0.0f);
    atn::Vector3 maxAngle(mMaxAngle);

    mHeadRate = 0.0f;
    mNeckRate = 0.0f;
    mSpine1Rate = 0.0f;
    mSpineRate = 0.0f;  // stays 0: TurnNode never turns "spine"

    switch (mTurnNodeNum) {
        case 0:
            mHeadRate = 1.0f;
            break;
        case 1:
            mHeadRate = 0.5f;
            mNeckRate = 0.5f;
            break;
        case 2:
            mHeadRate = 0.4f;
            mNeckRate = 0.4f;
            mSpine1Rate = 0.2f;
            maxAngle *= 1.5f;
            break;
        case 3:
            mHeadRate = 0.35f;
            mNeckRate = 0.35f;
            mSpine1Rate = 0.1f;
            maxAngle *= 2.0f;
            break;
    }

    if (mType == TYPE_ROTATION) {
        targetRot = mOffset;
        if (atn::Fabs(targetRot.y) > mMaxAngle.y) {
            targetRot.y = targetRot.y > 0.0f ? mMaxAngle.y : -mMaxAngle.y;
        }
        if (atn::Fabs(targetRot.x) > mMaxAngle.x) {
            targetRot.x = targetRot.x > 0.0f ? mMaxAngle.x : -mMaxAngle.x;
        }
    } else if (mType != TYPE_NONE) {
        atn::Vector3 targetPos(mOffset);
        if (mType == TYPE_NODE && mTargetMtx != 0) {
            targetPos += mTargetMtx->GetTranslation();
        }
        atn::Vector3 dir;
        if (mNeckNodeNo < 0) {
            targetRot = mOwner->GetRotation();
        } else {
            dir = targetPos - mOwner->GetModel()->GetNodeMatrix(mNeckNodeNo)->GetTranslation();
            if (dir.IsZero()) {
                targetRot = mOwner->GetRotation();
            } else {
                dir.Normalize();
                targetRot = atn::GetRotationFromDirection(dir);
            }
        }
        targetRot.Apply(atn::NormalizeAngle);
        targetRot.y -= mOwner->GetRotation().y;
        targetRot.Apply(atn::NormalizeAngle);
        targetRot *= 0.7f;
        if (targetRot.x > 0.0f) {
            targetRot.x *= 0.8f;
        }
        if (atn::Fabs(targetRot.y) > maxAngle.y) {
            targetRot.y = targetRot.y > 0.0f ? maxAngle.y : -maxAngle.y;
        }
        if (atn::Fabs(targetRot.x) > maxAngle.x) {
            targetRot.x = targetRot.x > 0.0f ? maxAngle.x : -maxAngle.x;
        }
    }

    mRotation = atn::Lerp(mRotation, targetRot, mSpeed);
    mIsHeadTurned = 0;
    if (mType == TYPE_ROTATION) {
        mIsHeadTurned = 1;
    } else if (atn::Fabs(mRotation.x) > 0.001f || atn::Fabs(mRotation.y) > 0.001f) {
        mIsHeadTurned = 1;
    }

    atn::Vector3 eyeMax(atn::math::DegreeToRadian(10.0f), atn::math::DegreeToRadian(25.0f), 0.0f);
    atn::Vector3 eyeMin(atn::math::DegreeToRadian(-15.0f), atn::math::DegreeToRadian(-25.0f), 0.0f);
    atn::Vector3 eyeTargetRot[2];
    if (mEyeType == EYE_TYPE_ROTATION) {
        eyeTargetRot[0] = mEyeOffset;
        eyeTargetRot[1] = mEyeOffset;
    } else if (mEyeType != EYE_TYPE_NONE) {
        atn::Vector3 eyeTargetPos(mEyeOffset);
        if (mEyeType == EYE_TYPE_MATRIX && mEyeTargetMtx != 0) {
            eyeTargetPos += mEyeTargetMtx->GetTranslation();
        }
        int eyeNodeNo[2];
        eyeNodeNo[0] = mOwner->GetModel()->GetNodeNoByName("eye_L", 0);
        eyeNodeNo[1] = mOwner->GetModel()->GetNodeNoByName("eye_R", 0);
        for (int i = 0; i < 2; i++) {
            atn::Vector3 dir;
            if (eyeNodeNo[i] < 0) {
                eyeTargetRot[i] = mOwner->GetRotation();
            } else {
                dir = eyeTargetPos - mOwner->GetModel()->GetNodeMatrix(eyeNodeNo[i])->GetTranslation();
                if (dir.IsZero()) {
                    eyeTargetRot[i] = mOwner->GetRotation();
                } else {
                    dir.Normalize();
                    eyeTargetRot[i] = atn::GetRotationFromDirection(dir);
                }
            }
            eyeTargetRot[i].Apply(atn::NormalizeAngle);
            atn::Vector3 headDir(0.0f, 0.0f, 10.0f);
            headDir.Transform(atn::GetRotationMatrix(*mOwner->GetModel()->GetNodeMatrix("head")));
            atn::Vector3 headRot = atn::GetRotationFromDirection(headDir);
            headRot.Apply(atn::NormalizeAngle);
            eyeTargetRot[i].y -= headRot.y;
            eyeTargetRot[i].Apply(atn::NormalizeAngle);
            eyeTargetRot[i] *= 0.9f;
            eyeTargetRot[i].y = MIN(eyeMax.y, MAX(eyeMin.y, eyeTargetRot[i].y));
            eyeTargetRot[i].x = MIN(eyeMax.x, MAX(eyeMin.x, eyeTargetRot[i].x));
        }
    } else {
        eyeTargetRot[0].Set(0.0f, 0.0f, 0.0f);
        eyeTargetRot[1].Set(0.0f, 0.0f, 0.0f);
    }

    mIsEyeTurned = 0;
    for (int i = 0; i < 2; i++) {
        mEyeRotations[i] = atn::Lerp(mEyeRotations[i], eyeTargetRot[i], mEyeSpeed);
        if (mEyeType == EYE_TYPE_ROTATION) {
            mIsEyeTurned = 1;
        } else if (atn::Fabs(mEyeRotations[i].x) > 0.001f || atn::Fabs(mEyeRotations[i].y) > 0.001f) {
            mIsEyeTurned = 1;
        }
    }
}

// 0x8012A288
int CharaSightControl::TurnNode(atn::Matrix3x4* matrix, const atn::NodeChunk& node) {
    if (mIsHeadTurned != 0) {
        if (strcmp(node.mName, "head") == 0) {
            atn::Matrix3x4 m(*matrix);
            m.RotateY(-mRotation.x * mHeadRate);
            if (mType == TYPE_ROTATION) {
                m.RotateZ(mRotation.z * mHeadRate);
            }
            *matrix = m;
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrixY(mRotation.y * mHeadRate));
            matrix->SetTranslation(translation);
            return 1;
        } else if (mTurnNodeNum >= 1 && strcmp(node.mName, "neck") == 0) {
            atn::Matrix3x4 m(*matrix);
            m.RotateY(-mRotation.x * mNeckRate);
            if (mType == TYPE_ROTATION) {
                m.RotateZ(mRotation.z * mNeckRate);
            }
            *matrix = m;
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrixY(mRotation.y * mNeckRate));
            matrix->SetTranslation(translation);
            return 1;
        } else if (mTurnNodeNum >= 2 && strcmp(node.mName, "spine1") == 0) {
            atn::Matrix3x4 m(*matrix);
            m.RotateY(-mRotation.x * mSpine1Rate);
            *matrix = m;
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrixY(mRotation.y * mSpine1Rate));
            matrix->SetTranslation(translation);
            return 1;
        } else if (mTurnNodeNum >= 3 && strcmp(node.mName, "spine") == 0) {
            atn::Matrix3x4 m(*matrix);
            m.RotateY(-mRotation.x * mSpineRate);
            *matrix = m;
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrixY(mRotation.y * mSpineRate));
            matrix->SetTranslation(translation);
            return 1;
        }
    }
    if (mIsEyeTurned != 0) {
        if (strcmp(node.mName, "eye_L") == 0) {
            atn::Matrix3x4 m(*matrix);
            m.RotateX(mEyeRotations[0].x);
            // BUG: this tests the type of the head and not mEyeType, here and for the other eye.
            if (mType == TYPE_ROTATION) {
                m.RotateZ(mEyeRotations[0].z);
            }
            m.RotateY(mEyeRotations[0].y);
            *matrix = m;
            return 1;
        } else if (strcmp(node.mName, "eye_R") == 0) {
            atn::Matrix3x4 m(*matrix);
            m.RotateX(mEyeRotations[1].x);
            if (mType == TYPE_ROTATION) {
                m.RotateZ(mEyeRotations[1].z);
            }
            m.RotateY(mEyeRotations[1].y);
            *matrix = m;
            return 1;
        }
    }
    return 0;
}

// 0x8012ABD0
void CharaSightControl::SetEyeRotation(const atn::Vector3& rotation, float speed) {
    mEyeOffset = rotation;
    mEyeType = EYE_TYPE_ROTATION;
    mSpeed = speed;  // BUG: mEyeSpeed is meant.
}

// 0x8012ABF4
void CharaSightControl::SetEyeTargetPoint(const atn::Vector3& position, float speed) {
    mEyeOffset = position;
    mEyeType = EYE_TYPE_POSITION;
    mEyeSpeed = speed;
}

// 0x8012AC18
void CharaSightControl::SetEyeNode(const atn::Matrix3x4* matrix, const atn::Vector3& offset, float speed) {
    mEyeTargetMtx = matrix;
    mEyeOffset = offset;
    mEyeType = EYE_TYPE_MATRIX;
    mEyeSpeed = speed;
}

// 0x8012AC40
void CharaSightControl::ClearEyeTarget(float speed) {
    mEyeTargetMtx = 0;
    mEyeOffset.Set(0.0f, 0.0f, 0.0f);
    mEyeType = EYE_TYPE_NONE;
    mEyeSpeed = speed;
}

// 0x8012AC64
void CharaSightControl::OnChangeMindows(void* listener, void* value) {
    CharaSightControl* self = (CharaSightControl*)listener;
    float speed = self->mSpeed;
    float eyeSpeed = self->mEyeSpeed;
    self->mSpeed = 1.0f;
    self->mEyeSpeed = 1.0f;
    self->Update();
    self->mOwner->GetModel()->CalcMatrixStack(0);
    self->mSpeed = speed;
    self->mEyeSpeed = eyeSpeed;
}

// 0x8012AD20
void CharaSightControl::SetMindows(atn::MindowsFolder* folder) {
    atn::MindowsFolder* sightFolder = folder->AddFolder("Sight");
    sightFolder->AddInt("type", &mType, 0, 3, 1, OnChangeMindows, this);
    sightFolder->AddVector3("offset", &mOffset, -100000.0f, 100000.0f, 1.0f, OnChangeMindows, this);
    sightFolder->AddFloat("speed", &mSpeed, 0.0f, 1.0f, 0.1f, 0, 0);
    sightFolder->AddInt("eyeType", &mEyeType, 0, 3, 1, OnChangeMindows, this);
    sightFolder->AddVector3("eyeOffset", &mEyeOffset, -100000.0f, 100000.0f, 1.0f, OnChangeMindows,
                            this);
    sightFolder->AddFloat("eyeSpeed", &mEyeSpeed, 0.0f, 1.0f, 0.1f, 0, 0);
}
