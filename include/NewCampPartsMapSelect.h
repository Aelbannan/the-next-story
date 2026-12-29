#pragma once
#ifndef NEWCAMPPARTSMAPSELECT_H
#define NEWCAMPPARTSMAPSELECT_H

#include <string.h>

#include "CharaTask.h"
#include "NewCampPartsBase.h"
#include "SelectMember.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/Vector2.h"
#include "atn/static_vector.h"

namespace atn {
class D2A_Task;
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

// sizeof 0x48C0. Creator 0x8051B924, constructor 0x8051B988, destructor 0x8051C2AC, vtable 0x80793508.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampPartsMapSelect : public NewCampPartsBase {
public:
    // Values of mPlaceStep. Names descriptive.
    enum { PLACE_STEP_NONE = 0, PLACE_STEP_MAKE = 1, PLACE_STEP_DONE = 2 };
    // Numbers of the ways between the boards behind AREA_MAP_ID. Names from the labels of mEffectRot in the debug menu.
    enum { WAY_RURI_TO_VOLNO = 0, WAY_VOLNO_TO_RURI = 1, WAY_VOLNO_TO_GURG = 2, WAY_GURG_TO_VOLNO = 3 };
    // Values of mBoard, mNextBoard and MapParam::mBoard. Names from sBoardNames, the words of the csv file.
    enum { BOARD_MAIN = 0, BOARD_VOLNO = 1, BOARD_GURG = 2 };
    enum State {
        STATE_NORMAL = 0,         // the cursor moves (0x8051FD24)
        STATE_SELECT_MEMBER = 1,  // SelectMember is open
        STATE_CONFIRM = 2,        // the dialog of MenuCommonTask is open
        STATE_LEAVE = 3,          // fades out, then changes the map
        STATE_OPEN = 4,
        STATE_CLOSE = 5
    };

    enum { NAME_SIZE = 0x20, PART_NUM = 32, AREA_MAP_ID = 500, AREA_MAP_NUM = 5 };

    // Cell of a town map, sizeof 0x8.
    struct Cell {
        Cell() : mX(-1), mY(-1) {}
        int mX;  // +0x00
        int mY;  // +0x04
    };

    // Movement of one background, sizeof 0x14. The type name is descriptive.
    struct BackgroundMove {
        atn::Vector3 mOffset;  // +0x00
        float mUnk0C;         // +0x0C, only cleared
        int mUnk10;           // +0x10, only cleared
    };

    // One line of database/camp/mapSelect/map_param.csv, sizeof 0x94. The type name is descriptive.
    struct MapParam {
        MapParam() { Clear(); }
        // Inlined at 0x8052075C; the name is descriptive.
        void Clear() {
            mBoard = -1;
            mPartNo = 0;
            mPart = 0;
            mBattlePart = 0;
            mGoPart = 0;
            mCursorPart = 0;
            mScale = 0.0f;
        }

        // Values of mPlaceType, translated from the title of the column "type".
        enum {
            PLACE_TYPE_DUNGEON = 0, PLACE_TYPE_TOWN = 1, PLACE_TYPE_CASTLE = 2, PLACE_TYPE_REVISIT_NO_BATTLE = 3,
            PLACE_TYPE_GURG_SHIP = 4
        };

        int mId;                 // +0x00, number of the place
        int mOpenFlag;           // +0x04, global flag that opens the place
        int mIsBattle;           // +0x08, not 0 for a battle map
        int mPlaceType;          // +0x0C, PLACE_TYPE_ (0x80520DEC)
        int mBoard;              // +0x10, board: 0 "MAIN", 1 "VOLNO", 2 "GURG"
        int mPartNo;             // +0x14, number in the name of the part
        LayoutPart* mPart;       // +0x18, in mParts
        LayoutPart* mBattlePart;  // +0x1C, in mBattleParts
        LayoutPart* mGoPart;     // +0x20, in mGoParts
        LayoutPart* mCursorPart;  // +0x24, in mCursorParts
        float mScale;            // +0x28
        char mThumbnail[0x40];   // +0x2C, name of the picture
        Cell mCells[5];          // +0x6C, cells of the town map
    };

