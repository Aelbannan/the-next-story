#pragma once
#ifndef GAMESCENE_H
#define GAMESCENE_H

#include "GameMessage.h"
#include "atn/LH_Binary.h"
#include "atn/LoadMotionSet.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "gs/GimmickPoint.h"
#include "gs/NpcSetPoint.h"
#include "gs/ScenePoint.h"

class CharaTask;
class EnemyTask;
class GameEventScript;
class GimmickCommon;
class MapTask;
struct GameMessage;
struct GameSaveData;

namespace atn {
class Csv;
struct Segment;
}  // namespace atn
namespace db {
struct MapIDTable;
}
namespace gs {
struct AiUnit;
}

// First element with the id, 0 if there is none; inlined in GameScene::FindAttentionPoint. The name is descriptive.
template <typename T>
inline const T* FindPointById(const atn::SimpleArray<T>& points, int id) {
    for (unsigned int i = 0; i < points.size(); i++) {
        if (id == points[i].mId) {
            return &points[i];
        }
    }
    return 0;
}

// sizeof 0x9B8. Creator 0x803BEBAC, constructor 0x803BEC40, destructor 0x803BF9D4, vtable 0x8078BC48.
// The names GetMap, GetEventBoxList, GetEnemySetPointList, LoadScene, ComEvFreezeParam and the types of gs:: are from
// LastWorld_tools.rso.
// The names of the members are descriptive, unless a comment says something else.
class GameScene : public atn::Task {
public:

    // Character that an event has hidden, shown again at its end, sizeof 8. The names of the members are descriptive.
    struct ComEvFreezeParam {
        int mType;  // +0x00, CharaTask::TYPE_ (0x803CCCC0)
        int mId;    // +0x04, compared with CharaTask::mScriptID
    };

    // Two points of a HidePointConnectCenter as a character uses them, sizeof 0x40; filled by GameScene::SetHideWall.
    // The name is descriptive.
    struct HideWall {
        // Bits of mFlags and CharaTask::mHideFlags. Names descriptive.
        enum {
            FLAG_START_EDGE = 1,  // one can look around the first point
            FLAG_END_EDGE = 2,    // the same at the second one
            FLAG_LOOK_OVER = 4    // one can look over the wall
        };
        atn::Vector3 mDirection;  // +0x00, from the first point to the second one, length 1
        atn::Vector3 mNormal;     // +0x0C
        atn::Vector3 mStart;      // +0x18, position of the first point
        atn::Vector3 mEnd;        // +0x24
        unsigned int mFlags;      // +0x30, HidePoint::mPeekAt of the two points; FLAG_LOOK_OVER: mKind is 1 or 2
        int mKind;                // +0x34, HidePoint +0x14
        int mStartNo;             // +0x38, number of the first point, from 1
        int mEndNo;               // +0x3C
    };

    GameScene(atn::Task* parent, int mapType, int mapId, int mapSubId);
    virtual ~GameScene();        // slot 0, 0x803BF9D4
    virtual bool Query();        // slot 1, 0x803C01C0
    virtual void Execute();  // slot 2, 0x803C1950
    virtual void Draw();         // slot 3, 0x803C221C

    static GameScene* SetTask(atn::Task* parent, int mapType, int mapId, int mapSubId);  // 0x803BEBAC

    void LoadScene(const char* text, unsigned int size, int no);  // 0x803C3894
    inline void LoadFiles(atn::LH_Binary* files);
    inline void RequestEvents();

    // GetMap is named in LastWorld_tools.rso.
    MapTask* GetMap() { return mMap; }
    GameEventScript* GetEventScript() const { return mEventScript; }  // inlined in GameSceneSaveData::Save, descriptive
    const atn::SimpleArray<gs::EventBox>& GetEventBoxList() const { return mEventBoxList; }
    // The names of the next three are descriptive, after GetEnemySetPointList and GetEventBoxList.
    const atn::SimpleArray<gs::NpcSetPoint>& GetNpcSetPointList() const { return mNpcSetPointList; }
    const atn::SimpleArray<gs::NpcSetPoint>& GetFriendSetPointList() const { return mFriendSetPointList; }
    const atn::SimpleArray<gs::EventSphere>& GetEventSphereList() const { return mEventSphereList; }
    const atn::SimpleArray<gs::NpcSetPoint>& GetEnemySetPointList() const { return mEnemySetPointList; }

