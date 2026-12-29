#pragma once
#ifndef ATN_SIMPLEARRAY_H
#define ATN_SIMPLEARRAY_H

#include "MemoryTag.h"

namespace atn {

// Names from LastWorld_tools.rso: size__Q23atn15SimpleArrayBaseCFv, atn::SimpleArray<T>.
class SimpleArrayBase {
public:
    SimpleArrayBase() : mSize(0) {}
    unsigned int size() const { return mSize; }

protected:
    unsigned int mSize;  // +0x00
};

// Owning array, sizeof 8. The destructor frees with delete[], then clears both words (0x80183B2C).
template <typename T>
class SimpleArray : public SimpleArrayBase {
public:
    SimpleArray() : mData(0) {}
    // Inlined in std::vector<AreaEffConfig::Info>::push_back and CoverageMap::CoverageMap; the loop is not that
    // of operator= (0x8051421C).
    SimpleArray(const SimpleArray& other) : mData(0) {
        Create(other.size(), MEMORY_TAG_0);
        for (unsigned int i = 0; i < mSize; i++) {
            mData[i] = other[i];
        }
    }
    ~SimpleArray() { Destroy(); }

    void Destroy() {
        if (mData != 0) {
            delete[] mData;
        }
        mData = 0;
        mSize = 0;
    }

    // Inlined twice in ColliAttrManager::CreateColliAttrListFromMapID; the old elements are not kept. The name is
    // descriptive. The version without a tag is a function of its own at 0x8035FC10.
    void Create(unsigned int size) { Create(size, MEMORY_TAG_0, ""); }
    void Create(unsigned int size, MemoryTag tag) { Create(size, tag, ""); }

    // The same with a tag; the name of the array is not used in the game. 0x803C8810 for int.
    void Create(unsigned int size, MemoryTag tag, const char* name) {
        if (mData != 0) {
            delete[] mData;
        }
        mSize = size;
        if (mSize != 0) {
            mData = new (tag, "", "", 0) T[mSize];
        } else {
            mData = 0;
        }
    }

    // Keeps the elements that fit. 0x803CA014 for int; the name is descriptive.
    void Resize(unsigned int size, MemoryTag tag, const char* name) {
        if (size != mSize) {
            T* oldData = mData;
            unsigned int oldSize = mSize;
            mSize = size;
            if (mSize != 0) {
                mData = new (tag, "", "", 0) T[mSize];
                if (oldData != 0 && oldSize != 0) {
                    for (unsigned int i = 0; i < (oldSize < mSize ? oldSize : mSize); i++) {
                        mData[i] = oldData[i];
                    }
                }
            } else {
                mData = 0;
            }
            if (oldData != 0) {
                delete[] oldData;
            }
        }
    }

    // Copies the elements; inlined in the copies of SimpleArray<gs::NpcSetPoint>::Resize.
    SimpleArray& operator=(const SimpleArray& other) {
        Create(other.size(), MEMORY_TAG_0);
        for (unsigned int i = 0; i < mSize; i++) {
            mData[i] = other[i];
        }
        return *this;
    }

    const T* GetData() const { return mData; }
    T* GetData() { return mData; }  // 0x803C7D18 where it is not inlined; the name is descriptive

    T& operator[](unsigned int index) { return mData[index]; }
    const T& operator[](unsigned int index) const { return mData[index]; }

private:
    T* mData;  // +0x04
};

}  // namespace atn

#endif  // ATN_SIMPLEARRAY_H
