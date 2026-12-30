#pragma once
#ifndef SPECIALENEMYBASE_H
#define SPECIALENEMYBASE_H

#include "EnemyTask.h"
#include "atn/Csv.h"
#include "atn/LH_Binary.h"

// Abstract base of 17 enemies (Em006DarkMaster to EnemyTasha). The members end at 0x14D4, where those of a
// derived class start; no object of this class is allocated. Constructor 0x805A3C58, destructor 0x805A3D00,
// vtable 0x80797368 with 69 slots; slots 61 to 64 are null there, so they are pure.
//
// Slots 62, 66 and 67 have descriptive names. The names of Action::mState and mTimer are the debug labels
// that Em204BigMulue gives them.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class SpecialEnemyBase : public EnemyTask {
public:
    // sizeof 0x08, read from a text file by SpecialEnemyBase::ReadEventFlag. The name is descriptive.
    struct EventFlag {
        EventFlag() : mType(-1), mFlagNo(0) {}

        bool IsAssigned() const { return mType != -1; }    // weak at 0x802D0B6C, name descriptive

        int mType;    // +0x00, 1 for a global flag, 0 for a local flag
        int mFlagNo;  // +0x04, flag number
    };

    // State of the current action, sizeof 0x18. The constructor of SpecialEnemyBase and every SetActionMode clear all
    // of it; EnemyTasha has Clear out of line at 0x80357ED8. The names are descriptive.
    struct Action {
        Action() { Clear(); }

        void Clear() {
            mState = 0;
            mTimer = 0;
            mNextMode = 0;
            mHitId = 0;
            mIsEnd = 0;
            mEnableControlMotion = 0;
            mIgnoreDamage = 0;
            mNoForce = 0;
            mUnk10_08 = 1;
            mBreathTimer = 0;
        }

        int mState;                             // +0x00
        int mTimer;                             // +0x04
        int mNextMode;                          // +0x08
        int mHitId;                             // +0x0C, hit id returned by GetHitId
        unsigned int mIsEnd : 1;                // +0x10, the action is over
        unsigned int mEnableControlMotion : 1;  //        ControlMotion runs only while it is set
        unsigned int mIgnoreDamage : 1;         // PreDamaged returns false
        unsigned int mNoForce : 1;              // PreDamaged clears the force of the attack
        unsigned int mUnk10_08 : 1;             // only set to 1, never read
        unsigned int mUnk10_07 : 27;            // never used
        int mBreathTimer;                       // +0x14, only used by Em312DarkServant
    };

    // sizeof 0x08, written by slot 66 and read by slot 67. The name is descriptive.
    struct SyncState {
        int mActionMode;   // +0x00
        int mActionState;  // +0x04
    };

    // Point of a big enemy that the player can aim at with the camera. sizeof 0x20, passed to
    // SpecialEnemyBase::ShowTargetPoint by Em301LShade (+0x1658). The name is descriptive.
    struct TargetPoint {
        TargetPoint() : mMatrix(0), mOffset(0.0f, 0.0f, 0.0f), mRadius(0.0f), mEnable(false) {}

        const atn::Matrix3x4* mMatrix;  // +0x00, matrix of a node, 0 if there is none
        atn::Vector3 mOffset;           // +0x04, from the position of the matrix
        float mRadius;                  // +0x10
        EventFlag mAimFlag;             // +0x14, set when the player aims at it (0x802D2238)
        bool mEnable;                   // +0x1C
    };

    // Values of db::CharaIdTable +0x24, numbers of the names in the table 0x807636B8.
    enum TYPE {
        TYPE_NONE,
        TYPE_NECROMANCER,
        TYPE_EM002,
        TYPE_EM002_01,
        TYPE_EM003,
        TYPE_EM005,
        TYPE_EM006,
        TYPE_EM101_ELDER,
        TYPE_EM101_ELDER_SECOND,
        TYPE_EM101_LITTLE,
        TYPE_EM101_LITTLE_SECOND,
        TYPE_EM201,
        TYPE_EM202,
        TYPE_EM202_01,
        TYPE_EM202_BASE,
        TYPE_EM202FOREST,
        TYPE_EM202MOTHERS,
        TYPE_EM203,
        TYPE_EM203_RED,
        TYPE_EM203_RED_MP,
        TYPE_EM204,
        TYPE_EM204_BIG,
        TYPE_EM204_MP,
        TYPE_EM205,
        TYPE_EM206,
        TYPE_EM206_MP,
        TYPE_EM208,
        TYPE_EM209_SMALL,
        TYPE_EM209_BIG,
        TYPE_EM301,
        TYPE_EM302,
        TYPE_EM303,
        TYPE_EM302_MP,
        TYPE_EM303_MP,
        TYPE_EM305,
        TYPE_EM305_MP,
        TYPE_EM306,
        TYPE_EM308,
        TYPE_EM308_INVERT,
        TYPE_EM309,
        TYPE_EM309_SIMPLE,
        TYPE_EM310,
        TYPE_EM312,
        TYPE_EM314,
        TYPE_EM315,
        TYPE_EM316,
        TYPE_EM316_LAST,
        TYPE_EM401_01,
        TYPE_EM403,
        TYPE_EM601_BIT,
        TYPE_QUADRUPED,
        TYPE_COPYROBOT,
        TYPE_LIVING_ARMOR,
        TYPE_CHASER,
        TYPE_CHASER_NPC,
        TYPE_EM_TRISTA,
        TYPE_LAST_COCOON_EGG,
        TYPE_LAST_COCOON_CHRYSALIS,
        TYPE_LAST_COCOON_QUADRUPED,
        TYPE_LAST_COCOON_IMAGO,
        TYPE_LAST_COCOON_IMAGO_FINAL,
        TYPE_EM_QUARK,
        TYPE_EM_QUARK_STAND,
        TYPE_EM_JILL,
        TYPE_EM_TASHA,
        TYPE_ZANGURG_FINAL,
        TYPE_FR_ARGANAN,
        TYPE_EM_FIELD_MAGICIAN,
        TYPE_EM002_02_SKELTON_KING,
        TYPE_EM_SEA_LIZERD,
        TYPE_EM_QUARK_1ST,
        TYPE_EM_QUARK_2ND,
        TYPE_EM_LIZERD_BLADE,
    };

    SpecialEnemyBase(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~SpecialEnemyBase();                         // slot 0  0x805A3D00
    virtual void ControlMotion() {                       // slot 7  0x8025589C
        if (mAction.mEnableControlMotion) {
            EnemyTask::ControlMotion();
        }
    }
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x805A4018
    virtual void DamagedSub(AttackInfo& info) {}         // slot 14 0x804F2C44
    // The names of slots 60, 61 and 63 to 65 are descriptive.
    virtual bool CanFight();                             // slot 60 0x805A3F5C, new
    virtual void StartIdle() = 0;                        // slot 61, new
    virtual void SetActionMode(int mode) = 0;            // slot 62, new
    virtual void UpdateActionMode() = 0;                 // slot 63, new
    virtual void UpdateAction() = 0;                     // slot 64, new
    virtual int PreDamaged(AttackInfo& info);           // slot 65 0x805A3FCC, new
    virtual void GetSyncState(SyncState* state);         // slot 66 0x805A4F5C, new
    virtual void SetSyncState(const SyncState* state);   // slot 67 0x805A4F70, new
    // Of the 16 bytes for these two, see atn/net/WireFormat.h. Not a part of the original game.
    virtual const char* GetSyncLayout() const { return "w2 b8"; }
    virtual void DamagedSubRemote(AttackInfo& info);     // slot 68 0x805A4F84, new, name descriptive

    // Creates the enemy class for the character id of the point; 0 if there is none.
    static EnemyTask* CreateEnemy(atn::Task* parent, const gs::NpcSetPoint* point);  // 0x805A5378, name descriptive

    // Writes the "db_name=" entry of the text to name.
    int GetDbName(char* name, const char* userData);  // 0x805A3D6C, name descriptive
    void UpdateDead();  // 0x805A40BC, name descriptive
    void AlertByDamage(AttackInfo& info);  // 0x805A418C, name descriptive
    void UpdateAutoMove();  // 0x805A4258, name descriptive
    // Counts the opponents that stand in front of this character: distance, angle on each side in degrees, and
    // rotation of the direction around y.
    int CountOpponentsInFront(float distance, float angle, float rotation);  // 0x805A45FC, name descriptive
    void ReadEventFlag(EventFlag& flag, atn::CsvBase<char, ',', '\r', '"'>& csv);  // 0x805A4984, name descriptive
    int GetEventFlag(const EventFlag& flag) const;  // 0x805A49E8, name descriptive
    void SetEventFlag(const EventFlag& flag, int value);  // 0x805A4A20, name descriptive
    // Shows the mark of the point on the screen. Returns true, with a sound, while the camera points at it.
    bool ShowTargetPoint(const TargetPoint& point);  // 0x805A4A58, name descriptive
    // Starts a motion. The order of the float among the int arguments cannot be seen in the code.
    void PlayMotion(int motionNo, float speed, float blend, int loop, int force);  // 0x805A4F20, name descriptive
    // Damages the fragile objects in front of a position. The angle is the whole opening in radians.
    // 0x805A507C, name descriptive
    static void DamageGimmicks(atn::Vector3 position, atn::Vector3 direction, int damage, float distance, float angle);
    // Number of the type with this name, 0 if there is none.
    static int FindTypeByName(const char* name);  // 0x805A52F8, name descriptive
    // Adds the position, rotation, scale and speed to a debug folder.
    void AddTransformMindows(atn::MindowsFolder* folder);  // 0x805A5224, name descriptive

    const gs::NpcSetPoint* mSetPoint;  // +0x14B0
    atn::LH_Binary mDbFile;            // +0x14B4
    Action mAction;                    // +0x14BC
};

#endif  // SPECIALENEMYBASE_H
