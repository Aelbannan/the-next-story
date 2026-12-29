#pragma once
#ifndef MAPPARTSFLARE_H
#define MAPPARTSFLARE_H

#include "MapPartsBase.h"
#include "atn/Csv.h"
#include "atn/LensFlare.h"

// Lens flare of a map (TYPE_FLARE). sizeof 0x58 (allocation in 0x80496C3C), primary vtable 0x807903F0.
class MapPartsFlare : public MapPartsBase {
public:
    static MapPartsFlare* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x80496C3C

    MapPartsFlare(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x80496CC0
    virtual ~MapPartsFlare();                                      // slot 0, 0x80496E00
    virtual bool Query();                                          // slot 1, 0x80496E94
    virtual void Execute();                                        // slot 2, 0x80496EDC
    virtual void Draw();                                           // slot 3, 0x80496EE4, empty

private:
    atn::LensFlare* mFlare;  // +0x50, owned
};

#endif  // MAPPARTSFLARE_H
