#pragma once
#ifndef MAPPARTSLOCATORSET_H
#define MAPPARTSLOCATORSET_H

#include "MapPartsBase.h"
#include "atn/AABB.h"
#include "atn/Csv.h"
#include "atn/LocatorFile.h"
#include "atn/Texture.h"
#include "atn/LH_Binary.h"
#include "atn/ModelBase.h"
#include "atn/ModelInstance.h"
#include "atn/SimpleArray.h"
#include "atn/static_string.h"
#include <boost/scoped_ptr.hpp>

class MapPartsArea;

// One building placed by a locator file, sizeof 0x90 (allocated in MapPartsLocatorSet::CreateBuildings, constructors
// 0x80490884 and 0x80490B0C). Class and method names (MapLocatorInstance, Query, Execute, Draw) are in
// LastWorld_tools.rso. The names of the members are descriptive, unless a comment says something else.
class MapLocatorInstance {
public:
    // The name is in LastWorld_tools.rso; it has more members there, their names are descriptive.
    struct Flag {
        unsigned int mIsHidden : 1;     // is not drawn
        unsigned int mDrawCount : 15;   // counted up by each Execute (0x80490E38)
        unsigned int mDrawOffset : 16;  // added to mDrawCount: new LOD only if the sum is a multiple of 8
    };

    MapLocatorInstance(const char* name, const atn::LocatorNode& locator);  // 0x80490884
    MapLocatorInstance(const char* name, const atn::LocatorEx& locator);  // 0x80490B0C

    bool Query();            // 0x80490DE8
    void Execute();          // 0x80490E38
    void Draw(int drawFlag);  // 0x80490EA0

    unsigned int GetNameCrc() const { return mNameCrc; }  // inlined in 0x8050FE48, name descriptive

    atn::ModelInstance mInstance;    // +0x00
    Flag mFlag;                      // +0x88
    unsigned int mNameCrc;           // +0x8C: crc32 of the name (MapTask::FindLocator)
};

// Buildings placed by a locator file (part type 4).
// sizeof 0x350 (allocation in 0x8049A018), primary vtable 0x807905D8.
class MapPartsLocatorSet : public MapPartsBase {
public:
    static MapPartsLocatorSet* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049A018

    MapPartsLocatorSet(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049A09C
    virtual ~MapPartsLocatorSet();                                      // slot 0, 0x8049A6B8
    virtual bool Query();                                               // slot 1, 0x8049A7D8
    virtual void Execute();                                             // slot 2, 0x8049AA1C
    virtual void Draw();                                                // slot 3, 0x8049AAFC
    virtual bool IsHideBirdView(const atn::Vector3& pos);               // slot 6, 0x8049B980
    virtual atn::AABB MakeBox(atn::AABBTree* tree);                     // slot 7, 0x8049AC18
    virtual void SetVisibleByName(unsigned int nameCrc, int visible);   // slot 9, 0x8049B880

    void CreateBuildings();  // 0x8049B1F0, name descriptive: reads mFile and creates the instances

    int GetModelFlags() const { return mModelFlags; }  // inlined in 0x803A68B8, the name is descriptive
    void SetModelFlags(int flags);     // 0x8049B72C
    void SetScene(atn::Scene* scene);  // 0x8049B780, name descriptive
    void SetAreaScenes(MapPartsArea* area);  // 0x8049B7CC, name descriptive: gives each building the scene of its area

    const char* GetName() const { return mName.c_str(); }  // inlined in MapTask, name descriptive
    // inlined in MapTask::FindLocator, name descriptive
    atn::SimpleArray<MapLocatorInstance*>& GetBuildings() { return mBuildings; }
    // Inlined in gmk::RotaryRoom::ListUnits and in the queries of MapLift and PassBoard, name descriptive.
    MapLocatorInstance* GetBuilding(int no) const { return mBuildings[no]; }
    int GetBuildingNum() const { return mBuildings.size(); }  // inlined in 0x80424AD4, signed there; name descriptive

private:
    atn::LH_Binary mFile;                                // +0x050
    float mHideY;                                        // +0x058: option HIDE_BIRDVIEW_Y
    atn::static_string<0x40, char> mName;                // +0x05C
    atn::static_string<0x40, char> mLightMapName;        // +0x09C: option LMAP
    atn::Texture mTexture;                     // +0x0DC
    int mModelFlags;                                     // +0x10C: 9, model attributes of the instances
    atn::ModelBase mOcclusionModel;                      // +0x110: merge_%s_occ.model
    boost::scoped_ptr<atn::ModelBase> mMergedModel;       // +0x324: merge_%s_loc.model
    atn::AABB mBox;                                      // +0x328: result of MakeBox
    int mParsed : 1;                                     // +0x340: set once mFile has been processed
    int mLightMapSet : 1;                                //         the instances know mTexture
    int mHideBirdView : 1;                               //         option HIDE_BIRDVIEW
    int mVisible : 1;                                    //         set by SetVisibleByName
    int mHasOcclusionModel : 1;
    int mHasMergedModel : 1;
    atn::SimpleArray<MapLocatorInstance*> mBuildings;              // +0x344: owned
};

#endif  // MAPPARTSLOCATORSET_H
