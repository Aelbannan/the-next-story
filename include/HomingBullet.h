#pragma once
#ifndef HOMINGBULLET_H
#define HOMINGBULLET_H

#include "Bullet.h"

// How a bullet follows its target, sizeof 0x24. The name is in LastWorld_tools.rso (argument of BattleTask::Throw).
// The names of the members are descriptive, unless a comment says something else.
class HomingParam {
public:
    HomingParam()
        : mTarget(0),
          mAcceleration(0.0f),
          mSpeed(-1.0f),
          mSpeedAddMax(10.0f),
          mTurnAngleMax(0.094247781f),
          mHomingTime(300.0f),
          mStraightTime(5.0f),
          mTargetNode(0),
          mHitId(-1) {}

    bool IsActive() const { return mHomingTime > 0.0f; }  // inlined at 0x80441A58; the name is descriptive

    CharaTask* mTarget;   // +0x00
    float mAcceleration;  // +0x04
    float mSpeed;        // +0x08, given to Bullet::ShootMain
    float mSpeedAddMax;   // +0x0C, how much faster than the skill's bullet speed it gets
    float mTurnAngleMax;  // +0x10, radians
    float mHomingTime;    // +0x14, frames in which it turns to the target
    float mStraightTime;  // +0x18, frames in which it flies straight on first
    int mTargetNode;      // +0x1C, node of the target (0x80441B40)
    int mHitId;           // +0x20, 0 or less takes a new one
};

// Bullet that follows a character, sizeof 0xC8. Vtable 0x8078F2B8. BattleTask owns 32 of them. The class name is in
// LastWorld_tools.rso.
// The names of the members are descriptive, unless a comment says something else.
class HomingBullet : public Bullet {
public:
    HomingBullet();                                  // 0x80441590
    virtual ~HomingBullet() {}                       // slot 0 0x800F1EE0
    virtual void End(int record, int unused);        // slot 1 0x8044187C
    virtual void Execute();                          // slot 2 0x80441918
    virtual void Move(const atn::Matrix3x4* matrix);    // slot 3 0x80441E54, sets mMatrix
    virtual void ClearUsed();                        // slot 4 0x80441E88
    virtual int HitChara(CharaTask* chara, const atn::Vector3& position);  // slot 5 0x80441F24
    virtual void Reflect(CharaTask* chara, const atn::Vector3& position, atn::Vector3 direction);  // slot 6 0x80442A9C
    virtual CharaTask* GetTarget();                  // slot 7 0x80442B48, returns the target
    // Fires the bullet. The name is descriptive.
    virtual void Fire(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                        CharaTask* owner, const HomingParam& homing, unsigned int flags);  // slot 8 0x80441610

    // Sends the bullet on its way again, to another target.
    void HitBack(const atn::Vector3& direction, CharaTask* owner, CharaTask* target);  // 0x80441E8C, name descriptive

private:
    HomingParam mHoming;  // +0xA0
    float mTurnAngle;     // +0xC4
};

#endif  // HOMINGBULLET_H
