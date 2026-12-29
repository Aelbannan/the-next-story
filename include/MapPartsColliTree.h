#pragma once
#ifndef MAPPARTSCOLLITREE_H
#define MAPPARTSCOLLITREE_H

#include "MapPartsBase.h"
#include "atn/ColliTree.h"
#include "atn/Csv.h"

class MapPartsColliTree : public MapPartsBase {
public:
    static MapPartsColliTree* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);

    MapPartsColliTree(atn::Task* parent, int type, atn::CsvTab& csv);
    virtual ~MapPartsColliTree() {}
    virtual bool Query();
    virtual int HasCeiling();

private:
    atn::ColliTree mTree; // +0x50
};

#endif  // MAPPARTSCOLLITREE_H
