#pragma once
#ifndef GS_SCENEPOINT_H
#define GS_SCENEPOINT_H

#include "atn/Matrix3x4.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"
#include "gs/BaseLocation.h"

class CharaTask;

namespace atn {
class CsvTab;
class Csv;
class Model;
}  // namespace atn

// Lists of a scene, read by GameScene::LoadScene (0x803C3894). The names of the types are from LastWorld_tools.rso;
// which record has which name follows from the section of the file that fills it.
// The names of the members are descriptive.
namespace gs {

// Place where characters can start, section "WarpPoint". sizeof 0x28.
// The names of the members of the types in this file are descriptive, unless a comment says something else.
struct WarpPoint : public BaseLocation {
    int mNumber;                   // +0x10, number in the file
    float mRotationY;              // +0x14, y of the start rotation (0x8036FF8C)
    PointConditionSub mCondition;  // +0x18
    int mEnable;                   // +0x24, 0 if the point cannot be used
};

// Point of the way finding, section "MovePoint". sizeof 0x30.
struct MovePoint : public BaseLocation {
    int GetNumber() const { return mNumber; }

    int mNumber;    // +0x10, number in the file
    float mRadius;  // +0x14, 0x801285E4
    int mFlag;      // +0x18, column 「Flag」 of the file
    int mPopular;   // +0x1C, column 「Popular」, weight for the random choice
    int mAreaID;    // +0x20, selects the points in GameScene::FindMovePoint
    int mBaseAreaID;  // +0x24, compared by AIManager::FindMovePointInDirection
    int mType;      // +0x28, selects the points in GameScene::FindMovePoint
    int mEnable;    // +0x2C, 0 if the point cannot be used (0x801254D4)
};

// Points in a row that have the same next point, sizeof 4. The names of the members are descriptive.
struct ConnectPack {
    unsigned short mLength;  // +0x00
    unsigned short mNo;      // +0x02
};

// For one point, the next point on the way to every other point, as runs of the same number (0x80128588 and the index
// at 0x80310654). sizeof 8, constructor 0x803C94BC, destructor 0x803BF898.
class ConnectPackList {
public:
    ConnectPackList() : mPointNum(0), mCount(0), mPacks(0) {}
    ~ConnectPackList() { Clear(); }

    // 0x803CCF64, name descriptive, only calls the next one
    void SetRow(const unsigned short* next, unsigned int count);
    // 0x803CCF68, name descriptive, packs one row of the matrix
    void PackRow(const unsigned short* next, unsigned int count);
    void ReadRow(atn::Csv& csv, int count);                        // 0x803CD598, name descriptive, reads one packed row
    void Clear();                                                  // 0x803CD918, name descriptive, frees the packs
    // 0x803CD958, name descriptive, next point on the way to the point no
    unsigned short GetNextNo(unsigned int no) const;

    unsigned short mPointNum;  // +0x00, number of points
    unsigned short mCount;     // +0x02
    ConnectPack* mPacks;       // +0x04
};

// Point to hide at, section "HidePoint". sizeof 0x40.
struct HidePoint : public BaseLocation {
    int mNumber;                // +0x10, number in the file
    int mCrouch;                // +0x14, column 「Crouch」, kind of the wall: 0 high, 1 low
    int mPeekAt;                // +0x18, column 「PeekAt」, the wall ends here
    int mAreaID;                // +0x1C
    int mBaseAreaID;            // +0x20
    int mIsPlayerOnly;          // +0x24, only for the player side
    PointCondition mCondition;  // +0x28
    int mEnable;                // +0x38, 0 if the point cannot be used (0x80125540)
    int mIsUsed;                // +0x3C, 1 while a character is on the way to it (0x801287C8)
};

// Two points of the list of HidePoint that are connected. sizeof 0xC.
struct HidePointConnect {
    // Bits of the column "Connection" of the section "HideVsHideConnection". Names descriptive, from the lists that
    // GameScene makes of them; the files only have 1 and 4.
    enum { CONNECTION_WALL = 1, CONNECTION_WAY = 4 };