    // One place that is shown, sizeof 0x1C. The type name is descriptive.
    struct Place {
        // Values of mState. Names descriptive.
        enum {
            STATE_HIDDEN = 0,
            STATE_SHOWN = 1,
            STATE_OPEN = 2     // can be entered
        };
        Place() : mParam(0) {}

        MapParam* mParam;  // +0x00, element of mMapParams
        int mId;           // +0x04, number of the place
        int mState;        // +0x08, STATE_
        int mMapType;      // +0x0C
        int mMapNo;        // +0x10, map number
        int mMapSubNo;     // +0x14, map sub number
        int mPointNo;      // +0x18, point of the map
    };

    // Numbers of the places, sizeof 0x104. Name and methods are descriptive.
    class IdList {
    public:
        IdList() { Clear(); }
        void Clear() {
            memset(mItems, 0, sizeof(mItems));
            mSize = 0;
        }
        void Add(int id) {
            mItems[mSize] = id;
            mSize++;
        }
        int GetSize() const { return mSize; }

    private:
        int mItems[64];  // +0x00
        int mSize;       // +0x100
    };

    static NewCampPartsMapSelect* SetTask(NewCampTask* parent);  // 0x8051B924, name descriptive

    explicit NewCampPartsMapSelect(NewCampTask* parent);
    virtual ~NewCampPartsMapSelect();                  // slot 0, 0x8051C2AC
    virtual void Execute();                            // slot 2, 0x8051CF7C
    virtual void Draw();                               // slot 3, 0x8051D868
    virtual void SetMap(MapTask* map);                 // slot 5, 0x8051CA78
    virtual void SetupLayouts();                       // slot 6, 0x8051EC54
    virtual void Open();                               // slot 7, 0x8051EF24
    virtual void Close();                              // slot 8, 0x8051F13C
    virtual void ExecutePage();                        // slot 9, 0x8051F7D4
    virtual void EnterPage();                          // slot 10, 0x8051FF60
    virtual void SetMindows(atn::MindowsFolder* parent);  // slot 14, 0x8051C3E0
    virtual void ResetMaterialSet();                   // slot 15, 0x80521CA0
    virtual void ResetFrameOn();                       // slot 16, 0x80521D48
    virtual int IsLoading();                           // slot 17, 0x8051C754

    void SetState(int state);     // 0x8051FB80, name descriptive: changes the state
    void UpdateNormal();          // 0x8051FD24, name descriptive: STATE_NORMAL
    void GoToMap();               // 0x8052009C, name descriptive: goes to the selected map
    int GetCurrentPlace(int* id);  // 0x805201F0, name descriptive: number of the place where the player is
    void ReadMapParams();         // 0x80520638, name descriptive: reads mMapParamFile
    void MakePlaceList();         // 0x80520B08, name descriptive: fills mPlaces
    // Is the place open and is there a part for it; inlined in NewCampPartsMapSelect::MakePlaceList,
    // the name is descriptive.
    bool IsPlaceVisible(MapParam* param);
    // 0x80521014, name descriptive: true while the places are not ready, makes their list in step 1
    int IsWaiting();
    void UpdateCursor();          // 0x805212C0, name descriptive: moves the cursor
    void ResetBack(int reset);    // 0x8052190C, name descriptive: sets the backgrounds back
    // 0x80521A04, name descriptive: starts the effects at the ways to the other boards
    void StartWayEffects(int board);
    void UpdateClose();           // STATE_CLOSE; inlined in NewCampPartsMapSelect::ExecutePage, the name is descriptive
    void UpdateConfirm();         // STATE_CONFIRM; inlined in ExecutePage, the name is descriptive

