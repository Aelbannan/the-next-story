#include "atn/D2A_Data.h"

#include "atn/D2A_Frame.h"
#include "atn/D2A_Line.h"
#include "atn/D2A_Message.h"
#include "atn/D2A_Reference.h"
#include "atn/D2A_Texture.h"
#include "atn/D2A_Window.h"

#include <new>

namespace atn {

D2A_Data::D2A_Data()
    : mLastFrame(1.0f),
      mField60(0.0f),
      mField64(-1.0f),
      mUsedPartMemory(0),
      mTextCallback(0),
      mWindowCallback(0),
      mTextureCallback(0) {
}

inline void D2A_Data::ReleaseAnims() {
    for (unsigned int i = 0; i < mAnims.size(); ++i) {
        mVars.RemoveVariable(&mAnims[i]);
    }
    mAnims.Destroy();
}

D2A_Data::~D2A_Data() {
    Release();
    ReleaseAnims();
}

void D2A_Data::ReserveParts(int textureNum, int messageNum, int frameNum, int lineNum, int referenceNum,
                            int windowNum) {
    unsigned int total = textureNum + messageNum + frameNum + lineNum + referenceNum + windowNum;
    mChildren.reserve(total, MEMORY_TAG_8);

    unsigned int size = textureNum * sizeof(D2A_Texture)
                      + messageNum * sizeof(D2A_Message)
                      + frameNum * sizeof(D2A_Frame)
                      + lineNum * sizeof(D2A_Line)
                      + referenceNum * sizeof(D2A_Reference)
                      + windowNum * sizeof(D2A_Window);
    mPartMemory.Create(size, MEMORY_TAG_8);
    mUsedPartMemory = 0;
}

D2A_Common* D2A_Data::AddPart(int type, int index) {
    D2A_Common* part = 0;
    switch (type) {
    case PART_TEXTURE:
        part = new (mPartMemory.GetData() + mUsedPartMemory) D2A_Texture(this, index);
        mUsedPartMemory += sizeof(D2A_Texture);
        break;
    case PART_MESSAGE:
        part = new (mPartMemory.GetData() + mUsedPartMemory) D2A_Message(this, index);
        mUsedPartMemory += sizeof(D2A_Message);
        break;
    case PART_FRAME:
        part = new (mPartMemory.GetData() + mUsedPartMemory) D2A_Frame(this, index);
        mUsedPartMemory += sizeof(D2A_Frame);
        break;
    case PART_WINDOW:
        part = new (mPartMemory.GetData() + mUsedPartMemory) D2A_Window(this, index);
        mUsedPartMemory += sizeof(D2A_Window);
        break;
    case PART_LINE:
        part = new (mPartMemory.GetData() + mUsedPartMemory) D2A_Line(this, index);
        mUsedPartMemory += sizeof(D2A_Line);
        break;
    case PART_REFERENCE:
        part = new (mPartMemory.GetData() + mUsedPartMemory) D2A_Reference(this, index);
        mUsedPartMemory += sizeof(D2A_Reference);
        break;
    }

    if (part != 0) {
        part->AddVariables();
        mChildren.push_back(part);
    }

    return part;
}

void D2A_Data::Release() {
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        mChildren[i]->~D2A_Common();
    }
    mChildren.clear();
    mPartMemory.Destroy();
    mUsedPartMemory = 0;
}

void D2A_Data::Update() {
    for (unsigned int i = 0; i < mAnims.size(); ++i) {
        mAnims[i].Update(0);
    }
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        mChildren[i]->Update();
    }
}

void D2A_Data::Draw() {
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        mChildren[i]->Draw();
    }
}

int D2A_Data::IsLoading() {
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        if (mChildren[i]->IsLoading()) {
            return 1;
        }
    }
    return 0;
}

D2A_Common* D2A_Data::FindPartByIndex(unsigned int index) {
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        if (mChildren[i]->mIndex == index) {
            return mChildren[i];
        }
    }
    return 0;
}

D2A_Common* D2A_Data::GetPart(unsigned int crc) {
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        if (mChildren[i]->mCrc == crc) {
            return mChildren[i];
        }
    }
    return 0;
}

// Removed by the linker. Reconstructed from the weak constructor of d2a::VarFloat at 0x801EFAB8 and the strings of
// SimpleArray<d2a::VarFloat>::Create at 0x8087DAD0, which nothing else in this file uses;
// the name and body are not proven.
void D2A_Data::CreateAnims(unsigned int animNum) {
    mAnims.Create(animNum, MEMORY_TAG_8);
}

void D2A_Data::CalcLastFrame() {
    float maxFrame = 1.0f;
    for (unsigned int i = 0; i < mChildren.size(); ++i) {
        if (mChildren[i]->mType != PART_REFERENCE) {
            float frame = mChildren[i]->mEndFrame;
            if (maxFrame < frame) {
                maxFrame = frame;
            }
        }
    }
    mLastFrame = maxFrame;
}

} // namespace atn
