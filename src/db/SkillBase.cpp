#include "db/Skill.h"

#include <boost/tokenizer.hpp>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"

// The common part of skills and items. The file name is descriptive; it is a file of its own, because it has its own
// string pool (0x80742560) and SkillParam.cpp (0x80219C30) calls functions of it that would otherwise be inlined.

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

namespace db {

void SkillBase::CountTextSize(atn::CsvU& csv, int& bufferSize, int& textSize) {
    textSize += wcslen(csv.GetNextCell()) + 2;
    textSize += wcslen(csv.GetNextCell()) + 2;
}

void SkillBase::ReadParam(atn::Csv& csv, int version, char* buffer, wchar_t* text, int& bufferSize, int& textSize) {
    mId = atoi(csv.GetNextCell());
    csv.GetNextCell();
    csv.GetNextCell();
    csv.GetNextCell();
    mType = atoi(csv.GetNextCell());
    mUsePlace = atoi(csv.GetNextCell());
    mSuccessRate = atoi(csv.GetNextCell());
    mLaunchKind = atoi(csv.GetNextCell());
    mEffect.mDamage = atoi(csv.GetNextCell());
    mEffect.mDamageRand = atoi(csv.GetNextCell());
    mEffect.mMagicDamage = atoi(csv.GetNextCell());
    mEffect.mMagicDamageRand = atoi(csv.GetNextCell());
    mEffect.mAtkRate = atn::atof(csv.GetNextCell());
    mEffect.mMAtkRate = atn::atof(csv.GetNextCell());
    mEffect.mDefRate = atn::atof(csv.GetNextCell());
    mEffect.mMDefRate = atn::atof(csv.GetNextCell());
    mEffect.mDamageRate = atn::atof(csv.GetNextCell());
    mEffect.mKnockBackPower = atoi(csv.GetNextCell());
    mEffect.mRange = atn::atof(csv.GetNextCell());
    mEffect.mDistance = atn::atof(csv.GetNextCell());
    mEffect.mBulletNum = atoi(csv.GetNextCell());
    mEffect.mBulletSpeed = atn::atof(csv.GetNextCell());
    mEffect.mAngle = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
    mEffect.mWidth = atn::atof(csv.GetNextCell());
    mEffect.mRadius = atn::atof(csv.GetNextCell());
    mEffect.mDuration = atoi(csv.GetNextCell());
    mEffect.mTargetType = atoi(csv.GetNextCell());
    mEffect.mInterval = atoi(csv.GetNextCell());
    mEffect.mSubSkillId = atoi(csv.GetNextCell());

    std::string cell;
    cell = csv.GetNextCell();
    Tokenizer tokens(cell, boost::char_separator<char>(":"));
    int count = 0;
    memset(mAttributes, 0, sizeof(mAttributes));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end() && count < 7; it++) {
        mAttributes[count] = atn::atof(it->c_str());
        count++;
    }

    cell = csv.GetNextCell();
    mCondition.mFlags = atoi(cell.c_str());
    const char* value = strchr(cell.c_str(), ':');
    if (value != 0) {
        mCondition.mTime = atoi(value + 1);
    }

    memset(mStatusChange.mRates, 0, sizeof(mStatusChange.mRates));
    cell = csv.GetNextCell();
    tokens.assign(cell, boost::char_separator<char>(":"));
    count = 0;
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end() && count < 4; it++) {
        mStatusChange.mRates[count] = atoi(it->c_str());
        count++;
    }

    // This column is split too, but nothing is kept.
    cell = csv.GetNextCell();
    tokens.assign(cell, boost::char_separator<char>(":"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); it++) {
    }

    mHate.mValue = atoi(csv.GetNextCell());
    csv.GetNextCell();
    csv.GetNextCell();
    csv.GetNextCell();
    mFlags = atoi(csv.GetNextCell());
    mEffectId = atoi(csv.GetNextCell());
    mEffect.mLifeOrLevelNum = atoi(csv.GetNextCell());
}

