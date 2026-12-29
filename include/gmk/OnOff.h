#pragma once
#ifndef GMK_ONOFF_H
#define GMK_ONOFF_H

#include "GimmickCommon.h"
#include "atn/ColliBox.h"
#include "atn/ColliObject.h"
#include "atn/ColliSphere.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/Matrix3x4.h"
#include "gs/GimmickPoint.h"

class MapTask;

namespace gmk {

// sizeof 0x9B8 (allocation in OnOff::SetTask). Vtable 0x8078CD60.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class OnOff : public GimmickCommon {
public:
    enum State {
        STATE_0 = 0,
        STATE_OFF = 1,
        STATE_ON = 2,
    };

    // Bits of mOnOffFlags. Names from the words of the line FLAG that ReadFlags reads (0x80752441 to 0x807524DC).
    enum {
        FLAG_FORCE_MODEL_ENABLE = 0x1,
        FLAG_NO_MOTION_LOOP = 0x2,
        FLAG_EFF_CLEAR_IMMEDIATE = 0x4,
        FLAG_EFF_NO_OFFSET = 0x8,
        FLAG_EFF_PARENT_PLAYER = 0x10,
        FLAG_ONOFF_REVERSE_COLLI = 0x20,
        FLAG_EFF_REFLECT = 0x40,
        FLAG_FORCE_MOTION_ENABLE = 0x80,
        FLAG_FORCE_EFF_ENABLE = 0x100,
        FLAG_MOTION_RESET = 0x200
    };

    OnOff(atn::Task* parent, int id, int no);  // 0x803F75B8
    virtual ~OnOff();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual void SetScene(atn::Scene* scene);
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);

    static OnOff* SetTask(atn::Task* parent, int id, int no);  // 0x803F744C
    static OnOff* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803F74D0

private:
    void UpdateCollision();            // 0x803F8324
    void ReadFlags(atn::CsvTab* csv);  // 0x803F8C98, name descriptive: reads mOnOffFlags
    void SetOn(int on);  // 0x803F8F30, name descriptive

    atn::Model mModel;                // +0xF4
    int mHasModel;                    // +0x4C4
    atn::ColliObject mColliObject;    // +0x4C8
    int mHasColliObject;              // +0x550
    atn::ColliBox mColliBox;          // +0x554
    int mHasColliBox;                 // +0x8CC
    atn::ColliSphere mColliSphere;    // +0x8D0
    int mHasColliSphere;              // +0x91C
    atn::EffFile mEff;                // +0x920
    atn::EfpFile mEfp;                // +0x92C
    atn::Matrix3x4 mMatrix;           // +0x938
    MapTask* mMap;                    // +0x968, returned by MapTask::SetTask (0x8049D68C)
    int mIsOn;                        // +0x96C
    int mMotion;                      // +0x970, motion number
    atn::Vector3 mColliBoxOffset;     // +0x974, csv COLLI_BOX
    atn::Vector3 mColliBoxRotation;   // +0x980, csv COLLI_BOX
    atn::Vector3 mColliBoxHalfSize;   // +0x98C, csv COLLI_BOX
    atn::Vector3 mColliSphereOffset;  // +0x998, csv COLLI_SPHERE
    float mColliSphereRadius;         // +0x9A4, csv COLLI_SPHERE
    int mInit;                        // +0x9A8
    unsigned int mOnOffFlags;         // +0x9AC, csv FLAG
    const gs::GimmickPoint* mPoint;   // +0x9B0, only set by the SetTask that takes a point
    unsigned char mUnk9B4[4];         // +0x9B4, never used
};

}  // namespace gmk

#endif  // GMK_ONOFF_H
