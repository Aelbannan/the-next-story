#pragma once
#ifndef BULLET_H
#define BULLET_H

#include "atn/Matrix3x4.h"
#include "atn/Vector3.h"

class Bullet;
class CharaTask;
class HomingParam;
struct SkillEffect;

namespace atn {
class EffFile;
class EfpFile;
struct ColliResult;
}  // namespace atn

namespace db {
struct Skill;
}

// What a bullet looks like and does, sizeof 0x1C. The name is in LastWorld_tools.rso.
// The names of the members are descriptive, unless a comment says something else.
struct BulletParam {
    BulletParam() : mForce(0.1f), mEff(0), mExplodeEfp(0), mWaitFrame(0), mDistanceMax(0.0f), mExplodeScale(1.0f) {}

    float mForce;                     // +0x00
    const atn::EffFile* mEff;         // +0x04, played by Bullet::ShootMain while the bullet flies, may be null
    const atn::EfpFile* mExplodeEfp;  // +0x08, tested only (0x801109C8)
    const db::Skill* mSkill;          // +0x0C
    int mWaitFrame;                   // +0x10, frames until it flies
    float mDistanceMax;               // +0x14, longest way, used if it is above 1
    float mExplodeScale;              // +0x18, scale of mExplodeEfp
};

// Parameter of EVENT_SHOT of the EventHookList. The names are descriptive.
struct BulletEvent {
    CharaTask* mOwner;           // +0x00
    int mSkill;                  // +0x04
    atn::Vector3 mPosition;      // +0x08
    atn::Vector3 mDirection;     // +0x14
    unsigned int mFlags;         // +0x20
    const HomingParam* mHoming;  // +0x24
};

// Projectile of a skill, sizeof 0xA0. Vtable 0x80779F10. BattleTask owns 256 of them. The class name is in
// LastWorld_tools.rso.
// The names of the members are descriptive, unless a comment says something else.
class Bullet {
public:
    // Bits of mFlags and of the flags of BattleTask::Throw. Names descriptive, from Bullet.cpp.
    enum {
        FLAG_ONLY_CHARAS = 2,
        FLAG_STAY = 4,                    // stays for a while after the hit
        FLAG_SPHERE = 0x10,               // tested as a sphere
        FLAG_STICK = 0x20,                // sticks to what it hits
        FLAG_CLEAR_EFFECT = 0x40,
        FLAG_NO_DAMAGE = 0x80,            // copy of the bullet of another console
        FLAG_GUARDABLE = 0x100,
        FLAG_NO_CHARAS = 0x200,
        FLAG_REFLECT = 0x400,
        FLAG_PASS_WALLS = 0x800,
        FLAG_EXPLODE_NO_DAMAGE = 0x1000,
        FLAG_ONLY_TARGET = 0x2000,
        FLAG_USED = 0x10000,
        FLAG_HIT = 0x20000,
        FLAG_WAIT = 0x40000,
        FLAG_NODE_DIRECTION = 0x80000,    // with FLAG_STICK: turns with the node
        FLAG_EXPLODE = 0x100000,          // explodes at the end of the wait
        FLAG_BOUNCED = 0x200000,          // hits nothing more
        FLAG_END_AT_TARGET = 0x400000,
        FLAG_RISE = 0x800000,
        FLAG_NO_HIT_EFFECT = 0x1000000,
        FLAG_ENDED = 0x2000000
    };
    Bullet();                                       // 0x8010ED4C
    virtual ~Bullet();                              // slot 0 0x8010EE38
    // The names of the slots are descriptive.
    virtual void End(int record, int unused);       // slot 1 0x8010F30C, ends the bullet
    virtual void Execute();                         // slot 2 0x8010F720, checks what the bullet hits
    // Moves the bullet by one frame. Only the version of HomingBullet reads the matrix.
    virtual void Move(const atn::Matrix3x4* matrix);    // slot 3 0x8010FF74
    virtual void ClearUsed() { mFlags &= ~FLAG_USED; }  // slot 4 0x80101330, clears the in-use flag

    // Called at 0x80110990 with the character that is hit. Does the bullet go on after it?
    virtual int HitChara(CharaTask* chara, const atn::Vector3& position);  // slot 5 0x80112218
    // Throws the bullet back from position to its owner. The direction that is passed is not used.
    virtual void Reflect(CharaTask* chara, const atn::Vector3& position, atn::Vector3 direction);  // slot 6 0x80110768
    virtual CharaTask* GetTarget();                 // slot 7 0x80110760, target of a homing bullet

