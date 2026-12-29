#pragma once
#ifndef GMK_PASSBOARD_H
#define GMK_PASSBOARD_H

#include "GimmickCommon.h"
#include "atn/ColliBox.h"

namespace atn {
class ModelInstance;
}  // namespace atn

namespace gmk {

// sizeof 0x928 (allocation in PassBoard::SetTask). Vtable 0x8078EA40.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class PassBoard : public GimmickCommon {
public:
    // A blade of the trap, found by its name in the map. sizeof 0x08. The name is descriptive.
    struct Blade {
        Blade() : mUnk00(0), mUnk04(0) {}

        atn::ModelInstance* mUnk00;  // +0x00, the building; its position is used
        atn::ModelInstance* mUnk04;  // +0x04, the same building; its matrix is used
    };

    PassBoard(atn::Task* parent, int id, int no);  // inlined in SetTask
    virtual ~PassBoard();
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

    void UpdateColli();  // inlined in Execute, name is descriptive
    void PlaySE(const atn::Vector3& position);  // inlined in Execute (stack slot of the handle), descriptive

    static PassBoard* SetTask(atn::Task* parent, int id, int no);  // 0x8042D628

private:
    atn::Model mModel;               // +0xF4
    atn::ColliBox mColli;            // +0x4C4
    float mColliBoxOffsetX;          // +0x83C, csv COLLI_BOX, never read
    float mColliBoxOffsetY;          // +0x840, csv COLLI_BOX, never read
    float mColliBoxOffsetZ;          // +0x844, csv COLLI_BOX, never read
    float mColliBoxRotationX;        // +0x848, csv COLLI_BOX, never read
    float mColliBoxRotationY;        // +0x84C, csv COLLI_BOX, never read
    float mColliBoxRotationZ;        // +0x850, csv COLLI_BOX, never read
    atn::Vector3 mColliBoxHalfSize;  // +0x854, csv COLLI_BOX
    int mDistanceIndex;              // +0x860
    Blade mBlades[5];                // +0x864
    char mMaterialName[2][64];  // +0x88C, material names
    float mDistance[5];        // +0x90C
    float mUnk920;             // +0x920, only set by the constructor
    unsigned char mUnk924[4];  // +0x924, never used
};

}  // namespace gmk

#endif  // GMK_PASSBOARD_H
