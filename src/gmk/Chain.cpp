#include "gmk/Chain.h"
#include "CharaTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Quaternion.h"
#include "atn/RenderManager.h"
#include "std/vector.h"

#include <math.h>
#include <stdio.h>

namespace gmk {

// The name is descriptive.
static const char* sNodeNames[] = {
    "const_foot_l",
    "const_foot_r",
    "left_chainpoint",
    "right_chainpoint",
    "leftfoot",
    "rightfoot",
    "leftshoulder",
    "rightshoulder",
};

Chain* Chain::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        new (MEMORY_TAG_12, "", "", 0) Chain(parent, point);
    }
    // BUG: the other gimmicks return the object; nothing uses it.
    return 0;
}

Chain::Chain(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mPoint(point),
      mModel(1),
      mChara(0),
      mNodes(0),
      mModelNodes(0),
      mGravity(0.97999996f) {  // not 0.98f, the expression is unknown
    mState = 0;
    mLoadState = LOAD_STATE_FILE;
    mPosition = point->mPosition;
    mRotation = atn::Vector3(0.0f, point->mRotationY, 0.0f);
    mScale = atn::Vector3(1.0f, 1.0f, 1.0f);
    mModel.LoadRequest("it087_00.model", 0);
    mModel.mBoundScale = 5.0f;
}

Chain::~Chain() {}

bool Chain::Query() {
    if (CheckCommonState() == 0 && !mModel.IsLoading()) {
        mState = 1;
        return true;
    }
    return false;
}

void Chain::InitNodes() {
    mModel.SetMatrix(atn::TransMatrix(mPosition.x, mPosition.y - 1.4f, mPosition.z));
    mModel.CalcMatrixStack(0, 0);

    Node node;
    std::vector<Node> nodes;
    for (int i = 0; i < 10; i++) {
        char name[32];
        sprintf(name, "joint%d", i + 1);
        int nodeNo = mModel.GetNodeNoByName(name, 0);
        if (nodeNo >= 0) {
            node.mNodeNo = nodeNo;
            node.mMatrix = *mModel.GetNodeMatrix(nodeNo);
            nodes.push_back(node);
        }
    }

    mNodeNum = nodes.size();
    if (mNodeNum > 0) {
        mNodes.reset(new (MEMORY_TAG_3, "", "", 0) Node[mNodeNum]);
        for (int i = 0; i < mNodeNum; i++) {
            mNodes[i].mNodeNo = nodes[i].mNodeNo;
            mNodes[i].mMatrix = nodes[i].mMatrix;
            mNodes[i].mPosition = mNodes[i].mMatrix.GetTranslation();
            if (i < mNodeNum - 1) {
                atn::Vector3 diff = nodes[i + 1].mMatrix.GetTranslation() - nodes[i].mMatrix.GetTranslation();
                mNodes[i].mLength = diff.GetLength();
            } else {
                mNodes[i].mLength = 0.0f;
            }
            mNodes[i].mPrevPosition = mNodes[i].mPosition;
            mTotalLength += mNodes[i].mLength;
        }
        mModelNodes.reset(new (MEMORY_TAG_3, "", "", 0) Node[mNodeNum]);
        for (int i = 0; i < mNodeNum; i++) {
            mModelNodes[i] = mNodes[i];
        }
    }
}

void Chain::Execute() {
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 300.0f * 300.0f) {
        return;
    }

    if (mChara == 0) {
        if (mPoint->mIntParams[0] == 0) {
            mChara = PlayerManager::instance_->GetCharaTop();
        } else if (mPoint->mIntParams[0] == 1) {
            mChara = NpcManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
        } else if (mPoint->mIntParams[0] == 2) {
            mChara = EnemyManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
        } else if (mPoint->mIntParams[0] == 3) {
            mChara = PlayerManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
        }

        if (mChara == 0 || !mChara->IsQueriedTask() || mChara->IsFreezeTask()) {
            mChara = 0;
            return;
        }

        mCharaNode = mChara->GetModel()->GetNodeNoByName(sNodeNames[mPoint->mIntParams[2]], 0);
        InitNodes();
    } else {
        if (mChara->IsFreezeTask()) {
            mChara = 0;
            return;
        }
    }

    UpdateNodes();
}

void Chain::Draw() {
    if (mChara != 0 && Config::instance_->mDrawMap != 0) {
        DrawModelBase(&mModel);
    }
}

void Chain::UpdateNodes() {
    mStartPosition = mPosition;
    atn::Matrix3x4 mtx = *mChara->GetModel()->GetNodeMatrix(mCharaNode);
    mtx.Translate(0.75f, 0.0f, -0.85f);
    mEndPosition = mtx.GetTranslation();
    mLengthRate = 1.0f;

    atn::Vector3 pos0;
    pos0 = mPosition;
    mtx.Translate(0.0f, 0.0f, 10.0f);
    atn::Vector3 pos1;
    pos1 = mtx.GetTranslation();
    atn::Vector3 diff;
    diff = pos1 - pos0;
    if (diff.GetLength() > 0.00001f) {
        float angle = -atan2f(diff.z, diff.x);
        angle = (float)(M_PI / 2.0) + angle;
        atn::Matrix3x4 modelMtx;
        modelMtx.SetIdentity();
        modelMtx.Translate(mPosition.x, mPosition.y - 1.4f, mPosition.z);
        modelMtx.RotateY(angle);
        mModel.SetMatrix(modelMtx);
        mModel.CalcMatrixStack(0, 0);
        for (int i = 0; i < mNodeNum; i++) {
            mModelNodes[i].mMatrix = *mModel.GetNodeMatrix(mModelNodes[i].mNodeNo);
            mModelNodes[i].mPosition = mModelNodes[i].mMatrix.GetTranslation();
        }
    }

    SimulateNodes();
}

