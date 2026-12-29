#pragma once
#ifndef GMK_CHAIN_H
#define GMK_CHAIN_H

#include "GimmickCommon.h"
#include "atn/Matrix3x4.h"
#include "atn/ModelBase.h"
#include "gs/GimmickPoint.h"

#include <boost/scoped_array.hpp>

class CharaTask;

namespace gmk {

// sizeof 0x348 (allocation in Chain::SetTask). Vtable 0x8078F0C0.
// Chain that hangs in the map; the model is it087_00.model.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Chain : public GimmickCommon {
public:
    // sizeof 0x5C. Constructor 0x8043C334.
    struct Node {
        Node() {
            mNodeNo = 0;
            mPosition.Set(0.0f, 0.0f, 0.0f);
            mPrevPosition.Set(0.0f, 0.0f, 0.0f);
            mVelocity.Set(0.0f, 0.0f, 0.0f);
        }

        int mNodeNo;                 // +0x00
        atn::Vector3 mPosition;      // +0x04
        atn::Vector3 mPrevPosition;  // +0x10
        atn::Matrix3x4 mMatrix;      // +0x1C
        atn::Vector3 mVelocity;      // +0x4C
        float mLength;               // +0x58
    };

    Chain(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8043B7E8
    virtual ~Chain();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void SetScene(atn::Scene* scene);
    virtual int ScriptTrigger(ScriptParam* param);

    static Chain* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8043B778

private:
    void InitNodes();         // 0x8043B9E0
    void UpdateNodes();       // 0x8043C508
    void SimulateNodes();     // 0x8043CA58
    void CalcNodeMatrices();  // 0x8043CF58

    const gs::GimmickPoint* mPoint;   // +0xF4
    atn::ModelBase mModel;            // +0xF8
    CharaTask* mChara;                // +0x30C
    int mCharaNode;                   // +0x310
    atn::Vector3 mStartPosition;      // +0x314
    atn::Vector3 mEndPosition;        // +0x320
    boost::scoped_array<Node> mNodes;       // +0x32C, owned, mNodeNum elements
    boost::scoped_array<Node> mModelNodes;  // +0x330, owned, mNodeNum elements (0x8043C238)
    int mNodeNum;                     // +0x334
    float mTotalLength;               // +0x338
    float mLengthRate;                // +0x33C
    float mGravity;                   // +0x340, 0.98
    unsigned char mUnk344[4];         // +0x344, never used
};

}  // namespace gmk

#endif  // GMK_CHAIN_H
