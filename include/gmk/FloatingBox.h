#pragma once
#ifndef GMK_FLOATINGBOX_H
#define GMK_FLOATINGBOX_H

#include "GimmickCommon.h"
#include "atn/ColliBox.h"
#include "atn/static_vector.h"

class CharaTask;

namespace gmk {

// sizeof 0x880 (allocation in FloatingBox::SetTask). Vtable 0x8078E808.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class FloatingBox : public GimmickCommon {
public:
    FloatingBox(atn::Task* parent, int id, int no);  // inlined in SetTask
    virtual ~FloatingBox();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static FloatingBox* SetTask(atn::Task* parent, int id, int no);  // 0x8042C21C

private:
    atn::Model mModel;                         // +0xF4
    atn::ColliBox mColli;                      // +0x4C4
    atn::Vector3 mBasePosition;                // +0x83C
    float mMaxAmplitude;                       // +0x848
    float mAmplitude;                          // +0x84C
    float mWaveAngle;                          // +0x850
    atn::static_vector<CharaTask*, 8> mRidingCharas;  // +0x854
    float mHasMindows;                         // +0x878
    unsigned char mUnk87C[4];                  // +0x87C, never used
};

}  // namespace gmk

#endif  // GMK_FLOATINGBOX_H
