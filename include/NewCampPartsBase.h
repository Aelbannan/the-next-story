#pragma once
#ifndef NEWCAMPPARTSBASE_H
#define NEWCAMPPARTSBASE_H

#include "MapPartsLocatorSet.h"
#include "boost/scoped_array.hpp"
#include "atn/LH_Xsca.h"
#include "atn/Matrix3x4.h"
#include "atn/Motion.h"
#include "atn/MotionBuffer.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "std/basic_string.h"
#include <string.h>

class CharaStatus;
class MapTask;
class NewCampTask;

namespace atn {
class D2A_Task;
struct D2ARect;
template <int VAR_MAX, int TEXT_MAX>
class D2A_TaskInstanceBase;
class MindowsFolder;
class D3Anime;
class D3AnimeInstance;
class ModelBase;
}  // namespace atn

// Own members end at 0xD4. Constructor 0x8050F940, destructor 0x8050FA80, vtable 0x807932B8.
// One page of the camp menu; NewCampTask owns the pages. The method names are descriptive or numbered by slot.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members without another source are descriptive.
class NewCampPartsBase : public atn::Task {
public:
    // One layout of the screen, sizeof 0x40.
    struct LayoutPart {
        // Weak at 0x801D082C.
        LayoutPart() : mAnime(0), mLocator(0), mShowWithPage(false) {
            mBaseMatrix.SetIdentity();
            mIsInstance = 0;
        }

        // Inlined everywhere; the names are descriptive.
        atn::D3Anime* GetAnime() const { return mAnime; }  // inlined in 0x80515958, name descriptive
        MapLocatorInstance* GetLocator() const { return mLocator; }  // inlined in 0x80517A60, name descriptive
        atn::ModelInstance* GetInstance() { return mLocator != 0 ? &mLocator->mInstance : 0; }
        // The same in CosEditProtector::DrawContents and NewCampPartsBase::UpdatePartMotion, where null comes first.
        atn::ModelInstance* FindInstance() {
            if (mLocator == 0) {
                return 0;
            }
            return &mLocator->mInstance;
        }
        // The same for the pages. Inlined in NewCampPartsOption::Draw, where the test loads +0x08 again although the
        // value of FindModel() is still there: it reads through a const method, the result does not. The functions of
        // NewCampPartsBase itself need FindInstance(). The name is descriptive.
        atn::ModelInstance* FindLocatorInstance() {
            if (GetLocator() == 0) {
                return 0;
            }
            return &mLocator->mInstance;
        }
        atn::ModelBase* GetModel() {
            if (mLocator != 0) {
                return &mLocator->mInstance.mEntry->mModel;
            }
            return 0;
        }
        // The same in NewCampPartsBase::SetPartRotation and SetAnimePlace, where null comes first.
        atn::ModelBase* FindModel() {
            if (mLocator == 0) {
                return 0;
            }
            return &mLocator->mInstance.mEntry->mModel;
        }

        // The second one if +0x04 is 1 (0x80510568).
        union {
            atn::D3Anime* mAnime;
            atn::D3AnimeInstance* mAnimeInstance;
        };                                     // +0x00
        short mIsInstance;                     // +0x04, the anime is an instance
        MapLocatorInstance* mLocator;  // +0x08, found by its name in the map (NewCampPartsBase::PlacePartByName)
        atn::Matrix3x4 mBaseMatrix;            // +0x0C, matrix of the locator
        bool mShowWithPage;                    // +0x3C, only shown on its own page
    };

    // Names of one LayoutPart, sizeof 0xC (0x8050FB3C, 0x8050FE48).
    struct PartName {
        const char* mName;   // +0x00, name of the building
        const char* mFilename;  // +0x04, file of the layout, may be ""
        bool mShowWithPage;  // +0x08, copied to LayoutPart::mShowWithPage
    };

    // Motion of the building of a part, sizeof 0x54, constructor 0x801D087C. The type name is descriptive.
    struct PartMotion {
        PartMotion() : mFrame(-1.0f) {
            memset(mLastFrames, 0, sizeof(mLastFrames));
            mNodeCrc = 0;
        }

        // Inlined in CosEditProtector::DrawContents; the name is descriptive.
        bool IsFinished() const {
            if (mMotion.IsLoaded() && mFrame < mMotion.GetLastFrame()) {
                return false;
            }
            return true;
        }

