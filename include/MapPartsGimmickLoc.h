#pragma once
#ifndef MAPPARTSGIMMICKLOC_H
#define MAPPARTSGIMMICKLOC_H

#include "MapPartsBase.h"
#include "atn/Csv.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/Matrix3x4.h"
#include "atn/MatrixUtil.h"
#include "atn/Texture.h"
#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"
#include "gmk/SwingObject.h"

namespace atn {
class Scene;
}

class MapPartsArea;

// Placement of the gimmicks and swinging objects of a map (part type 5).
// sizeof 0x138 (allocation in MapPartsGimmickLoc::SetTask), primary vtable 0x80790560.
// The names of the members are descriptive, unless a comment says something else.
class MapPartsGimmickLoc : public MapPartsBase {
public:
    // Background effect, sizeof 0xA0, constructor 0x804997E4, destructor 0x8049707C.
    // The name is in the RSO, also for the elements of an atn::SimpleArray.
    class BeInfo {
    public:
        // Bit of mFlags. The name is descriptive.
        enum {
            FLAG_REFLECT = 1  // sets eff::NB_EMIT::FLAG_REFLECT
        };
        // 0x80498354
        void UpdateMatrix() {
            mMatrix = atn::TransMatrix(mPosition);
            mMatrix.Rotate(mRotation);
        }

        atn::EffFile mFile;                  // +0x00
        atn::static_string<0x20, char> mName;  // +0x0C: name of the effect
        atn::Vector3 mPosition;       // +0x2C
        atn::Vector3 mRotation;       // +0x38: radians
        float mScale;                 // +0x44
        atn::Matrix3x4 mMatrix;       // +0x48
        atn::Color mColor;            // +0x78: from the AreaEffConfig of its area
        int mMode;                    // +0x88: 0 starts the effect once, 1 again and again
        int mFrames;                  // +0x8C: frames until the next start (mode 1), skipped at the start (mode 0)
        int mInterval;                // +0x90: random part of mFrames, limit of the first mWait (0x80499B9C)
        float mScaleRange;            // +0x94: the scale changes by up to this
        int mWait;                    // +0x98: frames left until the effect starts
        unsigned int mFlags;          // +0x9C: bit 0 sets FLAG_REFLECT of the effects
    };

    static MapPartsGimmickLoc* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x80496EE8

    MapPartsGimmickLoc(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x80496F6C
    virtual ~MapPartsGimmickLoc();                                      // slot 0, 0x804970D4
    virtual bool Query();                                               // slot 1, 0x80497374
    virtual void Execute();                                             // slot 2, 0x80497874
    virtual void Draw();                                                // slot 3, 0x80498574
    virtual bool IsHideBirdView(const atn::Vector3& pos);               // slot 6, 0x80499FE4
    virtual void ParseOption(atn::CsvTab& csv);                         // slot 8, 0x80497248
    virtual void SetVisibleByName(unsigned int nameCrc, int visible);   // slot 9, 0x80499E14

    // 0x8049982C: gives the effects the colour of their area. Named in LastWorld_tools.rso.
    void SetAreaEffConfig();
    void CreateGimmicks();  // 0x804985E4, name descriptive: creates the objects of mFile
    // 0x8049994C, name descriptive: moves the effects, then turns them around the origin.
    void MoveEffects(const atn::Vector3& offset, const atn::Vector3& rotation);
    void Start();                            // 0x80499B9C: starts the effects, name descriptive
    void Stop();                             // 0x80499C48: removes the effects, name descriptive
    void SetScene(atn::Scene* scene);        // 0x80499CCC, name descriptive: sets the scene of all children and swings
    void SetAreaScenes(MapPartsArea* areas);  // 0x80499D60, name descriptive: sets the scene of the area of each swing

    const char* GetFileName() const { return mFile.GetName(); }  // inlined in MapTask::SetPartsScenes, name descriptive
    const atn::LH_Binary& GetFile() const { return mFile; }      // inlined in gmk::MapLift::Query, name descriptive

private:
    int mQueryState;                         // +0x050: 0, step of Query
    int mActive;                             // +0x054: 1 before the effects start, 2 afterwards, 0 without effects
    atn::LH_Binary mFile;                    // +0x058
    atn::SimpleArray<BeInfo> mBeInfos;       // +0x060
    atn::SimpleArray<gmk::SwingObjectInstance*> mSwings;  // +0x068: owned
    atn::static_string<0x80, char> mName;    // +0x070: texture name from the file
    atn::Texture mTexture;         // +0x0F0
    bool mVisible;                  // +0x120: 1
    bool mHideBirdView;             // +0x121: option HIDE_BIRDVIEW
    atn::Vector3 mPosition;                  // +0x124: option POSITION
    float mHideY;                            // +0x130: option HIDE_BIRDVIEW_Y, 1e16 by default
};

#endif  // MAPPARTSGIMMICKLOC_H
