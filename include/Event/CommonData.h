#pragma once
#ifndef EVENT_COMMONDATA_H
#define EVENT_COMMONDATA_H

#include "MapPartsCommon.h"
#include "atn/Task.h"

#include <new>

#include "std/basic_string.h"

namespace Event {

typedef std::string String;

class Sequence;
template <typename T>
class DataManager;

// One resource of a sequence, sizeof 0x18.
class CommonData {
public:
    // Inlined in every function that adds a resource (0x80576F74).
    CommonData(Sequence* owner, const char* name, int id) : mOwner(owner), mName(name), mId(id) {}

    virtual void load() = 0;
    virtual void release() = 0;
    virtual int check() const = 0;

    Sequence* GetOwner() { return mOwner; }  // weak at 0x8000EB84, the name is descriptive
    const String& GetName() const { return mName; }
    void SetName(const String& name) { mName = name; }  // inlined in ReadMotionName
    int GetId() const { return mId; }

    Sequence* mOwner;  // +0x04
    String mName;      // +0x08
    int mId;  // +0x14: number that event actions look this up by (0x8055A404 for Actor)
};

}  // namespace Event

#endif  // EVENT_COMMONDATA_H