    // Inlined in ChaseManager::SetTarget. The name is descriptive.
    const gs::WarpPoint* FindPoint(int id) const {
        return FindPointById(mWarpPointList, id);
    }
    // Inlined in GameTask::GetStartPosition; the name is descriptive.
    int GetDefaultPointId() const { return mPlayerStartPoint; }
    const gs::WarpPoint* FindDefaultPoint() const { return FindPoint(GetDefaultPointId()); }
    // Inlined at 0x8026FCC8, compares the first member; the name is descriptive.
    const gs::MovePoint* FindMovePoint(int id) const {
        return FindPointById(mMovePointList, id);
    }

    // The three functions below are inlined in GameEventScript::ExecComTerrainInteraction; their names are descriptive.
    const gs::InteractionPoint* FindInteractionPoint(int id) const {
        return FindPointById(mInteractionPointList, id);
    }
    // The point that belongs to a point, the second and the first one of the connection.
    const gs::InteractionPoint* FindConnectSecond(const gs::InteractionPoint* point) const {
        for (unsigned int i = 0; i < mInteractionConnectionList.size(); i++) {
            const gs::InteractionPointConnect& connect = mInteractionConnectionList[i];
            if (point->mNumber - 1 == connect.mFrom) {
                return &mInteractionPointList[connect.mTo];
            }
        }
        return 0;
    }
    const gs::InteractionPoint* FindConnectFirst(const gs::InteractionPoint* point) const {
        for (unsigned int i = 0; i < mInteractionConnectionList.size(); i++) {
            const gs::InteractionPointConnect& connect = mInteractionConnectionList[i];
            if (point->mNumber - 1 == connect.mTo) {
                return &mInteractionPointList[connect.mFrom];
            }
        }
        return 0;
    }
    // Always inlined; the name is descriptive.
    const gs::EventBox* FindEventBox(int id) const {
        return FindPointById(mEventBoxList, id);
    }
    // Weak at 0x803A2DD8, name descriptive, inlined at 0x80175F14.
    const gs::AttentionPoint* FindAttentionPoint(int id) const {
        return FindPointById(mAttentionPointList, id);
    }

    // Point of +0x98 by its number, which starts at 1. Weak at 0x8030C190, name descriptive.
    const gs::MovePoint* GetMovePointByNo(int no) const { return &mMovePointList[no - 1]; }
    // Points by their index. The names are descriptive; the place of the operator[] instances after Draw shows that
    // Draw uses inline functions for these two lists.
    gs::MovePoint& GetMovePoint(int index) { return mMovePointList[index]; }
    gs::HidePoint& GetHidePoint(int index) { return mHidePointList[index]; }

    const atn::SimpleArray<gs::AiArea>& GetAiAreaList() const { return mAiAreaList; }  // 0x804D64A0, name descriptive
    // Next point on the way from one point to another one, 0 if there is none. The name is descriptive.
    int GetNextPoint(int from, int to) const;

    // The names of the methods below are descriptive.
    // 0x803C0634, name descriptive: makes the npc of mNpcSetPointList, 0 if it is not there now
    CharaTask* CreateNpc(int index);
    // 0x803C0938, name descriptive: makes the friend of mFriendSetPointList; always returns 0
    CharaTask* CreateFriend(int index);
    // 0x803C0C2C, name descriptive: makes the enemy of mEnemySetPointList, 0 if it is not there now
    CharaTask* CreateEnemy(int index);
    // 0x803C0F48, name descriptive: moves the player to a WarpPoint and starts the scene
    void Start(int pointId);

