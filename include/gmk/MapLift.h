#pragma once
#ifndef GMK_MAPLIFT_H
#define GMK_MAPLIFT_H

#include "GimmickCommon.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsLocatorSet.h"
#include "atn/Motion.h"
#include "atn/MotionBuffer.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"
#include "std/basic_string.h"
#include "std/vector.h"

namespace gs {
struct GimmickPoint;
}  // namespace gs

namespace gmk {

// Moving map lift gimmick, sizeof 0x2B0 (allocation in MapLift::SetTask). Vtable 0x8078E640.
class MapLift : public GimmickCommon {
public:
    enum { MOTION_NUM = 7 };

    // Object of the map moved by the lift, sizeof 0x14, constructor 0x80429ED0. The name is descriptive.
    struct Unit {
        // Values of mType, names descriptive: the member of the union in use.
        enum { TYPE_MODEL = 0, TYPE_BUILDING = 1, TYPE_GIMMICK = 2, TYPE_GIMMICK_LOC = 3 };

        Unit() : mType(TYPE_MODEL), mBasePos(0.0f, 0.0f, 0.0f) {}

        int mType;  // +0x00, TYPE_
        union {
            atn::Model* mModel;                       // TYPE_MODEL
            MapLocatorInstance* mBuilding;  // TYPE_BUILDING
            GimmickCommon* mGimmick;                  // TYPE_GIMMICK
            MapPartsGimmickLoc* mGimmickLoc;          // TYPE_GIMMICK_LOC
        };                                            // +0x04
        atn::Vector3 mBasePos;                        // +0x08
    };

    static MapLift* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80429668

    MapLift(atn::Task* parent, const gs::GimmickPoint* point);  // 0x804296DC
    virtual ~MapLift();                                         // slot 0, 0x80429868
    virtual bool Query();                                       // slot 1, 0x80429964
    virtual void Execute();                                     // slot 2, 0x80429F90
    virtual void Draw();                                        // slot 3, 0x8042A2FC
    virtual bool IsLoadingResource();                           // slot 5, 0x8042A300
    virtual void ParseFile();                                   // slot 6, 0x8042A360
    virtual void ParseFileAfterLoad();                          // slot 7, 0x8042A98C
    virtual void Start();                                       // slot 8, 0x80429EEC
    virtual int ScriptTrigger(ScriptParam* param);              // slot 14, 0x8042AA7C
    virtual void SetGimmickState(int state);                    // slot 26, 0x8042AADC

    void MoveUnits(atn::Vector3& pos, atn::Vector3& prevPos);  // 0x8042AB58, name descriptive
    // 0x8042AE60, name descriptive: moves mUnits to where they rest in the states 0, 1, 3, 5 and 9
    void SetMotionPosition(int state);

private:
    bool IsTargetLocator(const char* name) const;  // inlined in Query, descriptive name
    int GetMotionIndex(int state) const;           // inlined in Execute, descriptive name

    const gs::GimmickPoint* mPoint;         // +0x0F4
    int mPrevState;                         // +0x0F8
    int mInitState;                         // +0x0FC
    float mFrame;                           // +0x100
    atn::Motion mMotions[MOTION_NUM];       // +0x104
    int mUnk158[MOTION_NUM];                // +0x158, never read
    int mMotionIds[MOTION_NUM];             // +0x174
    float mUnk190[MOTION_NUM];              // +0x190, never read
    float mMotionSpeeds[MOTION_NUM];        // +0x1AC
    int mMotionLoops[MOTION_NUM];           // +0x1C8
    int mUnk1E4[MOTION_NUM];                // +0x1E4, never read
    char mMotionNode[64];                   // +0x200
    atn::MotionBuffer mMotionBuffer;        // +0x240
    short mLastFrame[9];                    // +0x26C
    atn::SimpleArray<Unit> mUnits;          // +0x280
    std::vector<std::string> mLocators;     // +0x288
    atn::Vector3 mCurrentOffset;            // +0x294
    atn::Vector3 mPrevOffset;               // +0x2A0
};

}  // namespace gmk

#endif  // GMK_MAPLIFT_H
