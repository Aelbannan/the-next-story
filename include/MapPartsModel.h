#pragma once
#ifndef MAPPARTSMODEL_H
#define MAPPARTSMODEL_H

#include "MapPartsBase.h"
#include "atn/AABB.h"
#include "atn/Csv.h"
#include "atn/Model.h"

// Model of a map (TYPE_MODEL and default). sizeof 0x450 (allocation in 0x8049B9B8),
// primary vtable 0x80790630.
class MapPartsModel : public MapPartsBase {
public:
    static MapPartsModel* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049B9B8

    MapPartsModel(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049BAAC, inlined in Create
    virtual ~MapPartsModel();                                      // slot 0, 0x8049C350
    virtual bool Query();                                          // slot 1, 0x8049C3C0
    virtual void Execute();                                        // slot 2, 0x8049C454, empty
    virtual void Draw();                                           // slot 3, 0x8049C458
    virtual bool IsHideBirdView(const atn::Vector3& pos);          // slot 6, 0x8049C8A8
    virtual atn::AABB MakeBox(atn::AABBTree* tree);                // slot 7, 0x8049C688
    virtual void ParseOption(atn::CsvTab& csv);                    // slot 8, 0x8049BB4C
    virtual void SetVisibleByName(unsigned int nameCrc, int visible);  // slot 9, 0x8049C7AC

    atn::Model& GetModel() { return mModel; }  // inlined in MapTask, name descriptive

protected:
    atn::Model mModel;   // +0x050
    int mHideBirdView;   // +0x420: options HIDE_BIRDVIEW and HIDE_BIRDVIEW_Y
    float mHideY;        // +0x424: 1e16 if no height was given
    int mCenterCamera;   // +0x428: option CENTER_CAMERA, the model follows the point the camera looks at
    int mHasBox;         // +0x42C: option BOX, drawn only while that point is inside mBox
    atn::AABB mBox;      // +0x430
    int mVisible;        // +0x448: 1, set by SetVisibleByName
};

#endif  // MAPPARTSMODEL_H
