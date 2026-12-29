#include "atn/PBoneBasic.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/NodeMatrixParam.h"
#include "atn/PBoneOutForce.h"
#include "atn/StringUtil.h"
#include "atn/MathConstant.h"

// The game also computes the rotation of dir with the general helper and never reads it.
void CalcDirectionRotation(atn::Vector3& out, atn::Vector3& dir) {  // 0x800A73A4, name descriptive
    if (atn::Abs(dir.x) < FLT_EPSILON) {
        out.y = dir.z > 0.0f ? M_PI / 2 : -M_PI / 2;
        out.z = 0.0f;
    } else if (dir.x < 0.0f) {
        out.y = -atan2f(dir.z, -dir.x);
        atn::Vector3 v = dir * atn::RotMatrixY(out.y);
        atn::Vector3 rotation = atn::GetRotationFromDirection(dir);
        out.z = atan2f(v.y, v.x);
    } else {
        out.y = -atan2f(dir.z, dir.x);
        atn::Vector3 v = dir * atn::RotMatrixY(-out.y);
        atn::Vector3 rotation = atn::GetRotationFromDirection(dir);
        out.z = atan2f(v.y, v.x);
    }
    out.x = 0.0f;
}

namespace atn {

PBoneBasic::PBoneBasic()
    : mEnabled(1),
      mLastPosition(0.0f, 0.0f, 0.0f),
      mDirection(0.0f, 0.0f, 0.0f),
      mVelocity(0.0f, 0.0f, 0.0f),
      mForce(0.0f, 0.0f, 0.0f),
      mModel(0),
      mDebugDisp(0) {}

PBoneBasic::~PBoneBasic() {}

void PBoneBasic::ResetLength() {
    Vector3 pos0;
    Vector3 pos1;
    pos0 = mModel->GetNodeMatrix(mNodeNo)->GetTranslation();
    pos1 = mModel->GetNodeMatrix(mChildNodeNo)->GetTranslation();
    mLength = (pos1 - pos0).GetLength();
    mDirection = (pos1 - pos0).GetNormalize();
    ResetDirection();
}

void PBoneBasic::Update() {
    if (mEnabled == 0) {
        return;
    }
    Model* model = mModel;
    Matrix3x4* nodeMtx = model->GetNodeMatrix(mNodeNo);
    Matrix3x4* childMtx = model->GetNodeMatrix(mChildNodeNo);
    if (nodeMtx == 0 || childMtx == 0) {
        return;
    }
    if (mDirection.IsZero()) {
        ResetLength();
    }
    Vector3 pos = nodeMtx->GetTranslation();
    UpdateForce();
    mDirection += mVelocity;

    Matrix3x4 rotMtx = GetRotationMatrix(*nodeMtx);
    Matrix3x4 invRotMtx = GetInverse(rotMtx);

    Vector3 rot(0.0f, 0.0f, 0.0f);
    Vector3 localDir = mDirection.GetNormalize();
    localDir.Transform(invRotMtx);
    CalcDirectionRotation(rot, localDir);

    if (rot.y < mMinAngle.y) {
        rot.y = mMinAngle.y;
    }
    if (rot.y > mMaxAngle.y) {
        rot.y = mMaxAngle.y;
    }
    if (rot.z < mMinAngle.z) {
        rot.z = mMinAngle.z;
    }
    if (rot.z > mMaxAngle.z) {
        rot.z = mMaxAngle.z;
    }

    Vector3 axis(1.0f, 0.0f, 0.0f);  // not used, but the game stores it
    mDirection = Vector3(1.0f, 0.0f, 0.0f);
    mDirection.Transform(EulerMatrix(rot));
    mDirection.Transform(rotMtx);
    mDirection *= mLength;

    Matrix3x4 boneRot;
    boneRot.SetIdentity();
    boneRot.RotateY(rot.y);
    boneRot.RotateZ(rot.z);
    *nodeMtx = *nodeMtx * boneRot;
    nodeMtx->SetTranslation(pos);

    mModel->GetNodeMatrix(mChildNodeNo)->SetTranslation(pos + mDirection);

    const NodeChunk* childNode = mModel->mLod[0].mChunk->mNodes[mChildNodeNo];
    NodeMatrixParam param(mModel->mLod[0].mChunk, mModel->GetPose().mNodeMtx.GetData(), 0, ModelBase::NodeCallback(), 0,
                          0);
    CalcNodeMatrix(&param, mChildNodeNo, mModel->GetMotionBuffers(), mModel->GetNodeMatrix(childNode->mParentNo), 0);

    mLastPosition = pos;
    mForce = constant::VEC3_ZERO;
}

void PBoneBasic::UpdateForce() {
    Matrix3x4* nodeMtx = mModel->GetNodeMatrix(mNodeNo);
    mModel->GetNodeMatrix(mChildNodeNo);  // the result is not used
    Vector3 pos = nodeMtx->GetTranslation();
    mForce = mLastPosition - pos;
    mVelocity += mForce * 0.5f;

    float gravity = 0.0333f * (9.8f * (0.1f * mWeight));
    Vector3 dir = mDirection + mVelocity;
    dir.Normalize();

    Vector3 cross = dir.Cross(Vector3(0.0f, -1.0f, 0.0f));
    if (cross.GetSquareLength() > 0.0001f) {
        Vector3 tangent = cross.Cross(dir);
        Vector3 tangentNorm = tangent.GetNormalize();
        float dot = Vector3(0.0f, -1.0f, 0.0f).Dot(tangentNorm);
        Vector3 add = tangentNorm * (gravity * dot);
        mVelocity += add;
    }
    mVelocity *= 0.9f;
}

void PBoneBasic::ResetDirection() {
    Vector3 pos0;
    Vector3 pos1;
    pos0 = mModel->GetNodeMatrix(mNodeNo)->GetTranslation();
    pos1 = mModel->GetNodeMatrix(mChildNodeNo)->GetTranslation();
    mLastPosition = pos0;
    mDirection = (pos1 - pos0).GetNormalize();
    mVelocity = constant::VEC3_ZERO;
}

int PBoneBasic::Load(Model* model, CsvTab& csv) {
    mModel = model;
    mName = csv.GetNextCell();
    mNodeNo = mModel->GetNodeNoByName(mName.c_str(), 0);
    mChildNodeNo = mModel->GetNodeNoByName(csv.GetNextCell(), 0);
    mUnk40 = atoi(csv.GetNextCell());
    mMinAngle.y = math::DegreeToRadian(atof(csv.GetNextCell()));
    mMaxAngle.y = math::DegreeToRadian(atof(csv.GetNextCell()));
    mMinAngle.z = math::DegreeToRadian(atof(csv.GetNextCell()));
    mMaxAngle.z = math::DegreeToRadian(atof(csv.GetNextCell()));
    mWeight = atof(csv.GetNextCell());
    mLength = 1.0f;
    return 1;
}

void PBoneBasic::SetForce(Vector3& force) {}

void PBoneBasic::DebugDraw() {
    if (mDebugDisp == 0) {
        return;
    }
    Model* model = mModel;
    Matrix3x4* nodeMtx = model->GetNodeMatrix(mNodeNo);
    Matrix3x4* childMtx = model->GetNodeMatrix(mChildNodeNo);
    Matrix3x4 rotMtx = GetRotationMatrix(*nodeMtx);
    DrawHelper::instance_->DrawLineSphere(nodeMtx->GetTranslation(), 0.1f, 0.0f, 0xFFFFFFFF);
    DrawHelper::instance_->DrawLineSphere(childMtx->GetTranslation(), 0.1f, 0.0f, 0xFFFFFFFF);

    Vector3 axis(1.0f, 0.0f, 0.0f);
    axis.Transform(rotMtx);
    DrawHelper::instance_->DrawArrow(nodeMtx->GetTranslation(), nodeMtx->GetTranslation() + axis * 3.0f, 0.0f, 1.0f,
                                     0xFFFF0000);

    axis.Set(0.0f, 1.0f, 0.0f);
    axis.Transform(rotMtx);
    DrawHelper::instance_->DrawArrow(nodeMtx->GetTranslation(), nodeMtx->GetTranslation() + axis * 3.0f, 0.0f, 1.0f,
                                     0xFF00FF00);

    axis.Set(0.0f, 0.0f, 1.0f);
    axis.Transform(rotMtx);
    DrawHelper::instance_->DrawArrow(nodeMtx->GetTranslation(), nodeMtx->GetTranslation() + axis * 3.0f, 0.0f, 1.0f,
                                     0xFF0000FF);
}

void PBoneBasic::SetMindows(MindowsFolder* folder) {
    MindowsFolder* bone = folder->AddFolder(mName.c_str());
    bone->AddBool("Enable", &mEnabled, 0, 0);
    bone->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    {
        MindowsFolder* limit = bone->AddFolder("Y LIMIT");
        limit->AddRadian("MIN", &mMinAngle.y, -180.0f, 180.0f, 2.0f, 0, 0);
        limit->AddRadian("MAX", &mMaxAngle.y, -180.0f, 180.0f, 2.0f, 0, 0);
    }
    {
        MindowsFolder* limit = bone->AddFolder("Z LIMIT");
        limit->AddRadian("MIN", &mMinAngle.z, -180.0f, 180.0f, 2.0f, 0, 0);
        limit->AddRadian("MAX", &mMaxAngle.z, -180.0f, 180.0f, 2.0f, 0, 0);
    }
    bone->AddFloat("WAIT", &mWeight, -10.0f, 10.0f, 0.01f, 0, 0);
}

PBoneOutForce::PBoneOutForce() {}

PBoneOutForce::~PBoneOutForce() {}

void PBoneOutForce::UpdateForce() {
    Model* model = mModel;
    Matrix3x4* nodeMtx = model->GetNodeMatrix(mNodeNo);
    Matrix3x4* childMtx = model->GetNodeMatrix(mChildNodeNo);
    Vector3 pos = nodeMtx->GetTranslation();
    mVelocity += mForce * 0.033f;

    float gravity = 0.0333f * (9.8f * (0.1f * mWeight));
    Vector3 dir = mDirection + mVelocity;
    dir.Normalize();

    Vector3 boneDir = (childMtx->GetTranslation() - nodeMtx->GetTranslation()).GetNormalize();
    boneDir.Normalize();

    Vector3 cross = dir.Cross(boneDir);
    cross = cross.Cross(dir);
    if (!cross.IsZero()) {
        cross.Normalize();
    }
    float dot = boneDir.Dot(cross);
    cross *= gravity * dot;
    mVelocity += cross;
    mVelocity *= 0.9f;
}

void PBoneOutForce::SetForce(Vector3& force) {
    if (mEnabled != 0) {
        mForce = force;
    }
}

const char* PBoneBasic::GetName() {
    return mName.c_str();
}

int PBoneBasic::IsEnabled() {
    return mEnabled;
}

void PBoneBasic::SetEnabled(int enabled) {
    mEnabled = enabled;
}

}  // namespace atn