    // Inlined everywhere; the names are descriptive.
    MapParam* FindParam(int id) {
        for (unsigned int i = 0; i < mMapParams.size(); i++) {
            if (id == mMapParams[i].mId) {
                return &mMapParams[i];
            }
        }
        return 0;
    }
    int FindPlaceIndex(int id) {
        for (unsigned int i = 0; i < mPlaces.size(); i++) {
            if (id == mPlaces[i].mId) {
                return i;
            }
        }
        return -1;
    }
    Place* FindPlace(int id) {
        for (unsigned int i = 0; i < mPlaces.size(); i++) {
            if (id == mPlaces[i].mId) {
                return &mPlaces[i];
            }
        }
        return 0;
    }
    Place* FindPlace(int x, int y) {
        for (unsigned int i = 0; i < mPlaces.size(); i++) {
            for (int j = 0; j < 5; j++) {
                if (mPlaces[i].mParam == 0 || mPlaces[i].mParam->mCells[j].mX < 0 ||
                    mPlaces[i].mParam->mCells[j].mY < 0) {
                    break;
                }
                if (x == mPlaces[i].mParam->mCells[j].mX && y == mPlaces[i].mParam->mCells[j].mY) {
                    return &mPlaces[i];
                }
            }
        }
        return 0;
    }
    void SetCursor(int id) {
        mSelectedPlaceId = id;
        MapParam* param = FindParam(mSelectedPlaceId);
        if (param != 0) {
            mCursorPos = param->mPart->mBaseMatrix.GetTranslation();
            mCursorPos -= mBoardPosition;
            mNextBoard = mBoard = param->mBoard;
        } else {
            mCursorPos = atn::constant::VEC3_ZERO;
        }
    }
    void ResetBattleParts() {
        ResetParts(mBattleParts);
        for (unsigned int i = 0; i < mMapParams.size(); i++) {
            mMapParams[i].mBattlePart = 0;
        }
    }
    void ResetGoParts() {
        ResetParts(mGoParts);
        for (unsigned int i = 0; i < mMapParams.size(); i++) {
            mMapParams[i].mGoPart = 0;
        }
    }
    void ResetCursorParts() {
        ResetParts(mCursorParts);
        for (unsigned int i = 0; i < mMapParams.size(); i++) {
            mMapParams[i].mCursorPart = 0;
        }
    }
    static void ResetParts(LayoutPart* parts) {
        for (int i = 0; i < PART_NUM; i++) {
            LayoutPart& part = parts[i];
            part.mLocator = 0;
            part.mBaseMatrix.SetIdentity();
            part.mShowWithPage = false;
        }
    }
    void DeleteSelectMember() {
        if (mSelectMember != 0) {
            mSelectMember->DeleteTask();
            mSelectMember = 0;
        }
    }
    void DeleteNames() {
        if (mPartNames != 0) {
            delete[] mPartNames;
            delete[] mPartNameBuffer;
            mPartNames = 0;
            mPartNameBuffer = 0;
        }
    }

