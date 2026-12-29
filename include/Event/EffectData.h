#pragma once
#ifndef EVENT_EFFECTDATA_H
#define EVENT_EFFECTDATA_H

#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "Event/CommonData.h"

namespace Event {

class EffectData : public CommonData {
public:
    // Values of mType, named after the ends of the file names.
    enum { TYPE_NONE = 0, TYPE_EFP = 1, TYPE_EFF = 2 };
    EffectData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id), mType(TYPE_NONE) { mEfp = 0; }

    virtual void load();
    virtual void release();
    virtual int check() const;

    atn::EfpFile* GetEfp() const { return mEfp; }
    atn::EffFile* GetEff() const { return mEff; }
    int GetType() const { return mType; }

private:
    union {
        atn::EfpFile* mEfp; // mType 1, ".efp"
        atn::EffFile* mEff; // mType 2, ".eff"
    };
    int mType;
};

}  // namespace Event

#endif  // EVENT_EFFECTDATA_H
