#include "AttackInfo.h"
#include "atn/MathConstant.h"

// 0x800E2A24
void AttackInfo::Clear() {
    mAttacker = 0;
    mTarget = 0;
    mSkill = 0;
    mFlags = 0;
    mHitPosition = atn::constant::VEC3_ZERO;
    mDirection = atn::constant::VEC3_ZERO;
    mForce = atn::constant::VEC3_ZERO;
    mHitId = 0;
    mTime = 0;
    mArmsCategory = 3;
    mDamageSphereNo = -1;
    mKind = KIND_NONE;
    mIsGuarded = 0;
    mIsDamagePopupShown = 1;
    mIgnoreFlags = 0;
    mDamageMotion = -1;
    mKnockdownMotion = -1;
    mAttackPowerRate = 1.0f;
    mUnk60 = 1.0f;
    mResult.Clear();
    mEffectKind = EFFECT_KIND_NONE;
    mHitEffectType = 2;
    mIsHateAdded = 0;
    mIsPopupShown = 0;
    mResultFlags = 0;
}
