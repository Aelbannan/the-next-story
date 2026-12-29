#pragma once
#ifndef MAPPARTSEFP_H
#define MAPPARTSEFP_H

#include "MapPartsBase.h"
#include "atn/Csv.h"
#include "atn/EfpFile.h"

namespace atn {
class ModelBase;
}

class MapPartsEfp : public MapPartsBase {
public:
    // Values of mPlayMode. Names from the texts of the attribute that sets it.
    enum { PLAY_MODE_ONCE = 0, PLAY_MODE_RANDOM = 1, PLAY_MODE_LOOP = 2 };
    static MapPartsEfp* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);

    MapPartsEfp(atn::Task* parent, int type, atn::CsvTab& csv);
    virtual ~MapPartsEfp();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

private:
    atn::EfpFile mEfp;             // +0x50
    const atn::ModelBase* mModel;  // +0x5C, passed on as the ModelBase argument of PlayEfp
    int mPlayMode;                 // +0x60, PLAY_MODE_
    int mRandomRange;              // +0x64
    int mPlayed;                   // +0x68
    int mUnk6C;                    // +0x6C, sizeof(MapPartsEfp) == 0x70, never used
};

#endif  // MAPPARTSEFP_H
