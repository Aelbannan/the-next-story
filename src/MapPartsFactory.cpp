// Creates the parts of a map. The name of the file is descriptive.
#include "MapPartsFactory.h"

#include "MapPartsArea.h"
#include "MapPartsBase.h"
#include "MapPartsColliTree.h"
#include "MapPartsEfp.h"
#include "MapPartsFlare.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsLocatorSet.h"
#include "MapPartsModel.h"
#include "MapPartsOcean.h"

#include <string.h>

int GetPartType(const char* cell) {
    if (!strcmp(cell, "MODEL")) {
        return MapPartsBase::TYPE_MODEL;
    }
    if (!strcmp(cell, "COLLI_TREE")) {
        return MapPartsBase::TYPE_COLLI_TREE;
    }
    if (!strcmp(cell, "EFP")) {
        return MapPartsBase::TYPE_EFP;
    }
    if (!strcmp(cell, "LOCATORS")) {
        return MapPartsBase::TYPE_LOCATOR_SET;
    }
    if (!strcmp(cell, "GIMMICK_LOC")) {
        return MapPartsBase::TYPE_GIMMICK_LOC;
    }
    if (!strcmp(cell, "AREAFILE")) {
        return MapPartsBase::TYPE_AREA;
    }
    if (!strcmp(cell, "LENSFLARE")) {
        return MapPartsBase::TYPE_FLARE;
    }
    if (!strcmp(cell, "OCEAN")) {
        return MapPartsBase::TYPE_OCEAN;
    }
    return -1;
}

MapPartsBase* CreatePart(atn::Task* parent, const char* cell, atn::CsvTab& csv) {
    switch (GetPartType(cell)) {
        case MapPartsBase::TYPE_MODEL:
            return MapPartsModel::SetTask(parent, MapPartsBase::TYPE_MODEL, csv);
        case MapPartsBase::TYPE_COLLI_TREE:
            return MapPartsColliTree::SetTask(parent, MapPartsBase::TYPE_COLLI_TREE, csv);
        case MapPartsBase::TYPE_EFP:
            return MapPartsEfp::SetTask(parent, MapPartsBase::TYPE_EFP, csv);
        case MapPartsBase::TYPE_LOCATOR_SET:
            return MapPartsLocatorSet::SetTask(parent, MapPartsBase::TYPE_LOCATOR_SET, csv);
        case MapPartsBase::TYPE_GIMMICK_LOC:
            return MapPartsGimmickLoc::SetTask(parent, MapPartsBase::TYPE_GIMMICK_LOC, csv);
        case MapPartsBase::TYPE_AREA:
            return MapPartsArea::SetTask(parent, MapPartsBase::TYPE_AREA, csv);
        case MapPartsBase::TYPE_FLARE:
            return MapPartsFlare::SetTask(parent, MapPartsBase::TYPE_FLARE, csv);
        case MapPartsBase::TYPE_OCEAN:
            return MapPartsOcean::SetTask(parent, MapPartsBase::TYPE_MODEL, csv);
    }
    return 0;
}