    // 0x803C11A4, name descriptive: random position in a MovePoint, 0 for the number 0
    atn::Vector3 GetRandomMovePosition(int no) const;
    // 0x803C1338, name descriptive: the same, but on the side of the direction
    atn::Vector3 GetRandomMovePosition(int no, const atn::Vector3& direction) const;
    // 0x803C1560, name descriptive: number of the nearest MovePoint;
    // areaId and type are its +0x20 and +0x28, checkWay tests the way to it
    int FindMovePoint(const atn::Vector3& position, int colliMask, int areaId, int type, float minRadius,
                      int checkWay) const;
    // 0x803C17FC, name descriptive: number of the MovePoint with this id, 0 if there is none
    int GetMovePointNo(int id) const;
    // 0x803C1840, name descriptive: number of the HidePoint with this id, 0 if there is none
    int GetHidePointNo(int id) const;
    const gs::AiArea* FindAiArea(int id) const;  // 0x803C1884, name descriptive: 0 if there is none
    // 0x803C18DC, name descriptive: connection of two points of the kind that starts
    // at the point with the id, 0 if there is none
    const gs::InteractionPointConnect* FindInteractionConnect(int kind, int id) const;

    // 0x803C1CAC, name descriptive: changes the area of the map with the CameraBox around the player
    void UpdateCameraBox();
    void UpdateBgmBox();  // 0x803C1E3C, name descriptive: changes the music with the BgmBox around the player
    // 0x803C2048, name descriptive: box with +0x2C 1 or 2, or 0
    const gs::CameraBox* FindCameraBox(const CharaTask* chara);
    // 0x803C2090, name descriptive: smallest box around the character, 0 if there is none
    const gs::CameraBox* FindCameraBox(const atn::SimpleArray<gs::CameraBox>& list, const CharaTask* chara);

    // Parts of LoadScene.
    void ReadLocation(gs::BaseLocation& location, atn::Csv& csv);       // 0x803C3724, name descriptive
    void ReadPointCondition(gs::PointCondition& condition, atn::Csv& csv);  // 0x803C3798, name descriptive
    void ReadPointCondition(gs::PointConditionSub& condition, atn::Csv& csv);  // 0x803C380C, name descriptive
    // The names of the four templates are descriptive; that they are templates follows from their place in the binary,
    // between the other instances that LoadScene uses.
    template <typename T>
    void LoadCharaPoint(atn::SimpleArray<T>& list, atn::Csv& csv, int no);  // 0x803C74E0
    // 0x803C6FE4, 0x803C6AE8 and 0x803C65EC
    template <typename T>
    void LoadPointGroup(atn::SimpleArray<gs::PointGroup<T> >& groups, atn::SimpleArray<T>& points, atn::Csv& csv);
    template <typename T>
    void LoadCharaPointGroup(atn::SimpleArray<gs::CharaPointGroup<T> >& groups, atn::SimpleArray<T>& points,
                             atn::Csv& csv);  // 0x803C606C
    template <typename T>
    T* FindById(atn::SimpleArray<T>& points, int id);  // 0x803C6380, 0x803C6894, 0x803C6D90 and 0x803C728C

    void CreateTeams();  // 0x803CA0F4, name descriptive: makes the teams of the friends and the enemies
    void CreateGimmicks();  // 0x803CA530, name descriptive: makes the gimmicks
    void CreateTreasureBoxes();  // 0x803CA604, name descriptive: makes the treasure boxes of the event boxes
    void CheckPointConditions();  // 0x803CAABC, name descriptive: tests the conditions of all points

    void SetHideWall(HideWall* wall, const gs::HidePointConnectCenter& connect) const;  // 0x803CAED0, name descriptive
    // 0x803CB044, name descriptive: nearest wall that the character can use; with onlyFront only one that it looks at,
    // with pointNo only at that point
    int FindHideWall(HideWall* wall, const CharaTask* chara, int onlyFront, int pointNo) const;
    // 0x803CB474, name descriptive: wall in front of the character from one point, not to the excluded one
    int FindNextHideWall(HideWall* wall, const CharaTask* chara, int pointIndex, int excludedIndex) const;
    // 0x803CB618, name descriptive: way from the point of the character
    int FindHideWay(HideWall* wall, CharaTask* chara);
    // 0x803CB820, name descriptive: starts the action of the InteractionPoint
    // in front of the character, 0 if there is none
    int StartInteraction(const atn::Vector3& position, const atn::Vector3& direction, CharaTask* chara);
    // 0x803CC198, name descriptive
    int IsNearLowWall(const atn::Vector3& position, const atn::Vector3& direction, const CharaTask* chara) const;
    // 0x803CC1A4, name descriptive: is the position near a low wall that faces the direction
    int IsNearLowWall(const atn::Vector3& position, const atn::Vector3& direction, float radius, float dot) const;
    // 0x803CC3BC, name descriptive: the same for a high wall
    int IsNearHighWall(const atn::Vector3& position, const atn::Vector3& direction, const CharaTask* chara) const;

