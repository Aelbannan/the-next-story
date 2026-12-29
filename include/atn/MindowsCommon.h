#pragma once
#ifndef ATN_MINDOWSCOMMON_H
#define ATN_MINDOWSCOMMON_H

#include <string.h>

namespace atn {

struct MindowsDrawParam {
    float mX;        // +0x00
    float mY;        // +0x04
    float mWidth;    // +0x08
    int mFirstRow;   // +0x0C
    int mLastRow;    // +0x10
    int mSelected;   // +0x14
    int mEditFlag;   // +0x18
};

// listener is the argument of the Add functions of MindowsFolder, valuePtr the address of the pointer to the value.
typedef void (*MindowsCallback)(void* listener, void* valuePtr);

class MindowsCommon {
public:
    inline MindowsCommon(MindowsCommon* parent, const char* name, int notifyFlag = 0) {
        if (name != mName) {
            memcpy(mName, name, strlen(name) + 1);
        }
        mNext = 0;
        mParent = parent;
        mNotifyFlag = notifyFlag;
        mListener = 0;
        mCallback = 0;
    }

    virtual ~MindowsCommon();
    virtual void ClearText();
    virtual void CommitText();
    virtual void Activate() = 0;
    virtual void Draw(const MindowsDrawParam* param, int indent, int* rowCounter) = 0;
    virtual int GetNodeCount() const;
    virtual MindowsCommon* FindByIndex(int index, int* counter);
    virtual bool RemoveChild(MindowsCommon* child);
    virtual bool IsFolder();
    virtual void SetListener(MindowsCallback callback, void* listener);

    // Inlined in the Draw functions, name descriptive.
    const char* GetName() const { return mName; }

    char mName[64];                  // +0x04
    MindowsCommon* mNext;            // +0x44
    MindowsCommon* mParent;          // +0x48
    int mNotifyFlag;                 // +0x4C
    void* mListener;                 // +0x50
    MindowsCallback mCallback;       // +0x54
};

}  // namespace atn

#endif  // ATN_MINDOWSCOMMON_H