SkillBase::SkillBase() {
    mKind = KIND_NONE;
    mType = 12;
    mLaunchKind = 10;
    mSuccessRate = 100;
    mId = 0;
    mUsePlace = 0;
    mHate.mValue = 0;
    mFlags = 0;
    mEffectId = 0;
    mDoping.mKind = db::itm::DOPING_TYPE_NONE;
    mDoping.mValue = 0.0f;
    mEffect.mDamage = 0;
    mEffect.mDamageRand = 0;
    mEffect.mMagicDamage = 0;
    mEffect.mMagicDamageRand = 0;
    mEffect.mLifeOrLevelNum = 0;
    mEffect.mAtkRate = 1.0f;
    mEffect.mMAtkRate = 1.0f;
    mEffect.mDefRate = 1.0f;
    mEffect.mMDefRate = 1.0f;
    mEffect.mDamageRate = 1.0f;
    mEffect.mKnockBackPower = 0;
    mEffect.mRange = 1.0f;
    mEffect.mDistance = 0.0f;
    mEffect.mBulletNum = 0;
    mEffect.mBulletSpeed = 1.0f;
    mEffect.mAngle = 1.5707964f;
    mEffect.mWidth = 0.0f;
    mEffect.mRadius = 30.0f;
    mEffect.mDuration = 100;
    mEffect.mEffectDelay = 0;
    mEffect.mTargetType = 6;
    mEffect.mInterval = 0;
    mEffect.mSubSkillId = 0;
    mEffect.mLinkSkillId = 0;
    memset(mAttributes, 0, sizeof(mAttributes));
    mCondition.mFlags = 0;
    mCondition.mTime = 0;
    memset(mStatusChange.mRates, 0, sizeof(mStatusChange.mRates));
    mName = 0;
    mHelp = 0;
}

void SkillBase::ReadText(atn::CsvU& csv, int version, char* buffer, wchar_t* text, int& bufferSize, int& textSize) {
    textSize = ReadTextCell(&mName, csv.GetNextCell(), text, textSize);
    textSize = ReadTextCell(&mHelp, csv.GetNextCell(), text, textSize);
}

}  // namespace db

int IsDirectAttack(const db::SkillBase* skill) {
    return IsAttackSkill(skill) || (IsAttackMagic(skill) && !IsAreaMagic(skill));
}

int IsAttackSkill(const db::SkillBase* skill) { return skill != 0 && skill->mType == db::Skill::TYPE_ATTACK; }

int db::IsMagicSkill(const db::SkillBase* skill) {
    return IsAttackMagic(skill) || IsHealMagic(skill) || IsSupportMagic(skill);
}

int IsAttackMagic(const db::SkillBase* skill) {
    return (skill != 0 && skill->mType == db::Skill::TYPE_MAGIC) || IsMagicCircle(skill);
}

int IsHealMagic(const db::SkillBase* skill) {
    return (skill != 0 && skill->mType == db::Skill::TYPE_RECOVER) || IsRecoverCircle(skill);
}

int IsSupportMagic(const db::SkillBase* skill) {
    return (skill != 0 && skill->mType == db::Skill::TYPE_SUPPORT) || IsSupportCircle(skill);
}

int IsMagicCircle(const db::SkillBase* skill) { return skill != 0 && skill->mType == db::Skill::TYPE_MAGIC_CIRCLE; }

int IsRecoverCircle(const db::SkillBase* skill) { return skill != 0 && skill->mType == db::Skill::TYPE_RECOVER_CIRCLE; }

int IsSupportCircle(const db::SkillBase* skill) { return skill != 0 && skill->mType == db::Skill::TYPE_SUPPORT_CIRCLE; }

int IsAreaMagic(const db::SkillBase* skill) {
    return IsMagicCircle(skill) || IsRecoverCircle(skill) || IsSupportCircle(skill);
}

int IsForcedHealMagic(const db::SkillBase* skill) {
    return IsHealMagic(skill) && skill != 0 && (skill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL;
}
