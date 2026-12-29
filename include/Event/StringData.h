#pragma once
#ifndef EVENT_STRINGDATA_H
#define EVENT_STRINGDATA_H

#include "Event/CommonData.h"

namespace Event {
class StringData : public CommonData {
public:
    StringData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id) {}

    virtual int check() const;
    virtual void release();
    virtual void load();
};
}  // namespace Event

#endif  // EVENT_STRINGDATA_H
