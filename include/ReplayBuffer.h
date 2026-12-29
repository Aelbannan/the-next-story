#pragma once
#ifndef REPLAYBUFFER_H
#define REPLAYBUFFER_H

#include "Bullet.h"
#include "atn/EffectManager.h"
#include "atn/Matrix3x4.h"
#include "atn/Model.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

class CharaTask;
class GimmickCommon;

namespace atn {
class Motion;
}

// Numbers with 16 bits: sign, five bits of exponent, ten of mantissa. The names in this header are descriptive, except
// ReplayBuffer and atn::EffectManagerCallback (type information at 0x80795834 and 0x80795848).
inline short FloatToHalf(float value) {
    unsigned int bits = *(unsigned int*)&value;
    if (bits == 0) {
        return 0;
    }
    int exponent = ((bits >> 23) & 0xFF) - 0x70;
    if (exponent < 0) {
        return 0;
    }
    if (exponent > 31) {
        exponent = 31;
    }
    return ((bits >> 16) & 0x8000) | ((exponent & 0x1F) << 10) | ((bits >> 13) & 0x3FF);
}

inline float HalfToFloat(short half) {
    if (half == 0) {
        return 0.0f;
    }
    unsigned int bits = (half & 0x8000) << 16;
    unsigned char exponent = ((half >> 10) & 0x1F) + 0x70;
    bits |= (half & 0x3FF) << 13;
    bits |= exponent << 23;
    return *(float*)&bits;
}

// sizeof 6.
struct HalfVector {
    HalfVector& operator=(const atn::Vector3& vector) {
        x = FloatToHalf(vector.x);
        y = FloatToHalf(vector.y);
        z = FloatToHalf(vector.z);
        return *this;
    }
    operator atn::Vector3() const { return atn::Vector3(HalfToFloat(x), HalfToFloat(y), HalfToFloat(z)); }

    short x;  // +0x00
    short y;  // +0x02
    short z;  // +0x04
};

// sizeof 0x18.
struct HalfMatrix {
    HalfMatrix& operator=(const atn::Matrix3x4& matrix) {
        for (unsigned int i = 0; i < 12; i++) {
            m[i / 4][i % 4] = FloatToHalf(matrix.m[i / 4][i % 4]);
        }
        return *this;
    }
    operator atn::Matrix3x4() const {
        atn::Matrix3x4 matrix;
        for (unsigned int i = 0; i < 12; i++) {
            matrix.m[i / 4][i % 4] = HalfToFloat(m[i / 4][i % 4]);
        }
        return matrix;
    }

    short m[3][4];  // +0x00
};

// One atn::Model::MotionSet, sizeof 0x18. Written by ReplayChara::SetMotions and ReplayGimmick::SetMotions,
// read by SetRecordedPose.
struct ReplayMotion {
    atn::Motion* mMotion;       // +0x00
    atn::Motion* mPrevMotion;   // +0x04
    short mMotionNo;            // +0x08
    short mFrame;               // +0x0A, half
    short mSpeed;               // +0x0C, half
    short mPrevFrame;           // +0x0E, half
    signed char mLoop;          // +0x10
    unsigned char mBlend;       // +0x11, the next five are 255 times the value
    unsigned char mBlendSpeed;  // +0x12
    unsigned char mBlendMax;    // +0x13
    unsigned char mWeight;      // +0x14
    unsigned char mPrevBlend;   // +0x15
};

// Pose of a character, sizeof 0x8C.
struct ReplayChara {
    void SetMotions(const atn::Model& model);  // 0x8056BAA8, name descriptive: takes over the motions

    CharaTask* mChara;         // +0x00
    signed char mArmsNo;       // +0x04, CharaTask +0x674
    signed char mLodNo;        // +0x05
    signed char mMotionNum;    // +0x06, atn::Model::mActiveSetNum
    signed char mIsTwist;      // +0x07, CharaTask::IsHidingAtSide: the spine is turned by mAngle
    HalfMatrix mMatrix;        // +0x08
    ReplayMotion mMotions[4];  // +0x20
    HalfVector mReference;     // +0x80, translation of the node "reference"
    unsigned short mFlags;     // +0x86, atn::MotionBuffer::mFlags of this node
    short mAngle;              // +0x88, half: direction of CharaTask +0xFA4 against the rotation of the character
};