    bool mIsPartsCreated;                      // +0xD4, 0x8051B9DC: the parts exist
    bool mGoToMapNext;                         // +0xD5, 0x8051B9E4
    bool mUnkD6;                               // +0xD6, 0x8051B9E8, never read
    bool mUnkD7;                               // +0xD7, 0x8051B9EC, never read
    int mPlaceStep;                            // +0xD8, 0x8051B9F0: PLACE_STEP_, list of the places
    int mZoom;                                 // +0xDC, zoom step, 0 to 2
    LayoutPart mBattleParts[32];               // +0xE0, elements of 0x40 bytes: copies of mBattleAnime at the places
    LayoutPart mGoParts[32];                   // +0x8E0, elements of 0x40 bytes: copies of mGoAnime at the places
    LayoutPart mCursorParts[32];               // +0x10E0, elements of 0x40 bytes: the cursors at the places
    atn::D3Anime* mBattleAnime;                // +0x18E0, 0x8051C124: layout of a battle map
    atn::D3Anime* mGoAnime;                    // +0x18E4, 0x8051C140: layout of a place that can be entered
    atn::D2A_Task* mBoardBattle;               // +0x18E8, map_board01_battle.d2a
    atn::D2A_Task* mMapLogo;                   // +0x18EC, map_logo.d2a
    atn::Vector3 mMapNamePos;                  // +0x18F0, 0x8051C1B4: position of mMapName
    float mMapNameScale;                       // +0x18FC, 0x8051C1BC: scale of mMapName
    float mMapNameLength;                      // +0x1900, 0x8051C1D8: variable "msgLength"
    atn::D2A_Task* mMapName;                   // +0x1904, /data/d2anime/map_name.d2a
    SelectMember* mSelectMember;               // +0x1908, 0x8051C268: class SelectMember (RTTI)
    int mBackNum;                              // +0x190C, number of parts in +0x1910
    boost::scoped_array<LayoutPart> mBackParts;         // +0x1910, the backgrounds
    BackgroundMove mBackMoves[6];              // +0x1914, elements of 0x14 bytes: the movement of the backgrounds
    PartName* mPartNames;                      // +0x198C, owned, names of the parts in mParts
    char* mPartNameBuffer;                     // +0x1990, owned, buffers of NAME_SIZE for the two names
    atn::D2A_Task* mUiCursor;                  // +0x1994, /data/d2anime/ui_cursor.d2a
    int mMapSelectState;                       // +0x1998, State
    int mLastMapSelectState;                   // +0x199C, previous State
    int mStartPlaceId;                         // +0x19A0, 0x8051BB28: place that is selected first
    int mSelectedPlaceId;                      // +0x19A4, selected place, -1 if there is none
    int mBoard;                                // +0x19A8, shown board
    unsigned char mUnk19AC[0x4];               // +0x19AC, never used
    int mNextBoard;                            // +0x19B0
    int mUnk19B4;                              // +0x19B4, 0x8051BB34, only cleared
    float mOpenRate;                           // +0x19B8, 0x8051BB38: 0 closed to 1 open
    float mAnimeFrame;                         // +0x19BC, 0x8051BB3C: 0 to 35, then again from 6
    float mLeaveFrame;                         // +0x19C0, 0x8051BB40: frames after the choice of a place
    atn::LH_Binary mMapParamFile;              // +0x19C4, constructed at 0x8051BB44: the csv file of the places
    atn::static_vector<MapParam, 64> mMapParams;  // +0x19CC, count and elements of 0x94 bytes
    atn::static_vector<Place, 64> mPlaces;     // +0x3ED0, count and elements of 0x1C bytes
    IdList mPlaceIds;                          // +0x45D4, filled at 0x80521078
    atn::static_vector<int, 64> mOpenFlags;    // +0x46D8, count and items, 0x8051C9B4: global flags that open places
    atn::EfpFile mMenuMapEfp;                  // +0x47DC, constructed at 0x8051BCA8: file menu_map00.efp
    atn::EfpFile mWayEfp;                      // +0x47E8, constructed at 0x8051BCB0
    atn::EffFile mWay4Eff;                     // +0x47F4, constructed at 0x8051BCB8
    atn::Vector3 mBoardPosition;               // +0x4800, 0x8051BD00
    atn::Vector3 mCursorPos;                   // +0x480C, 0x8051E9B0: position of the cursor
    float mMoveSpeed;                          // +0x4818, debug label "MoveSpeed"
    float mLockLength;                         // +0x481C, debug label "LockLength"
    float mLockSpeed;                          // +0x4820, debug label "LockSpeed"
    float mLockRate;                           // +0x4824, debug label "LockRate"
    // Rotations of the effects at the ways to the other boards; debug labels "Ruri to Volno", "Volno to Ruri",
    // "Volno to Grug", "Grug to Volno" and "Volno to Volno".
    atn::Vector3 mEffectRot[AREA_MAP_NUM];     // +0x4828
    atn::Vector3 mZoomOffset;                  // +0x4864, debug label "ZoomOffset"
    atn::Vector3 mZoomOffset2;                 // +0x4870, debug label "ZoomOffset2"
    atn::Vector3 mBackOffset;                  // +0x487C, debug label "BackOffset"
    atn::Color mType0;                         // +0x4888, debug label "Type0"
    atn::Color mType1;                         // +0x4898, debug label "Type1"
    int mCursorDebug;                          // +0x48A8, debug label "CursorDebug"
    atn::Vector2 mCursorMin;                   // +0x48AC, debug label "CursorMin"
    atn::Vector2 mCursorMax;                   // +0x48B4, debug label "CursorMax"
    unsigned char mUnk48BC[0x4];               // +0x48BC, never used
};

#endif  // NEWCAMPPARTSMAPSELECT_H