    // 0x803CC5E4, name descriptive: number of the character model of a NpcSetPoint, or -1
    int GetNpcCharaId(int type, int id) const;
    // 0x803CC6B4, name descriptive: text of the scene, from the number 10000 of the game
    const GameMessage* GetMessage(int id);
    gs::ConstrainModel* FindConstrainModel(int id);  // 0x803CC6D0, name descriptive: 0 if there is none
    // 0x803CC718, name descriptive: shows or hides the models of mConstrainModelList that belong to it
    void SetConstrainModelVisible(const atn::Task* chara, int visible);
    // 0x803CC754, name descriptive: position of a NpcSetPoint of mNpcSetPointList
    atn::Vector3 GetNpcPosition(int index) const;

    // Calls of the GameEventScript.
    void CancelPointMove(const CharaTask* chara);  // 0x803CC774, name descriptive
    int CountLookTargets() const;  // 0x803CC77C, name descriptive, adds the values of the living enemies
    int CountSeekTargets() const;          // 0x803CC900, name descriptive
    bool IsCameraOnHostileSphere(const CharaTask* chara);  // 0x803CCA34, name descriptive
    bool HasCameraPage(const CharaTask* chara);  // 0x803CCA4C, name descriptive
    bool IsCameraOnChara(const CharaTask* chara, int checkTime, float length);  // 0x803CCA64, name descriptive
    // 0x803CCA84, name descriptive: position and rotation of the NpcSetPoint of a character, 0 if there is none
    int GetNpcSetPoint(const CharaTask* chara, atn::Vector3* position, atn::Vector3* rotation) const;
    bool IsEventRunning() const;  // 0x803CCC4C, name descriptive
    void SetEventWaitFrames(int waitFrames);  // 0x803CCC70, name descriptive
    void AddFreezeParam(int type, int id);  // 0x803CCC84, name descriptive: adds a ComEvFreezeParam
    void ApplyFreezeParams();      // 0x803CCCC0, name descriptive: makes the characters of the list visible, clears it
    void EndStoppedEvent();        // 0x803CCD98, name descriptive: ends the event that is stopped
    // 0x803CCDAC, name descriptive: smallest box around the character, 0 if there is none
    const gs::BgmBox* FindBgmBox(const atn::SimpleArray<gs::BgmBox>& list, const CharaTask* chara);

    // The number of the points is read again for every loop in AIManager::GetRandomMovePoint. The name is descriptive.
    int GetMovePointNum() const { return mMovePointNum; }