    int mFrom;    // +0x00, index
    int mTo;      // +0x04
    int mEnable;  // +0x08, 0 if the connection cannot be used
};

// The same with the point between them. sizeof 0x18. The copy in 0x803C95EC (push_back) shows the base class.
struct HidePointConnectCenter : public HidePointConnect {
    atn::Vector3 mCenter;  // +0x0C
};

// Edge or door that a character can use, section "InteractionPoint". sizeof 0x30.
struct InteractionPoint : public BaseLocation {
    // Values of mKind. Names descriptive, from the control that GameScene::StartInteraction and the commands of the
    // scripts start there.
    enum {
        KIND_DUCK_UNDER_A = 0, KIND_DUCK_UNDER_B = 1, KIND_ALLEY_WAY = 2, KIND_CONSTRICT = 3, KIND_BUMP_HEAD = 4,
        KIND_CLIFFHANG = 5, KIND_FALL_DEAD = 6, KIND_STEP_ON = 7, KIND_THROUGH_ROPE = 8, KIND_DUCK_JOIST = 9,
        KIND_LADDER = 10, KIND_CLIMB_DECK = 11, KIND_CRAWLING = 12, KIND_DIVE_INTO_WATER = 13
    };
    int mNumber;                // +0x10, number in the file
    int mKind;                  // +0x14
    int mCliffhangKind;         // +0x18
    PointCondition mCondition;  // +0x1C
    int mEnable;                // +0x2C, 0 if the point cannot be used
};

// Two points of the list of InteractionPoint that are connected. sizeof 8.
struct InteractionPointConnect {
    int mFrom;  // +0x00, index
    int mTo;    // +0x04
};

// Model that follows the matrix of another object, option "ConstrainModelNum". sizeof 0x20.
struct ConstrainModel {
    ConstrainModel() : mId(0), mModel(0), mTask(0), mMatrix(0), mRotation(0.0f, 0.0f, 0.0f), mVisible(1) {}

