#pragma once
#ifndef GMK_WATERLEVEL_H
#define GMK_WATERLEVEL_H

#include "GimmickCommon.h"
#include "atn/ColliBox.h"
#include "atn/EfpFile.h"

namespace gmk {

// sizeof 0x890 (allocation in WaterLevel::SetTask). Vtable 0x8078EAD8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class WaterLevel : public GimmickCommon {
public:
    WaterLevel(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no),
          mModel(8, 0x20),
          mColliBoxOffsetX(0.0f),
          mColliBoxOffsetY(0.0f),
          mColliBoxOffsetZ(0.0f),
          mColliBoxRotationX(0.0f),
          mColliBoxRotationY(0.0f),
          mColliBoxRotationZ(0.0f),
          mColliBoxHalfSize(0.0f, 0.0f, 0.0f),
          mHasReflectPlane(0),
          mReflectPlaneNode(-1) {
        mState = 0;
    }
    virtual ~WaterLevel();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

    static WaterLevel* SetTask(atn::Task* parent, int id, int no);  // 0x8042E36C

private:
    // Inlined in Execute, which the order of the stack shows. The name is descriptive.
    void UpdateColli() {
        const atn::Matrix3x4* mtx = mModel.GetNodeMatrix(mReflectPlaneNode);
        atn::Vector3 pos;
        pos = mBasePosition;
        if (mtx != 0) {
            pos = mtx->GetTranslation();
        }
        pos.x += mColliBoxOffsetX;
        pos.y += mColliBoxOffsetY;
        pos.z += mColliBoxOffsetZ;
        mColli.SetBox(pos, mRotation, mColliBoxHalfSize);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    }

    atn::Model mModel;                 // +0xF4
    atn::Vector3 mBasePosition;        // +0x4C4
    atn::ColliBox mColli;              // +0x4D0
    float mColliBoxOffsetX;            // +0x848, csv COLLI_BOX
    float mColliBoxOffsetY;            // +0x84C, csv COLLI_BOX
    float mColliBoxOffsetZ;            // +0x850, csv COLLI_BOX
    float mColliBoxRotationX;          // +0x854, csv COLLI_BOX, never read
    float mColliBoxRotationY;          // +0x858, csv COLLI_BOX, never read
    float mColliBoxRotationZ;          // +0x85C, csv COLLI_BOX, never read
    atn::Vector3 mColliBoxHalfSize;    // +0x860, csv COLLI_BOX
    atn::EfpFile mEfp;                 // +0x86C
    int mHasReflectPlane;              // +0x878
    int mReflectPlaneNode;             // +0x87C, node number, -1, csv REFLECT_PLANE
    atn::Vector3 mReflectPlaneNormal;  // +0x880, csv REFLECT_PLANE
    float mReflectPlaneDistance;       // +0x88C, csv REFLECT_PLANE
};

}  // namespace gmk

#endif  // GMK_WATERLEVEL_H
