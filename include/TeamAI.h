#pragma once
#ifndef TEAMAI_H
#define TEAMAI_H

#include <stdint.h>

#include "gs/ScenePoint.h"

class BattleCharaTask;
class CharaTask;
class TeamAI;

// Intrusive tree node for teams (0x805B3658, 0x805B3CE0); sizeof 0x10. The name is descriptive.
// The names of the members are descriptive, unless a comment says something else.
struct TeamNode {
    TeamNode() : mParent(0), mFirstChild(0), mPrev(0), mNext(0) {}

    void Clear() {
        mNext = 0;
        mPrev = 0;
        mFirstChild = 0;
        mParent = 0;
    }

    TeamNode* mParent;      // +0x00: parent node
    TeamNode* mFirstChild;  // +0x04
    TeamNode* mPrev;        // +0x08
    TeamNode* mNext;        // +0x0C
};

// Characters of a scene that act together: runs the team commands of the event scripts one after the other. sizeof
// 0x37C, constructor 0x805B37FC. The class name is in LastWorld_tools.rso (TeamAI::TeamAI) and in the error text of
// 0x805B1C88; the names of the members and of the nested types are descriptive.
class TeamAI : public TeamNode {
public:
    // Values of mTargetType: the characters whose hate is doubled. Names descriptive.
    enum {
        TARGET_TYPE_ANY = 0,
        TARGET_TYPE_LEAST_HP = 1,
        TARGET_TYPE_MOST_HP = 2,
        TARGET_TYPE_LEADERS = 3,
        TARGET_TYPE_SWORDS = 4,
        TARGET_TYPE_CROSSBOWS = 5,
        TARGET_TYPE_MAGIC_ARMS = 6  // with a weapon of ArmsParam::CATEGORY_MAGIC
    };
    // Bit of mWaitFlags. The name is descriptive.
    enum {
        WAIT_FLAG_MOVE = 1  // until a movement is over
    };
    // Values of InfoCommand::mInfo and of mInfo of the script commands 35 and 36. Names descriptive, from the members.
    enum {
        INFO_HP_RATE = 0, INFO_MEMBER_RATE = 1, INFO_LEADER_HP_RATE = 2, INFO_AI_TYPE = 3, INFO_BATTLE_MODE = 4,
        INFO_AREA_ID = 5, INFO_BASE_AREA_ID = 6
    };
    // Queue in an array that is used in a circle: elements are added at one end or at the other one, the last one is
    // the next to be read.
    template <typename T, int SIZE>
    struct RingBuffer {
        RingBuffer() : mBack(0), mFront(SIZE - 1) {}

        void clear() {
            mBack = 0;
            mFront = SIZE - 1;
        }
        bool full() const { return mBack == mFront; }
        void push_back(T value) {
            if (!full()) {
                mData[mBack] = value;
                mBack++;
                if (mBack >= SIZE) {
                    mBack -= SIZE;
                }
            }
        }
        void push_front(const T& value) {
            // BUG: full() is not tested as in push_back. One element more, and the full buffer counts as empty.
            mData[mFront] = value;
            mFront--;
            if (mFront < 0) {
                mFront += SIZE;
            }
        }
        bool empty() const {
            int last = mBack - 1;
            if (last < 0) {
                last += SIZE;
            }
            return last == mFront;
        }
        T& back() {
            int last = mBack - 1;
            if (last < 0) {
                last += SIZE;
            }
            return mData[last];
        }
        T* GetNext() { return empty() ? 0 : &back(); }
        void pop_back() {
            mBack--;
            if (mBack < 0) {
                mBack += SIZE;
            }
        }

        // The elements from the last one to the first one without removing them; 0 at the end. Inlined in
        // GameSceneSaveData::Save.
        int GetPrevIndex(int index) const {
            index--;
            if (index < 0) {
                index += SIZE;
            }
            return index;
        }
        int GetIndex(const T* element) const {
            // An element in front of the array wraps to a huge number: compare before it becomes an int.
            uintptr_t index = ((uintptr_t)element - (uintptr_t)mData) / sizeof(T);
            if (index < (uintptr_t)SIZE) {
                return (int)index;
            }
            return -1;
        }
        const T* GetLast() const {
            return empty() ? 0 : &mData[GetPrevIndex(mBack)];
        }
        const T* GetPrev(const T* element) const {
            int index = GetIndex(element);
            if (index == -1) {
                return 0;
            }
            index = GetPrevIndex(index);
            if (index == mFront) {
                return 0;
            }
            return &mData[index];
        }

