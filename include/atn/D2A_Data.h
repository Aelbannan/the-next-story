#ifndef ATN_D2A_DATA_H
#define ATN_D2A_DATA_H

#include "atn/D2A_Common.h"
#include "atn/D2A_Var.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"

namespace atn {

// A loaded layout, sizeof 0xA8.
class D2A_Data {
public:
    D2A_Data();
    virtual ~D2A_Data();
    virtual void Update();
    virtual void Draw();
    virtual void Release();

    // 0x801EF15C, name descriptive: reserves the memory of the parts
    void ReserveParts(int textureNum, int messageNum, int frameNum, int lineNum, int referenceNum, int windowNum);
    // 0x801EF36C, name descriptive: constructs a part and adds it to mChildren
    D2A_Common* AddPart(int type, int index);
    // 0x801EFA38, name descriptive: part with that mIndex, 0 if there is none
    D2A_Common* FindPartByIndex(unsigned int index);
    int IsLoading();  // 0x801EF9B4, name descriptive
    void CreateAnims(unsigned int animNum);  // not in the game; the name is descriptive
    void CalcLastFrame();  // 0x801EFB00, name descriptive
    D2A_Common* GetPart(unsigned int crc);  // 0x801EFA78, 0 if there is no such part; the name is descriptive
    void ReleaseAnims();  // inlined in the destructor (0x801EEF74); the name is descriptive
    // Inlined in 0x805113EC and 0x805114D8; the names are descriptive.
    void SetTextCallback(D2ADrawCallback callback) { mTextCallback = callback; }
    void SetWindowCallback(D2ADrawCallback callback) { mWindowCallback = callback; }
    D2ADrawCallback GetWindowCallback() const { return mWindowCallback; }  // weak at 0x801FF770, name descriptive
    void SetTextureCallback(D2ADrawCallback callback) { mTextureCallback = callback; }

    SimpleVector<D2A_Common*> mChildren;  // +0x04
    d2a::VarManager mVars;        // +0x10
    float mLastFrame;             // +0x58, length of the animation
    float mFrame;                 // +0x5C
    float mField60;               // +0x60, never read
    float mField64;               // +0x64, never read
    // The elements follow from their constructors in atn::ReadLayout.
    SimpleArray<d2a::KeyInt> mKeyInts;        // +0x68
    SimpleArray<d2a::KeyFloat> mKeyFloats;    // +0x70
    SimpleArray<d2a::KeyWstr> mKeyStrings;    // +0x78
    SimpleArray<unsigned char> mFormulas;     // +0x80: the formulas one after the other
    SimpleArray<d2a::VarFloat> mAnims;        // +0x88
    SimpleArray<char> mPartMemory;            // +0x90: the parts are constructed in it
    unsigned int mUsedPartMemory;  // +0x98, bytes of mPartMemory in use, name descriptive
    D2ADrawCallback mTextCallback;  // +0x9C, changes the color of a text before it is drawn (StartTextLayout)
    D2ADrawCallback mWindowCallback;   // +0xA0: called when a D2A_Window is drawn (D2A_Data::GetWindowCallback)
    D2ADrawCallback mTextureCallback;  // +0xA4: called when a D2A_Texture is drawn (0x801FA060)
};

} // namespace atn

#endif // ATN_D2A_DATA_H
