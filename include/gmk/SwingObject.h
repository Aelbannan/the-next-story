#pragma once
#ifndef GMK_SWINGOBJECT_H
#define GMK_SWINGOBJECT_H

#include <stdlib.h>

#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/ModelBase.h"
#include "atn/ModelChunk.h"
#include "atn/ModelInstance.h"
#include "boost/scoped_array.hpp"
#include "gs/GimmickPoint.h"

namespace atn {
struct LocatorNode;
}  // namespace atn

namespace gmk {

// sizeof 0x3A8 (allocation in SwingObject::SetTask). Vtable 0x8078D098.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class SwingObject : public GimmickCommon {
public:
    // sizeof 0x24.
    struct Swing {
        Swing() : mWindVec(0.0f), mTwistPower(0.5f), mWindPowerRand(0.0f) {}

        float mWindPower;      // +0x00, debug label "wind_power"
        float mWindVec;        // +0x04, debug label "wind_vec"
        float mDegreeMin;      // +0x08, debug label "degree_min"
        float mDegreeMax;      // +0x0C, debug label "degree_max"
        float mMiddleBottom;   // +0x10, debug label "middle/bottom (%)"
        float mNodeTimeLag;    // +0x14, debug label "node_time_lag"
        float mTimeSpeed;      // +0x18, debug label "time_speed"
        float mTwistPower;     // +0x1C, debug label "twist_power"
        float mWindPowerRand;  // +0x20, debug label "wind_power_rand"
    };

    // How the object moves at the moment, sizeof 0x34. SwingObjectInstance has the same part; 0x803FDFC0 fills in the
    // nodes and the axes of both. The names are descriptive.
    struct Work {
        Work()
            : mWindPowerMax(45.0f),
              mWindPowerAdd(0.0f),
              mTwistTimeLag(rand() % 5 + 1),
              mBaseAngle(0.0f),
              mSwingAngle(0.0f),
              mTwistAngle(0.0f),
              mTime((rand() % 20 + 1) / 10.0f),
              mAxis1(2),
              mAxis2(1),
              mWindAngle(0.0f) {}

        void Update(const Swing& swing);  // inlined in Execute, SwingObjectInstance::QuerySwing and UpdateSwing

        unsigned int mNodes[3];  // +0x00, CRCs of the names
        float mWindPowerMax;     // +0x0C, 45, wind power that turns the object by the whole range
        float mWindPowerAdd;     // +0x10, wind power that is added at random
        float mTwistTimeLag;     // +0x14, random, 1 to 5
        float mBaseAngle;        // +0x18, angle around mAxis1, first and second node
        float mSwingAngle;       // +0x1C, angle around mAxis1, other nodes
        float mTwistAngle;       // +0x20, angle around mAxis2, other nodes
        float mTime;             // +0x24, random at the start
        int mAxis1;              // +0x28, debug label "axis1": 0 to 2 are x, y and z, 3 to 5 the same negated
        int mAxis2;              // +0x2C, debug label "axis2"
        float mWindAngle;        // +0x30, angle around mAxis1, first node
    };

    SwingObject(atn::Task* parent, int id, int no);  // inlined in both SetTask
    virtual ~SwingObject();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void SetScene(atn::Scene* scene);
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetMindows(atn::MindowsFolder* folder);

    static SwingObject* SetTask(atn::Task* parent, int id, int no);  // 0x803FE390
    static SwingObject* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803FE570

    void TurnNode(atn::Matrix3x4* matrix, const atn::NodeChunk& node);  // 0x803FEF78, name descriptive
    void SelectSwing();                                                 // 0x803FFC50, name descriptive: selects mSwing

private:
    atn::ModelBase mModel;     // +0xF4
    atn::Matrix3x4* mNodeMatrices[3];  // +0x308, matrices of the nodes mWork.mNodes
    Swing mSwings[2];                  // +0x314
    Swing* mSwing;                     // +0x35C, points to an element of mSwings
    Work mWork;                        // +0x360
    bool mIsFarCalculated;             // +0x394, the model is calculated, a far one needs no more
    atn::EfpFile mEffect;              // +0x398
    unsigned char mUnk3A4[4];          // +0x3A4, never used
};

// Swinging object of a map that shares its model, sizeof 0x138 (allocation in MapPartsGimmickLoc::CreateGimmicks). The
// name is in the RSO, as the element of the atn::SimpleArray of MapPartsGimmickLoc. The members
// repeat those of SwingObject.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class SwingObjectInstance {
public:
    // Bits of mFlags. Names descriptive.
    enum { FLAG_NO_SWING = 1, FLAG_NO_EFFECT = 2 };
    SwingObjectInstance(int id, int no, const atn::LocatorNode* locator, int flags);  // 0x803FFD10

    int QuerySwing();    // 0x803FFF40, name descriptive: 1 once everything is loaded
    void UpdateSwing();  // 0x804003E0, name descriptive: moves the object
    void DrawSwing();    // 0x804006E0, name descriptive: draws the model

    // Weak functions in the game, the names are descriptive.
    atn::ModelInstance* GetInstance() { return &mInstance; }                       // 0x80498F08
    void SetLightMap(atn::Texture* texture) { mInstance.mLightMap = texture; }  // 0x80498F0C

    void SetScene(atn::Scene* scene) { mInstance.mScene = scene; }  // inlined in 0x80499D60, name descriptive

    // Inlined in SwingObjectInstance::QuerySwing and UpdateSwing, the name is descriptive.
    void CalcMatrices() {
        if (mMatrices.get() != 0) {
            atn::Matrix3x4* matrices = mMatrices.get();
            int nodeNum = mInstance.mEntry->mModel.GetNodeNum();
            const atn::Matrix3x4* nodeMatrices = &mInstance.mEntry->mModel.mPose.mNodeMtx[0];
            atn::Matrix3x4 matrix = mInstance.mMtx;
            for (int i = 0; i < nodeNum; i++) {
                matrices[i] = matrix * nodeMatrices[i];
            }
        }
    }

    atn::ModelInstance mInstance;                  // +0x000
    atn::LH_Binary mFile;                          // +0x088
    int mLoadStep;                                 // +0x090: 0, step of SwingObjectInstance::QuerySwing
    const atn::LocatorNode* mLocator;              // +0x094
    boost::scoped_array<atn::Matrix3x4> mMatrices;  // +0x098: one for each node
    atn::Matrix3x4* mNodeMatrix0;                  // +0x09C: element of mMatrices for the node mWork.mNodes[0]
    atn::Matrix3x4* mNodeMatrix1;                  // +0x0A0: the same for mWork.mNodes[1]
    atn::Matrix3x4* mNodeMatrix2;                  // +0x0A4: the same for mWork.mNodes[2]
    SwingObject::Swing mSwings[2];                 // +0x0A8
    SwingObject::Swing* mSwing;                    // +0x0F0: points to an element of mSwings
    SwingObject::Work mWork;                       // +0x0F4
    atn::EfpFile mEffect;                          // +0x128
    unsigned int mFlags;                               // +0x134
};

}  // namespace gmk

#endif  // GMK_SWINGOBJECT_H