        T mData[SIZE];  // +0x00
        int mBack;      // behind the last element
        int mFront;     // before the first element
    };

    // Commands of the event scripts, 0x805B38B8 to 0x805B40F8 make them.
    enum {
        COMMAND_MOVE = 28,         // 0x805AED78
        COMMAND_HIDE = 29,         // 0x805B191C
        COMMAND_FLAG = 32,         // 0x805B1AA0
        COMMAND_AIM_GIMMICK = 33,  // 0x805B1C88
        COMMAND_AIM_CHARA = 34,    // 0x805B1E60
        COMMAND_GET_INFO = 35,     // 0x805B2290
        COMMAND_SET_INFO = 36      // 0x805B202C
    };
    // The members go to the points of a group.
    struct MoveCommand {
        // Values of mPointType. Names descriptive, from the types of the points.
        enum { POINT_MOVE = 0, POINT_HIDE = 1, POINT_WARP = 2 };
        // Bit of mFlags. The name is descriptive.
        enum {
            FLAG_NO_LEADER = 4  // the leader stays
        };
        union {                    // +0x00, a group of the type mPointType
            const gs::PointGroup<gs::MovePoint>* mMovePoints;
            const gs::PointGroup<gs::HidePoint>* mHidePoints;
            const gs::PointGroup<gs::WarpPoint>* mWarpPoints;
        };
        unsigned int mFlags;       // +0x04
        unsigned char mPointType;  // +0x08, POINT_
        unsigned char mWait;       // +0x09, see TeamAI::IsMoveFinished
        unsigned char mSelect;     // +0x0A, how the points are given to the members
    };
    struct FlagCommand {
        enum { FLAG_LOCAL = 0, FLAG_GLOBAL = 1 };
        enum { VALUE_NUMBER = 0, VALUE_LOCAL = 1, VALUE_GLOBAL = 2, VALUE_RANDOM = 3 };

        int mIndex;                // +0x00
        int mValue;                // +0x04
        unsigned char mFlagType;   // +0x08, FLAG_
        unsigned char mValueType;  // +0x09, VALUE_
        unsigned char mOperator;   // +0x0A
    };
    struct AimGimmickCommand {
        // Values of mType. Names descriptive.
        enum {
            MEMBERS_ALL = 0,
            MEMBERS_LIVING = 1,
            MEMBERS_MAGICIAN = 2  // GetMagician
        };
        int mGimmickId;  // +0x00
        int mNo;         // +0x04
        int mType;       // +0x08, MEMBERS_
    };
    struct AimCharaCommand {
        // Values of mType. Names descriptive.
        enum { MEMBERS_ALL = 0, MEMBERS_LIVING = 1, MEMBERS_NEAREST = 2 };
        CharaTask* mTarget;   // +0x00
        unsigned char mType;  // +0x04, MEMBERS_
    };
    struct InfoCommand {
        int mValue;           // +0x00, or the index of the flag
        unsigned char mType;  // +0x04, FlagCommand::VALUE_ or FlagCommand::FLAG_
        unsigned char mInfo;  // +0x05, INFO_
    };
    struct Command {
        unsigned short mType;   // +0x00
        unsigned short mUnk02;  // +0x02, never used
        union Data {
            MoveCommand mMove;
            FlagCommand mFlag;
            AimGimmickCommand mAimGimmick;
            AimCharaCommand mAimChara;
            InfoCommand mInfo;
        } mData;  // +0x04
    };

    TeamAI()
        : mCharaTeam(0), mPointMemberSum(0), mSide(0xFF), mWaitFlags(0), mAIType(0), mBattleMode(0), mAreaID(0),
          mTargetMode(0), mTargetType(TARGET_TYPE_ANY), mAttackerMax(2), mState(0), mMemberNum(0) {}

