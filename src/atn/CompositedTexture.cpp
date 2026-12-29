#include "atn/CompositedTexture.h"

#include "MemoryTag.h"
#include "atn/CompositedTextureHandle.h"
#include "atn/Crc.h"

#include <float.h>
#include <math.h>

namespace atn {

CompositedTexture::Key::Key(const char* name, const CompositeIntensityTintMulti::Mask* masks, int maskNum) {
    mName = crc32(name);
    mMaskNum = maskNum;
    for (int i = 0; i < maskNum; i++) {
        mMasks[i].mName = crc32(masks[i].mName);
        for (int j = 0; j < 3; j++) {
            mMasks[i].mColors[j] = masks[i].mColors[j];
            mMasks[i].mEnabled[j] = masks[i].mEnabled[j];
        }
    }
}

bool CompositedTexture::Key::operator==(const Key& other) const {
    if (mName == other.mName && mMaskNum == other.mMaskNum) {
        bool isEqual = true;
        for (int i = 0; i < mMaskNum; i++) {
            isEqual = isEqual && mMasks[i].mName == other.mMasks[i].mName;
            for (int j = 0; j < 3; j++) {
                isEqual = isEqual && mMasks[i].mEnabled[j] == other.mMasks[i].mEnabled[j];
                if (other.mMasks[i].mEnabled[j]) {
                    isEqual = isEqual && fabsf(mMasks[i].mColors[j].r - other.mMasks[i].mColors[j].r) < FLT_EPSILON;
                    isEqual = isEqual && fabsf(mMasks[i].mColors[j].g - other.mMasks[i].mColors[j].g) < FLT_EPSILON;
                    isEqual = isEqual && fabsf(mMasks[i].mColors[j].b - other.mMasks[i].mColors[j].b) < FLT_EPSILON;
                    isEqual = isEqual && fabsf(mMasks[i].mColors[j].a - other.mMasks[i].mColors[j].a) < FLT_EPSILON;
                }
            }
        }
        return isEqual;
    }
    return false;
}

void CompositedTexture::AddReference() {
    mReferenceNum++;
}

void CompositedTexture::Release() {
    if (--mReferenceNum == 0) {
        CompositedTextureList::GetInstance()->DeleteUnused();
    }
}

CompositedTexture* CompositedTextureList::Find(const char* name, const CompositeIntensityTintMulti::Mask* masks,
                                               int maskNum) {
    CompositedTexture::Key key(name, masks, maskNum);
    std::list<CompositedTexture*>::iterator end = mTextures.end();
    for (std::list<CompositedTexture*>::iterator it = mTextures.begin(); it != end; ++it) {
        if ((*it)->mKey == key) {
            return *it;
        }
    }
    return 0;
}

CompositedTexture* CompositedTextureList::Create(const char* name, const CompositeIntensityTintMulti::Mask* masks,
                                                 int maskNum) {
    CompositedTexture* texture = new (MEMORY_TAG_6, "", "", 0) CompositedTexture(name, masks, maskNum);
    mTextures.push_back(texture);
    return texture;
}

}  // namespace atn
