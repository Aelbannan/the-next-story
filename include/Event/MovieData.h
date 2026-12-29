#pragma once
#ifndef EVENT_MOVIEDATA_H
#define EVENT_MOVIEDATA_H

#include "Event/CommonData.h"
#include "atn/VideoTHP.h"
#include "atn/static_string.h"

namespace Event {

class MovieTask : public atn::Task {
public:
    static MovieTask* SetTask(atn::Task* parent, const String& name);  // inlined in 0x80204690, named after other tasks
    MovieTask(atn::Task* parent, const String& name);
    virtual ~MovieTask();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    int mQueryWait;
    atn::VideoTHP* mVideo;
    atn::static_string<32, char> mName;
};

class MovieData : public CommonData {
public:
    MovieData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id), mObject(0) {}

    virtual void load();
    virtual void release();
    virtual int check() const;

    atn::VideoTHP* GetPlayer() const { return mObject->mVideo; }

private:
    MovieTask* mObject;
};

}  // namespace Event

#endif  // EVENT_MOVIEDATA_H
