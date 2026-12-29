#pragma once
#ifndef ATN_MINDOWSFOLDER_H
#define ATN_MINDOWSFOLDER_H

#include "atn/MindowsCommon.h"

namespace atn {

class Color;
class Vector2;
class Vector3;
class Vector4;

class MindowsFolder : public MindowsCommon {
public:
    inline MindowsFolder(MindowsCommon* parent, const char* name) : MindowsCommon(parent, name, 1) {
        mFirstChild = 0;
        mLastChild = 0;
        mOpen = 0;
    }

    virtual ~MindowsFolder();
    virtual void Activate();
    virtual void Draw(const MindowsDrawParam* param, int indent, int* rowCounter);
    virtual int GetNodeCount() const;
    virtual MindowsCommon* FindByIndex(int index, int* counter);
    virtual bool RemoveChild(MindowsCommon* child);
    virtual bool IsFolder() { return true; }

    // Each call adds one entry that edits *value. The callback runs after a change; it may be 0.
    // Names from LastWorld_tools.rso, except AddUInt, AddVector2, AddVector4 and AddColorRGBA, which are
    // formed like the others.
    MindowsFolder* AddFolder(const char* name);  // 0x8008937C
    void AddInt(const char* name, int* value, int min, int max, int step, MindowsCallback callback,
                void* listener);  // 0x800874C8
    void AddUInt(const char* name, unsigned int* value, unsigned int min, unsigned int max, unsigned int step,
                 MindowsCallback callback, void* listener);  // 0x800875F8
    void AddFloat(const char* name, float* value, float min, float max, float step, MindowsCallback callback,
                  void* listener);  // 0x8008771C
    void AddRadian(const char* name, float* value, float min, float max, float step, MindowsCallback callback,
                   void* listener);  // 0x80087858
    void AddBool(const char* name, int* value, MindowsCallback callback, void* listener);  // 0x80087994
    void AddFlag(const char* name, unsigned int* value, unsigned int mask, MindowsCallback callback,
                 void* listener);  // 0x80087AA0
    void AddVector2(const char* name, Vector2* value, float min, float max, float step, MindowsCallback callback,
                    void* listener);  // 0x80087BB4
    void AddVector3(const char* name, Vector3* value, float min, float max, float step, MindowsCallback callback,
                    void* listener);  // 0x80087E9C
    void AddVector4(const char* name, Vector4* value, float min, float max, float step, MindowsCallback callback,
                    void* listener);  // 0x8008826C
    void AddVector3Radian(const char* name, Vector3* value, float min, float max, float step,
                          MindowsCallback callback, void* listener);  // 0x80088724
    void AddColorRGBA(const char* name, Color* value, float min, float max, float step, MindowsCallback callback,
                      void* listener);  // 0x80088AF4
    void AddColorRGB(const char* name, Color* value, float min, float max, float step, MindowsCallback callback,
                     void* listener);  // 0x80088FAC

    MindowsCommon* mFirstChild;  // +0x58
    MindowsCommon* mLastChild;   // +0x5C
    int mOpen;                   // +0x60
};

}  // namespace atn

#endif  // ATN_MINDOWSFOLDER_H