// Pose of a gimmick, sizeof 0x38.
struct ReplayGimmick {
    void SetMotions(const atn::Model& model);  // 0x8056D610, name descriptive: takes over the motion

    GimmickCommon* mGimmick;  // +0x00
    atn::Model* mModel;       // +0x04
    HalfMatrix mMatrix;       // +0x08
    ReplayMotion mMotions[1]; // +0x20
};

// Homing bullet, sizeof 0x14.
struct ReplayBullet {
    atn::Vector3 mPosition;  // +0x00
    HalfVector mRotation;    // +0x0C
};

// One recorded frame, sizeof 0x1808.
struct ReplayFrame {
    ReplayFrame() : mCharaNum(0), mGimmickNum(0) {}

    void AddChara(CharaTask* chara, const atn::Matrix3x4& inverse);  // 0x8056CB24, name descriptive: adds a character

    void SetBullets();  // inlined in ReplayBuffer::RecordFrame and RecordCurrent, the name is descriptive

    ReplayChara mCharas[15];     // +0x0000
    ReplayGimmick mGimmicks[60]; // +0x0834
    signed char mCharaNum;       // +0x1554
    signed char mGimmickNum;     // +0x1555
    ReplayBullet mBullets[32];   // +0x1558, those of BattleTask::mHomingBullet
    atn::Matrix3x4 mMatrix;      // +0x17D8, position of the player; the other matrices are relative to it
};

// Poses of the player and the npcs, kept by GameTask. sizeof 0x494. The name is in LastWorld_tools.rso, assigned by
// elimination.
class PlayersFrameBuffer {
public:
    PlayersFrameBuffer();  // 0x8056B38C
    ~PlayersFrameBuffer();  // 0x8056B398

    void Save();         // 0x8056B3D8, name descriptive: takes over the poses
    void Restore();      // 0x8056BD38, name descriptive: sets them

    void AddChara(CharaTask* chara, const atn::Matrix3x4& inverse);  // 0x8056B55C, name descriptive: adds a character

    ReplayChara mCharas[8];  // +0x000
    signed char mCharaNum;   // +0x460
    atn::Matrix3x4 mMatrix;  // +0x464
};

// What happens to a bullet, sizeof 0x44. Argument of
// ReplayBuffer::AddBulletCommand (0x8010EE78, 0x8010F30C, 0x80441610).
// The names of the members are descriptive, unless a comment says something else.
struct ReplayBulletCommand {
    enum Type { TYPE_FIRE, TYPE_END, TYPE_FIRE_HOMING, TYPE_END_HOMING };

    ReplayBulletCommand() {}

    int mType;                  // +0x00
    BulletParam mParam;         // +0x04
    atn::Vector3 mPosition;     // +0x20
    atn::Vector3 mDirection;    // +0x2C
    CharaTask* mOwner;          // +0x38
    SkillEffect* mOwnerEffect;  // +0x3C, Bullet::mOwnerEffect
    Bullet* mBullet;            // +0x40
};

// Records the last seconds of a battle, sizeof 0x5BDBC (0x8036CBA0). Vtable 0x80795828. The name is in the type
// information and in LastWorld_tools.rso.
class ReplayBuffer : public atn::EffectManagerCallback {
public:
    enum { FRAME_MAX = 45, EFFECT_MAX = 512, BULLET_MAX = 256 };

    // sizeof 0x68.
    struct EffectEntry {
        EffectEntry() : mFrame(-1) {}

        int mFrame;                                // +0x00, -1: free
        atn::EffectManagerCallback::Param mParam;  // +0x04
    };
    // sizeof 0x48.
    struct BulletEntry {
        BulletEntry() : mFrame(-1) {}