    void SetTeam(int side, const gs::CharaTeam* team);  // 0x805AE270, name descriptive
    void FindMembers();  // 0x805AE3C8, name descriptive: finds the members again
    float GetHpRate();                    // 0x805AE458, name descriptive: HP of the members, 0 to 100
    float GetMemberRate();                // 0x805AE5EC, name descriptive: members that are left, 0 to 100
    float GetLeaderHpRate();              // 0x805AE750, name descriptive: HP of the leader, 0 to 100
    int GetActiveMemberNum() const;             // 0x805AE7B8, name descriptive: number of members that can act
    void SetHpRate(int value);                  // 0x805AE868, name descriptive: sets the HP of the members
    void SetAIType(unsigned int value);  // 0x805AE9BC, name descriptive
    void SetBattleMode(int value);  // 0x805AE9D4, name descriptive
    void SetAreaID(int value);    // 0x805AEA0C, name descriptive
    void SetBaseAreaID(int value);  // 0x805AEA44, name descriptive
    void AddCommand(Command& command);  // 0x805AEA74, name descriptive
    void ClearCommands();                       // 0x805AEAC4, name descriptive: removes the commands
    int IsMoveFinished(int wait) const;         // 0x805AEB38, name descriptive: is the movement over
    // 0x805AEC50, name descriptive: adds the members to a list, returns their number
    int ListMembers(CharaTask** list, int count) const;
    void ExecMoveCommand(MoveCommand& command);  // 0x805AED78, name descriptive
    void ExecHideCommand(MoveCommand& command);  // 0x805B191C, name descriptive
    void ExecFlagCommand(FlagCommand& command);  // 0x805B1AA0, name descriptive
    void ExecuteAimGimmick(AimGimmickCommand& command);
    void ExecAimCharaCommand(AimCharaCommand& command);  // 0x805B1E60, name descriptive
    void ExecSetInfoCommand(InfoCommand& command);  // 0x805B202C, name descriptive
    // 0x805B2290, name descriptive: stores a value of the team in a flag
    void ExecGetInfoCommand(InfoCommand& command);
    void ExecCommands();                        // 0x805B2564, name descriptive: every frame
    // 0x805B27A4, name descriptive: what the members think of the characters of the other teams
    void UpdateHate();

    // The next functions are always inlined.
    CharaTask* GetLeader() const { return mCharaTeam != 0 ? mCharaTeam->mLeader : 0; }
    unsigned int GetCharaTeamAIType() const { return mCharaTeam != 0 ? mCharaTeam->mAIType : 0; }
    CharaTask* GetMagician() const;  // the first member with magic, or the first one
    CharaTask* GetNearestChara(const CharaTask* target) const;  // inlined in 0x805B1E60, the name is descriptive
    CharaTask* GetMember(int index) const { return mMembers[index]; }  // inlined in 0x8001A464, the name is descriptive
    int GetSide() const { return mSide; }
    int GetTeamId() const { return mCharaTeam != 0 ? mCharaTeam->mId : 0; }

    const RingBuffer<Command, 32>& GetCommands() const { return mCommands; }  // inlined in 0x803B9804, descriptive
    RingBuffer<Command, 32> mCommands;   // +0x010
    const gs::CharaTeam* mCharaTeam;     // +0x218: 0
    unsigned char mPointMemberNums[32];  // +0x21C: number of members at every point of a group
    unsigned char mPointMemberSum;       // +0x23C: sum of mPointMemberNums
    unsigned char mSide;                 // +0x23D: 0xFF, CharaTask::TYPE_ENEMY or TYPE_FRIEND after 0x805AE270
    unsigned char mWaitFlags;            // +0x23E: 0, WAIT_FLAG_ bits
    unsigned char mAIType;               // +0x23F: 0, up to 2
    unsigned char mBattleMode;           // +0x240: 0, CharaAIData::mBattleMode of the members
    unsigned char mAreaID;               // +0x241: 0, CharaAIData::mAreaID of the members
    unsigned char mBaseAreaID;           // +0x242: CharaAIData::mBaseAreaID of the members, second number of the label
                                         // "AreaID %d / %d"
    unsigned char mTargetMode;           // +0x243: 0, selects mAttackerMax
    unsigned char mTargetType;           // +0x244: 0, TARGET_TYPE_, characters that are attacked first
    unsigned char mAttackerMax;          // +0x245: 2
    int mState;                          // +0x248: 0
    unsigned char mMemberNum;            // +0x24C: 0, number of the members
    CharaTask* mMembers[32];             // +0x250: members (GameEventScript::ExecComCallTeam)
    CharaTask* mUnk2D0[32];              // +0x2D0, never read
    RingBuffer<unsigned char, 32> mTgtCtrlMode;  // +0x350
    int mIsChanged;                     // +0x378: something for TeamAI::UpdateHate has changed

private:
    // One instance for every type of point.
    template <typename T>
    int SelectPoint(int index, T* const* points, int select);
    template <typename T>
    void MoveToPoints(int pointType, const gs::PointGroup<T>* group, unsigned int flags, int select);
};

#endif  // TEAMAI_H
