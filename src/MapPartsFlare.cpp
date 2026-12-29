#include "MapPartsFlare.h"

#include <stdlib.h>

#include "MemoryTag.h"

MapPartsFlare* MapPartsFlare::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsFlare(parent, type, csv);
    }
    return 0;
}

MapPartsFlare::MapPartsFlare(atn::Task* parent, int type, atn::CsvTab& csv) : MapPartsBase(parent, type) {
    int count = atoi(csv.GetNextCell());
    mFlare = new (MEMORY_TAG_6, "", "", 0) atn::LensFlare(1, count, atn::Vector3(0.0f, 0.0f, 0.0f), 30.0f);
    for (int i = 0; i < count; i++) {
        atn::LensFlare::Element& element = mFlare->mFlares[i];
        element.mType = atoi(csv.GetNextCell());
        element.mPosition = atof(csv.GetNextCell());
        element.mSize = atof(csv.GetNextCell());
        element.mColor.r = atof(csv.GetNextCell());
        element.mColor.g = atof(csv.GetNextCell());
        element.mColor.b = atof(csv.GetNextCell());
    }
}

MapPartsFlare::~MapPartsFlare() {
    delete mFlare;
}

bool MapPartsFlare::Query() {
    if (mFlare->IsLoading() != 0) {
        return false;
    }
    return IsChildTaskAllQueried();
}

void MapPartsFlare::Execute() {
    mFlare->Draw();
}

void MapPartsFlare::Draw() {}