        int mFrame;                    // +0x00, -1: free
        ReplayBulletCommand mCommand;  // +0x04
    };

    ReplayBuffer();   // 0x8056BF90
    ~ReplayBuffer();  // 0x8056C39C

    void RecordFrame();                                // 0x8056C3DC, name descriptive
    // 0x8056D8CC, name descriptive: shows a frame, counted back in half frames
    void ShowFrame(int frame, int chara, int effect);
    void DrawFrame(int frame);                         // 0x8056F2FC, name descriptive: draws the models of a frame
    virtual void OnEffect(const atn::EffectManagerCallback::Param& param);  // slot 0, 0x8056F404
    void RecordCurrent(int charaOnly);                 // 0x8056F5B8, name descriptive: records mCurrent
    void StartReplay(int frame);                       // 0x80570258, name descriptive
    void EndReplay();                                  // 0x805704B0, name descriptive: goes back to mCurrent
    void AddBulletCommand(const ReplayBulletCommand& command);  // 0x805706C4, name descriptive
    void SetPause(int pause);                          // 0x80570A18, name descriptive
    void SetDisable(int disable);                      // 0x80570A44, name descriptive
    int IsFull();                                      // 0x80570A50, name descriptive: are all frames used
    void ClearFrames();                                // 0x80570A68, name descriptive: forgets the frames
    void RemoveEffects(const atn::EfpFile& efp);       // 0x80570A78, name descriptive: forgets the effects of a file

private:
    void FreeEffectEntries();            // 0x8056D070, name descriptive: frees effect entries
    // 0x8056D440, name descriptive: adds the gimmicks
    void RecordGimmicks(ReplayFrame* frame, const atn::Matrix3x4& inverse);
    void SetFrameModels(int frame);      // 0x8056DAD0, name descriptive
    void PlayEffects(int frame);  // inlined in ReplayBuffer::ShowFrame like the next one, the names are descriptive
    void PlayBullets(int frame);
    void EraseEffect(const atn::EffFile* file);  // inlined in ReplayBuffer::RemoveEffects, the name is descriptive
    void PlayHomingBullets(int frame);   // 0x8056E91C, name descriptive: sets the homing bullets
    void RestoreCurrent(int charaOnly);  // 0x8056FC28, name descriptive: sets mCurrent
    void FreeBulletEntries();            // 0x80570810, name descriptive: frees bullet entries

    int mFrame;                                                // +0x00004, counts up
    ReplayFrame mFrames[FRAME_MAX];                            // +0x00008, one in two frames
    ReplayFrame mCurrent;                                      // +0x43970
    int mFrameNo;                                              // +0x45178, next one in mFrames
    int mFrameNum;                                             // +0x4517C
    int mIsRecord;                                             // +0x45180, changes with every frame
    EffectEntry mEffects[EFFECT_MAX];                          // +0x45184
    atn::static_vector<EffectEntry*, EFFECT_MAX> mEffectList;  // +0x52184
    int mEffectNo;                                             // +0x52988, where the search for a free one starts
    int mUnk5298C;                                             // +0x5298C, 0, only set by the constructor
    int mEffectStart;                                          // +0x52990, first frame that still matters
    BulletEntry mBullets[512];                                 // +0x52994, only 256 are used
    atn::static_vector<BulletEntry*, BULLET_MAX> mBulletList;  // +0x5B994
    int mBulletNo;                                             // +0x5BD98
    int mUnk5BD9C;                                             // +0x5BD9C, 0, only set by the constructor
    int mBulletStart;                                          // +0x5BDA0
    int mIsReplayBullet;                                       // +0x5BDA4, bullets fired now are not recorded
    int mIsPause;                                              // +0x5BDA8
    int mPauseFrame;                                           // +0x5BDAC
    int mIsDisable;                                            // +0x5BDB0
    int mIsCurrent;                                            // +0x5BDB4, mCurrent is drawn
    float mTime;                                               // +0x5BDB8
};

#endif  // REPLAYBUFFER_H