    int mQueryState;                                    // +0x48, state of Query, 2 once the child tasks are ready
    atn::LH_Binary mSceneFiles[3];                      // +0x4C
    MapTask* mMap;                                      // +0x64
    int mNpcNum;                                        // +0x68, NpcNum, given to the CrowdManager
    int mEnemyNum;                                      // +0x6C, EnemyNum
    int mPlayerStartPoint;                              // +0x70, PlayerStartPoint
    int mMovePointNum;                                  // +0x74, number of MovePoints
    atn::SimpleArray<gs::WarpPoint> mWarpPointList;     // +0x78
    atn::SimpleArray<gs::NpcSetPoint> mNpcSetPointList;  // +0x80
    atn::SimpleArray<gs::NpcSetPoint> mEnemySetPointList;  // +0x88
    atn::SimpleArray<gs::NpcSetPoint> mFriendSetPointList;  // +0x90
    atn::SimpleArray<gs::MovePoint> mMovePointList;           // +0x98
    atn::SimpleArray<gs::ConnectPackList> mPointConnectList;  // +0xA0, one for every MovePoint, memory name
                                                              // "ScenePointConnect"
    int mHidePointNum;                                        // +0xA8, number of HidePoints
    atn::SimpleArray<gs::HidePoint> mHidePointList;           // +0xAC
    atn::SimpleArray<gs::HidePointConnectCenter> mHideWallList;  // +0xB4
    atn::SimpleArray<gs::HidePointConnect> mHideWayList;  // +0xBC, ways from one wall to another
    atn::SimpleArray<gs::InteractionPoint> mInteractionPointList;  // +0xC4
    atn::SimpleArray<gs::InteractionPointConnect> mInteractionConnectionList;  // +0xCC
    atn::SimpleArray<gs::AiUnit> mNpcAiList;            // +0xD4, the people of the crowd
    atn::SimpleArray<gs::ConstrainModel> mConstrainModelList;  // +0xDC
    atn::SimpleArray<gs::EventBox> mEventBoxList;       // +0xE4
    atn::SimpleArray<gs::EventSphere> mEventSphereList;  // +0xEC
    atn::SimpleArray<gs::AiArea> mAiAreaList;           // +0xF4
    atn::SimpleArray<gs::AttentionPoint> mAttentionPointList;  // +0xFC
    atn::SimpleArray<gs::GimmickPoint> mGimmickList;    // +0x104
    atn::SimpleArray<gs::CameraBox> mCameraBoxList;     // +0x10C
    atn::SimpleArray<gs::BgmBox> mBgmBoxList;           // +0x114
    GameMessageList mMessages;                          // +0x11C, texts of the scene
    GameEventScript* mEventScript;                      // +0x134
    int mUnk138;                                        // +0x138, -1, only set by the constructor
    float mUnk13C;                                      // +0x13C, 1, only set by the constructor
    const gs::BgmBox* mBgmBox;                          // +0x140, box that has set the music
    const db::MapIDTable* mMapIdTable;                  // +0x144
    atn::SimpleArray<gs::CharaTeam> mFriendTeamList;    // +0x148
    atn::SimpleArray<gs::CharaTeam> mEnemyTeamList;     // +0x150
    atn::SimpleArray<gs::PointGroup<gs::MovePoint> > mMovePointGroupList;  // +0x158
    atn::SimpleArray<gs::PointGroup<gs::HidePoint> > mHidePointGroupList;  // +0x160
    atn::SimpleArray<gs::PointGroup<gs::WarpPoint> > mWarpPointGroupList;  // +0x168
    atn::SimpleArray<gs::CharaPointGroup<gs::NpcSetPoint> > mFriendGroupList;  // +0x170
    atn::SimpleArray<gs::CharaPointGroup<gs::NpcSetPoint> > mEnemyGroupList;  // +0x178
    atn::SimpleArray<int> mEventIdList;                            // +0x180, numbers for the Event::Manager
    atn::SimpleArray<GimmickCommon*> mEventBoxGimmicks;            // +0x188, the treasure boxes made by 0x803CA604
    atn::static_vector<ComEvFreezeParam, 256> mComEvFreezeParams;  // +0x190
    atn::MotionSetRefHolder mMotionSet;                            // +0x994, /levels/%s.pk;
                                                                   // the class is used for all .pk files
    atn::MotionSetRefHolder mTmpMotionSets[6];                     // +0x998, /levels/%s_tmp.pk
                                                                   // to _tmp5.pk or town_sp.pk
    GameSaveData* mSaveData;                                       // +0x9B0, set by GameTask::Query (0x80367464)
    unsigned char mUnk9B4[0x4];                                    // +0x9B4, never used
};

// Inlined in Em203GreaterDaemon::FlyToNextPoint.
inline int GameScene::GetNextPoint(int from, int to) const {
    return mPointConnectList[from - 1].GetNextNo(to - 1);
}

#endif  // GAMESCENE_H
