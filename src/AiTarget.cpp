#include "AIManager.h"

#include "CharaTask.h"
#include "SkillEffect.h"
#include "atn/MathConstant.h"

void AiTarget::Clear() {
    mOwner = 0;
    mType = TYPE_NONE;
    mChara = 0;
    mOffset.Set(0.0f, 0.0f, 0.0f);
    mSkill = 0;
    mBonusHateLevel = 0;
    mTime = -1;
}

atn::Vector3 AiTarget::GetPosition() const {
    if (mType == TYPE_CHARA && mChara != 0) {
        return mChara->GetPosition() + mOffset;
    }
    if (mType == TYPE_POSITION) {
        return mPosition + mOffset;
    }
    if (mType == TYPE_SKILL_EFFECT && mSkillEffect != 0) {
        return mSkillEffect->GetPosition() + mOffset;
    }
    return atn::constant::VEC3_ZERO;
}
