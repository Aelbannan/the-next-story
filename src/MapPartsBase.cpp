#include "MapPartsBase.h"

int MapPartsBase::HasCeiling() {
    return 0;
}

void MapPartsBase::SetVisibleByName(unsigned int nameCrc, int visible) {}

void MapPartsBase::ParseOption(atn::CsvTab& csv) {}

bool MapPartsBase::IsHideBirdView(const atn::Vector3& pos) {
    return false;
}

MapPartsBase::MapPartsBase(atn::Task* parent, int type) : atn::Task(parent) {
    mType = type;
    mNext = 0;
}

void MapPartsBase::LinkTail(MapPartsBase* tail) {
    MapPartsBase* node = this;
    while (node->mNext != 0) {
        node = node->mNext;
    }
    node->mNext = tail;
}

void MapPartsBase::SetNext(MapPartsBase* value) {
    mNext = value;
}

void MapPartsBase::SetMindows(atn::MindowsFolder* folder) {}
