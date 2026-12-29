#pragma once
#ifndef ATN_SIMPLEVECTOR_H
#define ATN_SIMPLEVECTOR_H

#include "MemoryTag.h"

namespace atn {

// Names from LastWorld_tools.rso: size__Q23atn16SimpleVectorBaseCFv,
// empty__Q23atn16SimpleVectorBaseCFv, atn::SimpleVector<T>.
class SimpleVectorBase {
public:
    SimpleVectorBase() : size_(0), mCapacity(0) {}
    unsigned int size() const { return size_; }
    bool empty() const { return size_ == 0; }

protected:
    unsigned int size_;      // +0x00, name in an assert text of LastWorld_tools.rso
    unsigned int mCapacity;  // +0x04
};

// Owning growable array, sizeof 0xC. The destructor only frees the storage (0x803EE124).
template <typename T>
class SimpleVector : public SimpleVectorBase {
public:
    SimpleVector() : mData(0) {}
    // Inlined in db::MapEnvSe::MapEnvSe and db::ItemRare::ItemRare.
    explicit SimpleVector(unsigned int capacity) : mData(0) {
        resize(capacity);
        size_ = 0;
    }
    // Inlined in Event::ActionActorPose::Notify.
    SimpleVector(const SimpleVector& other) : mData(0) {
        resize(other.size());
        for (unsigned int i = 0; i < size_; i++) {
            mData[i] = other[i];
        }
    }
    ~SimpleVector() {
        if (mData != 0) {
            delete[] mData;
        }
    }

    // Both are inlined in atn::D2A_Texture and atn::D2A_Message (0x801F9F00); the names follow the standard library.
    // The name is not used in the game; the text of the call at 0x80148340 is in its string pool.
    void reserve(unsigned int capacity, MemoryTag tag = MEMORY_TAG_0, const char* = 0) {
        if (mCapacity <= capacity) {
            T* data = new (tag, "", "", 0) T[capacity];
            if (mData != 0) {
                unsigned int count = capacity > size_ ? size_ : capacity;
                for (unsigned int i = 0; i < count; ++i) {
                    data[i] = mData[i];
                }
                delete[] mData;
            }
            mData = data;
            mCapacity = capacity;
        }
    }
    // Both are inlined in Event::PoseData::CreateElements; the name resize follows the standard library.
    void resize(unsigned int size, MemoryTag tag = MEMORY_TAG_0, const char* = 0) {
        T* data = size != 0 ? new (tag, "", "", 0) T[size] : 0;
        if (mData != 0) {
            unsigned int count = size > size_ ? size_ : size;
            for (unsigned int i = 0; i < count; ++i) {
                data[i] = mData[i];
            }
            delete[] mData;
        }
        mData = data;
        size_ = size;
        mCapacity = size;
    }
    // Inlined in CharaTask::SetPathPoints.
    SimpleVector& operator=(const SimpleVector& other) {
        clear();
        resize(other.size());
        for (unsigned int i = 0; i < size_; i++) {
            mData[i] = other[i];
        }
        return *this;
    }
    void push_back(const T& value) {
        if (mData == 0 || mCapacity == 0) {
            reserve(8);
        } else if (size_ >= mCapacity) {
            reserve(size_ * 2);
        }
        mData[size_] = value;
        size_++;
    }

    // Inlined at 0x802B9E0C; the name follows the standard library.
    void clear() {
        size_ = 0;
        mCapacity = 0;
        if (mData != 0) {
            delete[] mData;
            mData = 0;
        }
    }

    T* GetData() { return mData; }
    const T* GetData() const { return mData; }
    // Inlined in GameTask::Execute; the names follow the standard library.
    T* begin() { return mData; }
    T* end() { return mData + size_; }
    const T* begin() const { return mData; }
    const T* end() const { return mData + size_; }
    // Returns the element behind the erased ones, as the function below. The result is not used in GameTask::Execute,
    // but the index has a register of its own there, next to that of the loop.
    T* erase(T* first, T* last) {
        if (first == last) {
            return last;
        }
        unsigned int index = first - begin();
        unsigned int count = last - first;
        for (unsigned int i = index; i < size_ - count; i++) {
            mData[i] = mData[i + count];
        }
        size_ -= count;
        return &mData[index];
    }
    // Inlined in atn::d2a::VarManager (0x801FE89C). The name is in LastWorld_tools.rso. Its compiled copy shows that
    // end() is written twice and that the index is taken from the member.
    // Returns the element behind the erased one (0x80239DAC).
    T* erase(T* position) {
        if (position == end()) {
            return end();
        }
        unsigned int index = position - mData;
        for (unsigned int i = index; i < size_ - 1; i++) {
            mData[i] = mData[i + 1];
        }
        size_--;
        return &mData[index];
    }
    // Like erase, but the end and the storage are read into variables. Inferred: only the registers of the second call in
    // EffectManager::UpdateEfpInfo show it (0x8023B58C), with erase they differ. The name is descriptive.
    T* remove(T* position) {
        T* last = end();
        if (position == last) {
            return last;
        }
        unsigned int index = position - mData;
        for (unsigned int i = index; i < size_ - 1; i++) {
            mData[i] = mData[i + 1];
        }
        T* data = mData;
        size_--;
        return data + index;
    }

    // Keeps the memory. Inlined in RenderManager::Render; the name is descriptive.
    void erase_all() { size_ = 0; }

    T& operator[](int index) { return mData[index]; }
    const T& operator[](int index) const { return mData[index]; }

private:
    T* mData;  // +0x08
};

}  // namespace atn

#endif  // ATN_SIMPLEVECTOR_H
