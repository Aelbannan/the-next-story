#ifndef ATN_D2A_COMMON_H
#define ATN_D2A_COMMON_H

#include "atn/Color.h"
#include "atn/D2ARect.h"
#include "atn/D2A_Var.h"

namespace atn {

struct D2AParam {
    // 0x801FF75C
    D2AParam() : mRotate(0.0f), mBlend(0) {}

    float mRotate; // +0x00: degrees
    int mBlend;     // +0x04: blend mode
};

// The constructor at 0x801FF8EC is the one the compiler makes.
struct D2AOutTransform {
    float mShadowOffsetX; // +0x00: name descriptive, given to the text drawing as the offset of its shadow
    float mShadowOffsetY; // +0x04
    Color mColor;   // +0x08
};

// Kinds of parts, D2A_Common::mType and the first argument of D2A_Data::AddPart. The names are those of the classes.
enum PartType {
    PART_TEXTURE = 0,
    PART_MESSAGE = 1,
    PART_FRAME = 2,
    PART_WINDOW = 3,
    PART_LINE = 4,
    PART_REFERENCE = 5,
};

class D2A_Common;
class D2A_Data;

typedef void (*D2ADrawCallback)(D2A_Common* common, Color* color, Color* shadowColor);

// Compiled formula that changes one value of a part, null if there is none. The names are descriptive.
struct D2AFormula {
    D2AFormula() : mCode(0) {}

    unsigned char* mCode;  // +0x00
};

class D2A_Common {
public:
    D2A_Common(D2A_Data* data, int index);  // 0x801EC158
    virtual ~D2A_Common();
    virtual void AddVariables();  // name descriptive
    virtual void Slot2();
    virtual void Update();  // name descriptive: called by D2A_Data::Update
    virtual void Draw();
    virtual int IsLoading();  // name descriptive
    virtual void Slot6();

    void SetParent(D2A_Common* parent);
    int CheckRange() const;
    void Noop();
    // 0x801ED928, name descriptive: placement and color of the part on the screen, with those of its parents
    void CalcPlacement(D2ARect* rect, Color* color, D2AParam* param, D2AOutTransform* outTransform);
    // Adds the variables of this part to those of mData; called by the AddVariables overrides. The name is
    // descriptive.
    void AddCommonVariables();  // 0x801EC784

    unsigned int GetCrc() const { return mCrc; }      // inlined in MenuCommonTask::ColorTaskText, name descriptive

    // The names of the next eight members are descriptive.
    unsigned int mCrc;           // +0x04, CRC-32 of the name (D2A_Data::GetPart)
    unsigned short mType;        // +0x08, as in D2A_Data::AddPart
    unsigned short mIndex;       // +0x0A, number of the part in the file
    unsigned short mParentIndex;  // +0x0C, mIndex of mParent
    unsigned short mShadowKind;  // +0x0E, DrawHelper::SHADOW_, 1: one, 2 and 3: outline of four and eight copies
    unsigned int mFlags;         // +0x10, of a texture: 8: has a mask
    float mStartFrame;           // +0x14, drawn from here to mEndFrame
    float mEndFrame;              // +0x18
    d2a::VarPos mPos;            // +0x1C
    d2a::VarColor mColor;        // +0x5C: 0.0 to 255.0
    d2a::VarFloat mRotate;       // +0x90: degrees
    d2a::VarInt mBlend;          // +0xA0: blend mode, negative for a picture without colors (0x801FA360)
    float mCenterX;              // +0xB0: center of the rotation
    float mCenterY;              // +0xB4
    d2a::VarColor mShadowColor;  // +0xB8
    d2a::VarFloat mShadowLength; // +0xEC
    D2A_Data* mData;             // +0xFC
    D2A_Common* mParent;         // +0x100
    D2AFormula mPosFormulas[5];    // +0x104
    D2AFormula mColorFormulas[4];  // +0x118
    D2AFormula mRotateFormula;     // +0x128
};

} // namespace atn


#endif // ATN_D2A_COMMON_H
