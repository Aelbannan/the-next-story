#include "MapPartsColliTree.h"

#include <string.h>

#include "MemoryTag.h"

MapPartsColliTree* MapPartsColliTree::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsColliTree(parent, type, csv);
    }
    return 0;
}

MapPartsColliTree::MapPartsColliTree(atn::Task* parent, int type, atn::CsvTab& csv)
    : MapPartsBase(parent, type) {
    const char* name = csv.GetNextCell();
    mTree.LoadRequest(name);
    if (strstr(name, "_bird.") != 0 || strcmp(csv.GetNextCell(), "BIRDVIEW") == 0) {
        mTree.SetFlags(atn::ColliBase::FLAG_BIRD_VIEW);
    }
}

bool MapPartsColliTree::Query() {
    if (mTree.IsLoading()) {
        return false;
    }
    mTree.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    return true;
}

int MapPartsColliTree::HasCeiling() {
    return (mTree.GetFlags() & atn::ColliBase::FLAG_BIRD_VIEW) != 0;
}
