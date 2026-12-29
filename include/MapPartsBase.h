#pragma once
#ifndef MAPPARTSBASE_H
#define MAPPARTSBASE_H

#include "MapPartsCommon.h"
#include "atn/AABB.h"
#include "atn/Task.h"

namespace atn {
class AABBTree;
class CsvTab;
class MindowsFolder;
}  // namespace atn

// Part of a map, created from one line of the map file (0x80496B3C) and owned by MapTask. sizeof 0x50.
class MapPartsBase : public atn::Task {
public:
    // Values of GetType. Names from the classes that CreatePart makes.
    enum {
        TYPE_MODEL = 0,
        TYPE_OCEAN = 1,        // only in CreatePart: the part itself has TYPE_MODEL
        TYPE_COLLI_TREE = 2,
        TYPE_EFP = 3,
        TYPE_LOCATOR_SET = 4,
        TYPE_GIMMICK_LOC = 5,
        TYPE_AREA = 6,
        TYPE_FLARE = 7
    };
    MapPartsBase(atn::Task* parent, int type);
    virtual ~MapPartsBase() {}

    // Adds the entries of the part to the debug menu.
    // The names of the slots are descriptive.
    virtual void SetMindows(atn::MindowsFolder* folder);    // 0x8049641C
    // True if the part has to be hidden in the bird view at this height.
    virtual bool IsHideBirdView(const atn::Vector3& pos);   // 0x8049639C
    // Bounding box of the part; the base version returns the empty box (1e16, -1e16).
    virtual atn::AABB MakeBox(atn::AABBTree* tree) {        // 0x8042488C
        atn::AABB box;
        box.mMin = atn::Vector3(1e16f, 1e16f, 1e16f);
        box.mMax = atn::Vector3(-1e16f, -1e16f, -1e16f);
        return box;
    }
    // Reads the options that follow the file name.
    virtual void ParseOption(atn::CsvTab& csv);             // 0x80496398
    // Shows or hides the part if the crc32 is that of its name or of "<all>".
    virtual void SetVisibleByName(unsigned int nameCrc, int visible);  // 0x80496394
    virtual int HasCeiling();                               // 0x8049638C, name descriptive, from MapTask::mHasCeiling

    void LinkTail(MapPartsBase* tail);
    void SetNext(MapPartsBase* value);

    int GetType() const { return mType; }              // inlined in MapTask, name descriptive
    MapPartsBase* GetNext() const { return mNext; }     // inlined in MapTask, name descriptive

protected:
    int mType;              // +0x48, part type
    MapPartsBase* mNext; // +0x4C, next part of the map
};

#endif  // MAPPARTSBASE_H