    // Fires the bullet. The speed is taken from the skill if it is not above 0.
    void Shoot(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
               CharaTask* owner, int hitId, unsigned int flags, float speed);  // 0x8010EE78, name descriptive
    // The same for a skill effect in place of the owner.
    // 0x8010EFC8, name descriptive
    void ShootFromEffect(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                         SkillEffect* effect, int hitId, unsigned int flags, float speed);
    // The same with only the type of the owner.
    void ShootFromType(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                       int ownerType, int hitId, unsigned int flags, float speed);  // 0x8010EFF0, name descriptive
    void PlayBulletEffect(const BulletParam& param);  // 0x8010F26C, name descriptive
    void StopBulletEffect();                     // 0x8010F41C, name descriptive: ends its effects

    BulletParam GetParam() const { return mParam; }  // inlined at 0x80196A98, the name is descriptive
    // Inlined in chr::ControlHitBackBullet::Execute, the names are descriptive.
    const atn::Vector3& GetPosition() const { return mPosition; }
    CharaTask* GetOwner() const { return mOwner; }
    bool IsUsed() const { return (mFlags & FLAG_USED) == FLAG_USED; }  // inlined at 0x801010A0, the name is descriptive

    // Inlined at 0x803402C0 and 0x804662A0, the names are descriptive.
    void AddFlags(unsigned int flags) { mFlags |= flags; }
    const atn::Vector3& GetVelocity() const { return mVelocity; }  // inlined in 0x8056C3DC, name descriptive
    void SetVelocity(const atn::Vector3& velocity) { mVelocity = velocity; }
    float GetDistance() const { return mDistance; }

    // Inlined in BattleTask::CountHitBullets, the names are descriptive.
    void ClearEnded() {  // inlined in BattleTask::Execute, name descriptive
        if (IsEnded()) {
            mFlags &= ~FLAG_ENDED;
        }
    }
    // Inlined in gmk::DropItem::Execute and BattleTask::Execute, the names are descriptive.
    bool IsEnded() const { return (mFlags & FLAG_ENDED) == FLAG_ENDED; }  // name descriptive: flag that only End sets
    bool IsBounced() const { return (mFlags & FLAG_BOUNCED) == FLAG_BOUNCED; }  // name descriptive
    bool IsHit() const { return (mFlags & FLAG_HIT) == FLAG_HIT; }
    CharaTask* GetHitChara() const { return mHitChara; }

protected:
    // The part shared with HomingBullet. A new hit id is taken if hitId is negative.
    void ShootMain(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction, int hitId,
                   unsigned int flags, int record, float speed);  // 0x8010F018, name descriptive
    void UpdateMatrix();                                          // 0x8010F4BC, name descriptive, updates mMatrix

    // The attack around position when a bullet with mExplodeEfp ends or hits.
    void Explode(const atn::Vector3& position, const atn::Vector3& direction);

    // The bullet stays in the character that is hit: position and velocity become relative to its node.
    void Stick(const atn::Matrix3x4& matrix);

    // What the bullet hits on its way since the frame before.
    void CheckHits();                                // 0x801100A0, name descriptive: characters, gimmicks and the map
    void HitEntry(const atn::ColliResult& entry);    // 0x80110858, name descriptive: the hit itself
    void CheckMapHit();  // 0x801120B0, name descriptive: only the map, for db::SkillBase::LAUNCH_DIFFUSE
    void CheckMapHitEffect();                        // 0x80112174, name descriptive: only the map, for a skill effect

    unsigned int mFlags;         // +0x04, 0x10000: in use
    atn::Vector3 mPosition;      // +0x08
    atn::Vector3 mLastPosition;  // +0x14, position of the frame before
    atn::Vector3 mVelocity;      // +0x20, for a frame of GetFrameStep 1
    atn::Matrix3x4 mMatrix;      // +0x2C
    BulletParam mParam;          // +0x5C
    float mDistance;             // +0x78, distance flown
    int mHitId;                  // +0x7C
    float mSpeed;                // +0x80
    int mOwnerKind;              // +0x84, 0: fired by mOwner, 1: by mOwnerEffect
    CharaTask* mOwner;           // +0x88
    SkillEffect* mOwnerEffect;   // +0x8C, gets the position that is hit (Bullet::CheckMapHitEffect)
    int mOwnerType;              // +0x90
    float mEndTime;              // +0x94, frames until the bullet ends, negative before it hits
    int mWaitFrame;              // +0x98, starts as mWaitFrame of the parameters
    CharaTask* mHitChara;        // +0x9C, character hit
};

#endif  // BULLET_H