    int mId;                         // +0x00
    atn::Model* mModel;              // +0x04, owned by the scene
    CharaTask* mTask;                // +0x08, the model is not drawn while this task is frozen
    const atn::Matrix3x4* mMatrix;   // +0x0C
    atn::Vector3 mRotation;          // +0x10
    int mVisible;                    // +0x1C
};

// Box that starts scripts, section "EventBox". sizeof 0x48.
struct EventBox : public BaseLocation {
    int mNumber;                    // +0x10, number in the file
    float mRotationY;               // +0x14
    atn::Vector3 mSize;             // +0x18, half of the size
    atn::SimpleArray<int> mPages;   // +0x24, numbers of the event pages
    int mParent;                    // +0x2C, index of another box, -1 if there is none; the file has its id
    int mHasTreasure;               // +0x30
    int mTreasureNo;                // +0x34, number for db::GetTreasureTable
    int mAttribute;                 // +0x38, attribute of the collision box
    int mAttributeId;               // +0x3C, attribute id of the collision box
    int mIsFrontOnly;               // +0x40, the front of the box is a door (0x803CA604); the player must look at it
    // Bits of mPageMode here, in NpcSetPoint and in the groups of characters, by GameTask::mIsDungeonFinished. Names
    // descriptive.
    enum { PAGE_MODE_BEFORE_FINISH = 1, PAGE_MODE_AFTER_FINISH = 2 };
    int mPageMode;  // +0x44, 0 or the cases in which the pages count (0x80396298)
};

// Sphere that starts scripts, section "EventSphere". sizeof 0x28.
struct EventSphere : public BaseLocation {
    int mNumber;                    // +0x10, number in the file
    float mRadius;                  // +0x14
    atn::SimpleArray<int> mPages;   // +0x18, numbers of the event pages
    int mParent;                    // +0x20, index of another sphere, -1 if there is none; the file has its id
    int mPageMode;                  // +0x24, see EventBox (0x80395F34)
};

// Box with a number for the enemies, section "AiArea". sizeof 0x30.
struct AiArea : public BaseLocation {
    int mNumber;         // +0x10, number in the file
    float mRotationY;    // +0x14
    atn::Vector3 mSize;  // +0x18, half of the size
    int mAreaID;         // +0x24, number of the area (GameScene::FindAiArea)
    int mShootAreaID;    // +0x28
    int mIsBaseArea;     // +0x2C, area to which characters go back (0x80017F18), not one for 0x803C1884
};

// Point that characters look at, section "AttentionPoint". sizeof 0x40.
struct AttentionPoint : public BaseLocation {
    int mNumber;                      // +0x10, number in the file
    float mRadius;                    // +0x14
    int mPopular;                     // +0x18, column 「Popular」, the highest one near the character wins (0x80175B18)
    PointCondition mCondition;        // +0x1C
    PointConditionSub mConditionSub;  // +0x2C
    int mEnable;                      // +0x38, 0 if the point cannot be used
    int mLinkId;                      // +0x3C, id of the point to look at instead of this one
};

// Box that changes the area or the camera of the map, section "CameraBox". sizeof 0x58.
struct CameraBox : public BaseLocation {
    // Values of mCameraKind. Names from the GameCamera::MODE_ that they select.
    enum { CAMERA_KIND_FIX = 1, CAMERA_KIND_FIX_ROT_Y = 2 };
    // Bit of mFlags. The name is descriptive.
    enum {
        FLAG_DEPTH_OF_FIELD = 1  // the box has its own
    };
    int mNumber;                      // +0x10, number in the file
    float mRotationY;                 // +0x14
    atn::Vector3 mSize;               // +0x18, half of the size
    int mCameraId;  // +0x24, column 「CameraID」, first argument of MapTask::SetCameraId, with the next two
    int mCameraFadeFrame;             // +0x28, length of the change of the camera, or -1
    int mCameraKind;                  // +0x2C, CAMERA_KIND_
    int mViewDistance;                // +0x30, distance from which the angle of view gets smaller
    unsigned int mFlags;              // +0x34, bit 0: own depth of field
    PointCondition mCondition;        // +0x38
    PointConditionSub mConditionSub;  // +0x48
    int mEnable;                      // +0x54, 0 if the box cannot be used
};

// Box with its own music, section "BgmBox". sizeof 0x50.
struct BgmBox : public BaseLocation {
    int mNumber;                      // +0x10, number in the file
    float mRotationY;                 // +0x14
    atn::Vector3 mSize;               // +0x18, half of the size
    int mBgmNo;                       // +0x24, first argument of GameBgm::ChangeBgm, with the next two
    float mVolume;                    // +0x28
    int mFrame;                       // +0x2C
    PointCondition mCondition;        // +0x30
    PointConditionSub mConditionSub;  // +0x40
    int mEnable;                      // +0x4C, 0 if the box cannot be used
};

// Points that belong together, sections "MovePointGroup", "HidePointGroup" and "WarpPointGroup". sizeof 0x94.
template <typename T>
struct PointGroup : public BaseLocation {
    T* mPoints[32];  // +0x10, the points that exist, then 0
    T* mLeader;      // +0x90, column 「LeaderID」, never read
};

// Characters that belong together, sections "EnemyGroup" and "FriendGroup". sizeof 0xA0.
template <typename T>
struct CharaPointGroup : public BaseLocation {
    T* mPoints[32];  // +0x10, the points that exist, then 0
    int mLeaderId;   // +0x90, column 「LeaderID」 of the file
    T* mLeader;      // +0x94
    int mAIType;     // +0x98, column 「AIType」, type of the TeamAI
    int mPageMode;   // +0x9C, condition bits as in NpcSetPoint +0x13C
};

// Characters made from one CharaPointGroup (0x803CA0F4). sizeof 0x90.
struct CharaTeam {
    int mType;               // +0x00, CharaTask::TYPE_
    int mId;                 // +0x04
    int mAIType;             // +0x08, copy of CharaPointGroup +0x98
    CharaTask* mMembers[32];  // +0x0C
    CharaTask* mLeader;      // +0x8C
};

}  // namespace gs

#endif  // GS_SCENEPOINT_H
