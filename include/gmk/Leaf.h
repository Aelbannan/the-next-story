#pragma once
#ifndef GMK_LEAF_H
#define GMK_LEAF_H

#include "GimmickCommon.h"
#include "atn/SimpleArray.h"

namespace atn {
class ModelInstance;
}  // namespace atn

class CharaTask;

namespace gmk {

// sizeof 0x138 (allocation in Leaf::SetTask). Vtable 0x8078D130.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Leaf : public GimmickCommon {
public:
    // Values of mType. Names from the functions UpdateWind, UpdateFalling and UpdateChara.
    enum { TYPE_WIND = 0, TYPE_FALLING = 1, TYPE_CHARA = 2 };
    // sizeof 0x30. Constructor 0x80401610.
    struct Piece {
        Piece() : mInstance(0) {}

        atn::ModelInstance* mInstance;  // +0x00
        atn::Vector3 mOffset;           // +0x04
        atn::Vector3 mRotation;         // +0x10
        float mBlowDirX;                // +0x1C
        float mBlowDirZ;                // +0x20
        float mBlowSpeed;               // +0x24
        float mUnk28;                   // +0x28, never used
        unsigned char mUnk2C[4];        // +0x2C, never used
    };

    Leaf(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no),
          mWindDir(0.0f, 0.0f, 1.0f),
          mWindVel(0.3f),
          mCurrentWindVel(0.3f),
          mFlowLength(180.0f),
          mNumLeaf(10),
          mUnk118(false),
          mGustVel(0.0f),
          mGustVelMax(0.0f),
          mGustTimer(0) {
        mLeafState = 0;
    }
    virtual ~Leaf();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void ParseFile();
    virtual float GetRadius() const;
    virtual void SetMindows(atn::MindowsFolder* folder);

    void SetGust(float velMax, int time) {  // inlined at 0x80439468; the name is descriptive
        mGustVelMax = velMax;
        mGustTimer = time;
    }

    static Leaf* SetTask(atn::Task* parent, int id, int no);  // 0x80400728

private:
    void UpdateInstance(int index);  // inlined in Execute, the name is descriptive
    void InitPieces();
    void UpdateWind();
    void UpdateChara();
    void BlowPieces(CharaTask* chara);
    void MovePieces();
    // 0x80402764, only calls UpdateWind: the function of TYPE_FALLING; name descriptive
    void UpdateFalling();
    unsigned int mLeafState;          // +0xF4, compared unsigned at 0x804009D8, debug label "state", which is also the
                                      // label of mState
    int mType;                        // +0xF8, debug label "type"
    atn::Vector3 mWindDir;            // +0xFC, debug label "winddir"
    float mWindVel;                   // +0x108, debug label "windvel"
    float mCurrentWindVel;            // +0x10C, csv PARAM, grows at random and falls back to mWindVel
    float mFlowLength;                // +0x110, debug label "flowlength"
    int mNumLeaf;                     // +0x114, debug label "numleaf", 10
    bool mUnk118;                     // +0x118, only set by the constructor
    float mSize;                      // +0x11C, debug label "size"
    float mGustVel;                   // +0x120
    float mGustVelMax;                // +0x124
    int mGustTimer;                   // +0x128
    atn::SimpleArray<Piece> mPieces;  // +0x12C
    unsigned char mUnk134[4];         // +0x134, never used
};

}  // namespace gmk

#endif  // GMK_LEAF_H