        atn::Motion mMotion;       // +0x00, atn::Motion of the part
        unsigned int mNodeCrc;     // +0x0C, CRC of MotionName::mNodeName
        atn::MotionBuffer mPose;   // +0x10
        short mLastFrames[9];      // +0x3C, last frames, passed to atn::Motion::CalcNodeByCrc
        float mFrame;              // +0x50
    };

    // Names of one PartMotion, sizeof 0x8 (0x8050FC08).
    struct MotionName {
        const char* mNodeName;  // +0x00
        const char* mFilename;  // +0x04, file of the motion, may be ""
    };

    static NewCampPartsBase* SetTask(NewCampTask* parent);  // removed by the linker

    explicit NewCampPartsBase(NewCampTask* parent);
    virtual ~NewCampPartsBase();                            // slot 0, 0x8050FA80
    virtual bool Query();                                   // slot 1, 0x80510080
    virtual void Execute();                                 // slot 2, 0x805100FC
    virtual void Draw();                                    // slot 3, 0x80510CB4
    // The names of slots 5 to 22 are descriptive.
    virtual void SetMap(MapTask*) {}                        // slot 5, 0x801CFC44
    virtual void SetupLayouts();                            // slot 6, 0x80512028
    virtual void Open() {}                                  // slot 7, 0x801CFC40
    virtual void Close() {}                                 // slot 8, 0x801CFC3C
    virtual void ExecutePage();                             // slot 9, 0x80512024
    virtual void EnterPage() {}                             // slot 10, 0x801CFC38
    virtual void ChangeState(int value);                    // slot 11, 0x8051201C
    virtual int CanClose() { return mCanClose; }               // slot 12, 0x801CFC30
    virtual void SetLayoutVisible(int visible);             // slot 13, 0x8051120C
    virtual void SetMindows(atn::MindowsFolder* folder);    // slot 14, 0x805112FC
    virtual void ResetMaterialSet();                        // slot 15, 0x80511718
    virtual void ResetFrameOn();                            // slot 16, 0x805117C0
    virtual int IsLoading() { return 0; }                   // slot 17, 0x801CFC28
    virtual void PlacePartModel(LayoutPart* part, atn::ModelBase* model, const char* locator);  // slot 18, 0x80510130
    virtual void PlacePart(LayoutPart* part, const char* locator);  // slot 19, 0x80510100
    virtual void SetPartRotation(LayoutPart* part, const char* name);  // slot 20, 0x80510724
    virtual void UpdatePartScale(LayoutPart* part);         // slot 21, 0x80510568
    // slot 22, 0x805109D0
    virtual void UpdatePartMotion(LayoutPart* part, PartMotion* motion, unsigned int flags, float step);

    // Weak functions, used by NewCampTask. The names are descriptive.
    atn::XSCAObject* GetXsca() { return mXsca.GetXsca(); }  // 0x8052C684
    atn::Vector3 GetCameraOfs43() { return mCameraOfs43; }             // 0x8052DEA8
    atn::Vector3 GetCameraOfs169() { return mCameraOfs169; }             // 0x8052DEBC