void Chain::SimulateNodes() {
    int i;
    Node* nodes = new (MEMORY_TAG_3, "", "", 0) Node[mNodeNum];
    for (i = 0; i < mNodeNum; i++) {
        nodes[i] = mNodes[i];
    }

    for (i = 0; i < mNodeNum; i++) {
        mNodes[i].mVelocity.y -= mGravity * mLengthRate;
        nodes[i].mPosition += mNodes[i].mVelocity;
    }

    int loopCount = 20;
    for (int iter = 0; iter < loopCount; iter++) {
        nodes[0].mPosition = mStartPosition;
        nodes[mNodeNum - 1].mPosition = mEndPosition;
        for (i = 0; i < mNodeNum - 1; i++) {
            Node* node = &nodes[i];
            Node* nextNode = &nodes[i + 1];
            atn::Vector3 diff;
            diff = nextNode->mPosition - node->mPosition;
            float len = diff.GetLength();
            float delta = 0.9f * (node->mLength * mLengthRate - len);
            diff.Normalize();
            diff *= delta;
            node->mPosition -= diff;
            nextNode->mPosition += diff;
            node->mPosition.y = MAX(node->mPosition.y, mChara->GetPosition().y);
            nextNode->mPosition.y = MAX(nextNode->mPosition.y, mChara->GetPosition().y);
        }
    }

    nodes[0].mPosition = mStartPosition;
    nodes[mNodeNum - 1].mPosition = mEndPosition;

    for (i = 0; i < mNodeNum; i++) {
        nodes[i].mVelocity = nodes[i].mPosition - mNodes[i].mPosition;
        mNodes[i].mVelocity = nodes[i].mVelocity;
        mNodes[i].mPosition += nodes[i].mVelocity;
    }

    CalcNodeMatrices();

    for (i = 0; i < mNodeNum; i++) {
        mNodes[i].mVelocity = mNodes[i].mPosition - mNodes[i].mPrevPosition;
        mNodes[i].mVelocity *= 0.9f;
        mNodes[i].mPrevPosition = mNodes[i].mPosition;
    }

    delete[] nodes;
}

void Chain::CalcNodeMatrices() {
    atn::Matrix3x4 mtx;
    for (int i = 0; i < mNodeNum - 1; i++) {
        atn::Vector3 dir;
        dir = mNodes[i + 1].mPosition - mNodes[i].mPosition;
        if (dir.GetLength() > 0.00001f) {
            atn::Quaternion qBase;
            atn::Quaternion qResult;
            atn::Quaternion qRot;
            atn::Vector3 curDir;
            curDir = dir;
            atn::Vector3 prevDir;
            if (i == 0) {
                prevDir = mModelNodes[i + 1].mPosition - mModelNodes[i].mPosition;
            } else {
                prevDir = mNodes[i].mPosition - mNodes[i - 1].mPosition;
            }
            prevDir.Normalize();
            curDir.Normalize();

            atn::Vector3 axis;
            axis = prevDir.Cross(curDir);
            axis.Normalize();

            float dot = prevDir.Dot(curDir);
            if (dot > 1.0f) {
                dot = 1.0f;
            } else if (dot < -1.0f) {
                dot = -1.0f;
            }

            if (dot < 1.0f) {
                float angle = acosf(dot);
                mtx.SetIdentity();
                if (i == 0) {
                    mtx = mModelNodes[i].mMatrix;
                } else {
                    mtx = mNodes[i - 1].mMatrix;
                }
                mtx.ClearTranslation();

                qBase = atn::MatrixToQuaternion(mtx);
                if (axis.GetLength() > 0.0f) {
                    qRot = atn::RotQuaternion(axis, angle);
                } else {
                    qRot.x = 0.0f;
                    qRot.y = 0.0f;
                    qRot.z = 0.0f;
                    qRot.w = 1.0f;
                }

                qResult = qBase * qRot;
                mtx = atn::QuatMatrix(qResult);
                mtx.SetTranslation(mNodes[i].mPosition);
                mNodes[i].mMatrix = mtx;
            } else {
                if (i != 0) {
                    mNodes[i].mMatrix = mNodes[i - 1].mMatrix;
                }
                mNodes[i].mMatrix.SetTranslation(mNodes[i].mPosition);
            }
        } else {
            if (i != 0) {
                mNodes[i].mMatrix = mNodes[i - 1].mMatrix;
            }
            mNodes[i].mMatrix.SetTranslation(mNodes[i].mPosition);
        }
    }

    mNodes[mNodeNum - 1].mMatrix = mtx;
    mNodes[mNodeNum - 1].mMatrix.SetTranslation(mNodes[mNodeNum - 1].mPosition);

    for (int i = 0; i < mNodeNum; i++) {
        *mModel.GetNodeMatrix(mNodes[i].mNodeNo) = mNodes[i].mMatrix;
    }
}

int Chain::ScriptTrigger(ScriptParam* param) {
    if (param != 0) {
        mState = param->mState;
    }
    return 0;
}

void Chain::SetScene(atn::Scene* scene) {
    mModel.SetScene(scene);
}

}  // namespace gmk