    // Creates the layouts of the parts; an instance is a D3AnimeInstance.
    // 0x8050FB3C, name descriptive
    void CreateParts(int num, LayoutPart* parts, const PartName* names, int start, int isInstance);
    // Starts the layouts of the parts.
    void StartParts(int num, LayoutPart* parts, int noWait);  // 0x8050FC8C, name descriptive
    // Looks for the parts in the locator sets of a map whose name contains the last argument.
    // 0x8050FD3C, name descriptive
    void PlaceParts(MapTask* map, LayoutPart* parts, const PartName* names, int num, const char* locatorSet);
    // Puts one part on its building of a locator set.
    // 0x8050FE48, name descriptive
    void PlacePartByName(MapPartsLocatorSet* set, LayoutPart* part, const PartName* name);
    // 0x8050FC08, name descriptive: requests the files of the motions
    void LoadPartsMotions(int num, PartMotion* motions, const MotionName* names);
    void PlaceAnime(LayoutPart* part, atn::D3Anime* anime, atn::Vector3 offset, atn::Vector3 scale,
                    const char* locator);  // 0x8051125C, name descriptive
    void PlaceAnime(LayoutPart* part, atn::D3AnimeInstance* anime, atn::Vector3 offset, atn::Vector3 scale,
                    const char* locator);  // 0x805112AC, name descriptive
    // Puts a layout on a node of the building of a part. T is D3AnimeInstance at 0x8051202C and D3Anime at 0x80512478.
    template <class T>
    void SetAnimePlace(LayoutPart* part, T* anime, atn::Vector3 offset, atn::Vector3 scale, const char* locator);
    // Show the cursor on a place of a layout.
    // 0x805118B8, name descriptive
    void PlaceCursor(atn::D2A_Task* task, const char* name, LayoutPart* part, const atn::D2ARect* rect, int isDecided);
    void SetPartCursor(atn::D2A_TaskInstanceBase<32, 8>* task, const char* name, LayoutPart* part,
                       const atn::D2ARect* rect, int isDecided);  // 0x805119CC, name descriptive
    // Move the cursor +0x80 with up and down (0x80510D68, name descriptive) or
    // left and right (0x80510E98) and play a sound.
    void MoveCursorVertical(int loop, int sound);
    void MoveCursorHorizontal(int loop, int sound);  // 0x80510E98, name descriptive
    void MoveCursorGrid(int loop, int sound);  // 0x80510FBC, name descriptive: up and down, left and right by +0x8C
    bool IsActivePage();  // 0x8050FD24, name descriptive: true if this is the current page of the NewCampTask

    NewCampTask* mCampTask;          // +0x48, the parent
    int mPartNum;                    // +0x4C, number of parts in +0x50 and handles in +0x54
    boost::scoped_array<LayoutPart> mParts;    // +0x50, elements constructed by LayoutPart::LayoutPart
    boost::scoped_array<PartMotion> mMotions;  // +0x54, elements constructed by 0x801D087C, destructor 0x801D0960
    float mPageTimer;                // +0x58, 0x8050F994: -1 or 1, above 0 while the page runs
    atn::LH_Xsca mXsca;              // +0x5C, constructed at 0x8050F998: camera animation of the page
    atn::Vector3 mCameraOfs43;       // +0x64, moves the camera while this is the current page (4:3 screens)
    atn::Vector3 mCameraOfs169;      // +0x70, the same on 16:9 screens
    int mState;                      // +0x7C, 0x8050F9D4: state of the page
    int mCursor;                     // +0x80
    int mItemNum;                    // +0x84, number of items, the cursor wraps around it (MoveCursorVertical)
    int mTop;                        // +0x88, 0x8050F9E0: first visible line
    int mRowNum;                     // +0x8C, 0x8050F9E4: number of visible lines
    int mUnk90;                      // +0x90, 0x8050F9E8, only set by the constructor
    bool mCanClose;                  // +0x94, returned by slot 12
    bool mIsFirstFrame;              // +0x95, 0x8050F9F0, from EnterPage to the first ExecutePage; never read
    bool mNeedsSetup;                // +0x96, 0x8050F9F4: the page has to be set up
    std::basic_string<char> mFolderName;  // +0x98, name of the debug folder
    atn::Vector3 mOffsetPos;         // +0xA4, debug label "OffsetPos"
    atn::Vector3 mOffsetScl;         // +0xB0, debug label "OffsetScl"
    atn::Vector3 mLocatorScl;        // +0xBC, debug label "LocatorScl"
    atn::Vector3 mBasePos;           // +0xC8, debug label "BasePos"
};

// Helpers of the camp menu. Whether they are static members is unknown.
// Start a layout. The arguments are visible, first frame, loop and speed.
// 0x805113EC, name descriptive
void StartLayoutAnime(atn::D3Anime* anime, int visible, float timer, int loop, float step);
// 0x805114D8, name descriptive
void StartLayoutAnime(atn::D3AnimeInstance* anime, int visible, float timer, int loop, float step);
// 0x805115D4, name descriptive
void StartLayoutAnime(atn::D2A_Task* task, int visible, float timer, int loop, float step);
// Show level, HP, experience and tension of a character; isFull: the HP are those of the level.
// 0x80511AE0, name descriptive
void SetStatusValues(atn::D2A_Task* task, CharaStatus* status, int playerType, int isFull);
// 0x80511DA0, name descriptive
void SetStatusValues(atn::D2A_TaskInstanceBase<32, 8>* task, CharaStatus* status, int playerType, int isFull);

#endif  // NEWCAMPPARTSBASE_H
