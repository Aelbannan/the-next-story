#include "SkillEffectManager.h"

#include "Arms.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "GameTask.h"
#include "GameUIInline.h"
#include "MP/Manager2.h"
#include "MapManager.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/EffectManager.h"
#include "atn/Sphere.h"
#include "atn/static_vector.h"

#include <string.h>
#include "std/pair.h"

static const char* const sSc001aEfpFile = "effect/ef_sc001a.efp";  // 0x808881C0, name descriptive: file of mSc001aEfp
static const char* const sSc021aEfpFile = "effect/ef_sc021a.efp";  // 0x808881C4, name descriptive: file of mSc021aEfp
static const char* const sSc006aEfpFile = "effect/ef_sc006a.efp";  // 0x808881C8, name descriptive: file of mSc006aEfp
static const char* const sSc028aEfpFile = "effect/ef_sc028a.efp";  // 0x808881CC, name descriptive: file of mSc028aEfp
static const char* const sSc020aEfpFile = "effect/ef_sc020a.efp";  // 0x808881D0, name descriptive: file of mSc020aEfp
static const char* const sSc034EfpFile = "effect/ef_sc034.efp";  // 0x808881D4, name descriptive: file of mSc034Efp
static const char* const sSc016aEfpFile = "effect/ef_sc016a.efp";  // 0x808881D8, name descriptive: file of mSc016aEfp
static const char* const sMw003fEffFile = "ef_mw003f_01.eff";  // 0x808881DC, name descriptive: file of mMw003fEff
static const char* const sUi002aEfpFile = "/effect/ef_ui002a.efp";  // 0x808881E0, name descriptive: file of mUi002aEfp
static const char* const sSc033dEfpFile = "/effect/ef_sc033d.efp";  // 0x808881E4, name descriptive: file of mSc033dEfp
static const char* const sMs003eEfpFile = "/effect/ef_ms003e.efp";  // 0x808881E8, name descriptive: file of mMs003eEfp
static const char* const sSp013cEfpFile = "/effect/ef_sp013c.efp";  // 0x808881EC, name descriptive: file of mSp013cEfp
static const char* const sMw003eEfpFile = "/effect/ef_mw003e.efp";  // 0x808881F0, name descriptive: file of mMw003eEfp

namespace {

// Inlined in SkillEffectManager::StartArmsGroup, the name is descriptive.
inline bool IsSpecialWeapon(const CharaTask* chara) {
    if (!chara->HasMainArms() || chara->GetMainArms()->GetParam() == 0 ||
        chara->GetMainArms()->GetParam()->mCategory != ArmsParam::CATEGORY_SWORD) {
        return false;
    }
    int number = chara->GetMainArms()->GetParam()->mNumber % 1000;
    if ((406 <= number && number <= 412) || (883 <= number && number <= 886)) {
        return true;
    }
    return false;
}

}  // namespace

SkillEffectManager* SkillEffectManager::instance_;

// 0x8059AB9C
SkillEffectManager* SkillEffectManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) SkillEffectManager(parent);
    }
    return instance_;
}

// 0x8059AC0C
SkillEffectManager::SkillEffectManager(atn::Task* parent)
    : atn::Task(parent), mLoaded(0), mUnk2924(0), mIsPaused(0) {}

// 0x8059AD10
SkillEffectManager::~SkillEffectManager() {
    instance_ = 0;
}

// 0x8059AF70
bool SkillEffectManager::Query() {
    int result = 1;
    if (IsLoading() != 0) {
        result = 0;
    }
    if (!IsChildTaskAllQueried()) {
        result = 0;
    }
    if (result != 0) {
        return true;
    }
    return false;
}

// 0x8059AFDC
void SkillEffectManager::LoadRequest() {
    if (mLoaded == 0) {
        mLoaded = 1;
        mSc001aEfp.LoadRequest(sSc001aEfpFile);
        mSc021aEfp.LoadRequest(sSc021aEfpFile);
        mSc006aEfp.LoadRequest(sSc006aEfpFile);
        mSc028aEfp.LoadRequest(sSc028aEfpFile);
        mSc020aEfp.LoadRequest(sSc020aEfpFile);
        mSc034Efp.LoadRequest(sSc034EfpFile);
        mSc016aEfp.LoadRequest(sSc016aEfpFile);
        mMw003fEff.LoadRequest(sMw003fEffFile);
        mUi002aEfp.LoadRequest(sUi002aEfpFile);
        mWe017Eff.LoadRequest("data/efp/ef_we017_01.eff");
        mWe029Eff.LoadRequest("data/efp/ef_we029_01.eff");
        mWe027Eff.LoadRequest("data/efp/ef_we027_01.eff");
        mWe028Eff.LoadRequest("data/efp/ef_we028_01.eff");
        mSc033dEfp.LoadRequest(sSc033dEfpFile);
        mMs003eEfp.LoadRequest(sMs003eEfpFile);
        mSp013cEfp.LoadRequest(sSp013cEfpFile);
        mMw003eEfp.LoadRequest(sMw003eEfpFile);
    }
}

// 0x8059B0F4
void SkillEffectManager::Release() {
    if (mLoaded != 0) {
        mLoaded = 0;
        mSc001aEfp.Destroy();
        mSc021aEfp.Destroy();
        mSc006aEfp.Destroy();
        mSc028aEfp.Destroy();
        mSc020aEfp.Destroy();
        mSc034Efp.Destroy();
        mSc016aEfp.Destroy();
        mMw003fEff.Destroy();
        mUi002aEfp.Destroy();
        mUnk28B8.Destroy();
        mWe017Eff.Destroy();
        mWe029Eff.Destroy();
        mWe027Eff.Destroy();
        mWe028Eff.Destroy();
        mSc033dEfp.Destroy();
        mMs003eEfp.Destroy();
        mSp013cEfp.Destroy();
    }
}

// 0x8059B1B8
int SkillEffectManager::IsLoading() {
    if (mLoaded == 0) {
        return 0;
    }
    int loading = 0;
    if (mSc001aEfp.IsLoading() || mSc021aEfp.IsLoading() || mSc006aEfp.IsLoading() || mSc028aEfp.IsLoading() ||
        mSc020aEfp.IsLoading() || mSc034Efp.IsLoading() || mSc016aEfp.IsLoading() || mWe017Eff.IsLoading() ||
        mWe029Eff.IsLoading() || mWe027Eff.IsLoading() || mWe028Eff.IsLoading() || mSc033dEfp.IsLoading() ||
        mMs003eEfp.IsLoading() || mSp013cEfp.IsLoading() || mMw003eEfp.IsLoading()) {
        loading = 1;
    }
    if (mMw003fEff.IsLoading() || mUi002aEfp.IsLoading() || mUnk28B8.IsLoading()) {
        loading = 1;
    }
    return loading;
}

// Number of the magic circles on the side of the character, like CountHealCircles for the other type. Inlined in
// Execute, the name is descriptive.
inline int SkillEffectManager::CountMagicCircles(const CharaTask* player) {
    int count = 0;
    for (int j = 0; j < 32; j++) {
        if (mEffects[j].mOwner != 0 && mEffects[j].mOwner->IsSameSide(player, 1)) {
            if (mEffects[j].mSkill != 0 && IsMagicCircle(mEffects[j].GetSkill())) {
                count++;
            }
        }
    }
    return count;
}

// 0x8059B32C
void SkillEffectManager::Execute() {
    SkillEffect* effects = mEffects;
    int i;
    for (i = 0; i < 32; i++) {
        effects[i].Update(mIsPaused);
    }
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0 && player->GetStatus()->mHP < 0.3f * player->GetStatus()->GetMaxHP()) {
        PlayHealCircleEff();
    } else if (MP::Manager2::instance_ != 0) {
        for (i = 0; i < 32; i++) {
            if (effects[i].IsActive() && effects[i].mFrame > 90) {
                effects[i].ClearEff(0);
            }
        }
    } else {
        ClearAllEff(0);
    }
    if (GameTask::instance_ != 0 && player != 0) {
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_MAGIC_CIRCLE_NUM, CountMagicCircles(player), 0);
    }
}

// 0x8059B5FC
void SkillEffectManager::Draw() {
    SkillEffect* effect = mEffects;
    for (int i = 0; i < 32; i++, effect++) {
        if (effect->IsActive()) {
            effect->Draw();
        }
    }
}

// 0x8059B670
SkillEffect* SkillEffectManager::Play(const db::SkillBase* skill, CharaTask* owner, CharaTask* target,
                                      const atn::Vector3& position, const atn::Vector3& rotation, float scale,
                                      const boost::function<void(SkillEffect*)>& callback) {
    if (skill->mLaunchKind == db::SkillBase::LAUNCH_DIFFUSE_CIRCLES) {
        DiffuseCircles(skill, owner, position, rotation);
    } else {
        SkillEffect* effect = FindFree();
        if (effect != 0) {
            effect->Start(skill, owner, target, position, rotation, scale, callback);
            if (MP::Manager2::instance_ != 0 && IsRecoverCircle(skill)) {
                effect->PlayEff(&mMw003fEff);
            }
        }
        return effect;
    }
    return 0;
}

// Removes the skill of this character from all players and enemies. Inlined in SkillEffectManager::DiffuseCircles,
// the name is descriptive.
static inline void ClearSkill(const db::Skill* skill, const CharaTask* chara) {
    if (PlayerManager::instance_ != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            player->RemoveBufferedSkill(skill, chara);
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            enemy->RemoveBufferedSkill(skill, chara);
        }
    }
}

// 0x8059B8AC
void SkillEffectManager::DiffuseCircles(const db::SkillBase* skill, CharaTask* owner, const atn::Vector3& position,
                                        const atn::Vector3& rotation) {
    atn::static_vector<std::pair<const db::Skill*, CharaTask*>, 32> attacks;
    atn::static_vector<std::pair<const db::Skill*, CharaTask*>, 32> supports;
    atn::static_vector<std::pair<SkillEffect*, const db::Skill*>, 32> blasts;
    for (unsigned int i = 0; i < 32; i++) {
        SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        const db::SkillBase* effectSkill = 0;
        if (effect != 0) {
            effectSkill = effect->GetSkill();
        }
        if (effect != 0 && effect->IsActive() &&
            (effectSkill->mFlags & db::Skill::FLAG_NO_DIFFUSE) != db::Skill::FLAG_NO_DIFFUSE) {
            atn::Vector3 diff = effect->GetPosition() - position;
            float range = effect->GetRadius() + 0.3f * skill->mEffect.mRadius;
            if (diff.GetSquareLength() < range * range) {
                int explodes = 1;
                if (effect->mOwner->IsSameSide(owner, 1)) {
                    explodes = 0;
                    const db::Skill* nextSkill =
                        effectSkill->mEffect.mLinkSkillId > 0 ? db::GetSkill(effectSkill->mEffect.mLinkSkillId) : 0;
                    if (nextSkill != 0) {
                        if ((skill->mFlags & db::Skill::FLAG_POWERFUL) != db::Skill::FLAG_POWERFUL &&
                            nextSkill->mWeakSkillId > 0) {
                            nextSkill = db::GetSkill(nextSkill->mWeakSkillId);
                        }
                        if (IsHealMagic(nextSkill) || IsSupportMagic(nextSkill)) {
                            supports.push_back(std::make_pair(nextSkill,
                                                              MP::Manager2::instance_ == 0 ? effect->mOwner : owner));
                        } else {
                            attacks.push_back(std::make_pair(nextSkill,
                                                             MP::Manager2::instance_ == 0 ? effect->mOwner : owner));
                        }
                    }
                    if (owner->GetRemote()) {
                        explodes = 1;
                    }
                }
                if (explodes != 0) {
                    const db::Skill* clearSkill = db::GetSkill(effectSkill->mEffect.mSubSkillId);
                    ClearSkill(clearSkill, effect->mOwner);
                    const db::Skill* nextSkill =
                        effectSkill->mEffect.mLinkSkillId > 0 ? db::GetSkill(effectSkill->mEffect.mLinkSkillId) : 0;
                    if (nextSkill != 0) {
                        blasts.push_back(std::make_pair(effect, nextSkill));
                    }
                }
                effect->Finish();
            }
        }
    }
    for (unsigned int i = 0; i < supports.size(); i++) {
        if (!owner->GetRemote() || IsAreaMagic(supports[i].first)) {
            BattleTask* battle = BattleTask::instance_;
            battle->ApplySkillInRange(supports[i].second, supports[i].first, battle->GetHitId(), position,
                                      1, 30, -1, 0);
            if (supports[i].first != 0 && owner != 0) {
                BattleTask::instance_->PlayApplyEfp(supports[i].first->mEffectId, 0, 0, 0, owner->GetPosition(),
                                                    owner->GetRotation(), 1.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                BattleTask::instance_->PlayExplodeSe(supports[i].first->mEffectId, owner->GetPosition(), 1.0f);
            }
        }
        if (GameUI::instance_ != 0) {
            GameUI::Order()->AddDiffuseMessage(supports[i].second, supports[i].first);
        }
    }
    for (unsigned int i = 0; i < attacks.size(); i++) {
        if (!owner->GetRemote()) {
            BattleTask* battle = BattleTask::instance_;
            battle->ExplodeWithSPAttacker(attacks[i].second, owner, attacks[i].first, battle->GetHitId(), position,
                                          owner->GetRotation());
        }
        if (GameUI::instance_ != 0) {
            GameUI::Order()->AddDiffuseMessage(attacks[i].second, attacks[i].first);
        }
    }
    for (unsigned int i = 0; i < blasts.size(); i++) {
        if (!owner->GetRemote()) {
            float scale = blasts[i].first->GetEfpScale(1);
            // BUG: Finish has cleared mOwner, so the explosion and the message have no character.
            BattleTask::instance_->PlayExplosion(blasts[i].first->mOwner, blasts[i].second,
                                                 blasts[i].first->GetPosition(),
                                                 blasts[i].first->mRotation, 0, 0, scale);
        }
        if (GameUI::instance_ != 0) {
            GameUI::Order()->AddDiffuseMessage(blasts[i].first->mOwner, blasts[i].second);
        }
    }
}

// 0x8059C088
void SkillEffectManager::BufferSkills(CharaTask* chara) {
    if (chara->IsFreezeTask() || chara->IsDead()) {
        chara->ClearBufferedSkills();
        return;
    }
    int check = 1;
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        (chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_GET_UP ||
         chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_REVIVAL)) {
        check = 0;
    }
    if (check == 0) {
        return;
    }
    SkillEffect* effect = mEffects;
    for (int i = 0; i < 32; i++, effect++) {
        if (!effect->IsActive()) {
            continue;
        }
        if (effect->IsInside(chara, 1)) {
            if (IsMagicCircle(effect->mSkill)) {
                if (chara->IsBoss() == 1 && !chara->mAllowMagicCircle) {
                    continue;
                }
                if (chara->mNoMagicCircle == 1) {
                    continue;
                }
                if (chara->IsDead()) {
                    continue;
                }
                if (chara->mTransparent) {
                    continue;
                }
                if (chara->IsPlayer() && chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                    chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE_ATTACK) {
                    continue;
                }
            }
            if (chara->IsBoss() == 1 &&
                (chara->GetSkillBuffFlags(effect->mSkill,
                                          0) & CharaTask::SKILL_EFFECT_AURA) == CharaTask::SKILL_EFFECT_AURA) {
                continue;
            }
            chara->AddBufferedSkillOfEffect(effect, 0);
        } else if (IsMagicCircle(effect->mSkill) && effect->IsInside(chara, 0)) {
            const db::Skill* skill = effect->mSkill;
            if (skill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f ||
                skill->mAttributes[db::SkillBase::ELEMENT_ICE] > 0.0f ||
                skill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.0f ||
                skill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
                chara->AddBufferedSkillOfEffect(effect, 1);
            }
        }
    }
}

// 0x8059C2AC
void SkillEffectManager::Stop(const CharaTask* chara, const db::Skill* skill) {
    SkillEffect* effect = mEffects;
    for (int i = 0; i < 32; i++, effect++) {
        if (effect->mTarget == chara && (skill == 0 || effect->mSkill == skill)) {
            effect->Finish();
        }
    }
}

// 0x8059C330
void SkillEffectManager::FinishAll(int clearCallback) {
    SkillEffect* effect = mEffects;
    for (int i = 0; i < 32; i++, effect++) {
        if (effect->IsActive()) {
            if (clearCallback != 0) {
                effect->SetCallback(0);
            }
            effect->Finish();
        }
    }
}

// 0x8059C5E0
SkillEffect* SkillEffectManager::FindEffect(const CharaTask* owner, int skillId, int flags) {
    SkillEffect* effect = mEffects;
    for (int i = 0; i < 32; effect++, i++) {
        if (effect->IsActive()) {
            if (owner != 0 && effect->mOwner != owner) {
                continue;
            }
            if (skillId > 0 && skillId != effect->mSkill->mId) {
                continue;
            }
            if (flags > 0 && (flags & effect->mSkill->mFlags) != flags) {
                continue;
            }
            return effect;
        }
    }
    return 0;
}

// 0x8059C6E0
bool SkillEffectManager::HasEffect(const db::Skill* skill, const CharaTask* owner) {
    if (skill == 0) {
        return false;
    }
    return FindEffect(owner, skill->mId, skill->mFlags) != 0;
}

// 0x8059C804
void SkillEffectManager::StartGroup10(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 10);
    const atn::EfpFile& efp = (chara->IsEnemy() && MP::Manager2::instance_ == 0) ? mSc021aEfp : mSc001aEfp;
    atn::EffectManager::instance_->PlayEfp(efp, chara->GetModel(), atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), chara->mSkillEffectScale);
}

// 0x8059C8DC
void SkillEffectManager::StopGroup10(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 10, 1);
}

// 0x8059C8EC
void SkillEffectManager::StartGroup11(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 11);
    atn::EffectManager::instance_->PlayEfp(mSc006aEfp, chara->GetModel(), 1.0f);
}

// 0x8059C990
void SkillEffectManager::StopGroup11(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 11, 1);
}

// 0x8059C9A0
void SkillEffectManager::StartGroup12(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 12);
    const atn::EfpFile& efp = (chara->IsEnemy() && MP::Manager2::instance_ == 0) ? mSc020aEfp : mSc028aEfp;
    atn::EffectManager::instance_->PlayEfp(efp, chara->GetModel(), atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), chara->mSkillEffectScale);
}

// 0x8059CA78
void SkillEffectManager::StopGroup12(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 12, 1);
}

// 0x8059CA88
void SkillEffectManager::StartGroup13(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 13);
    atn::EffectManager::instance_->PlayEfp(mSc034Efp, chara->GetModel(), atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), chara->mSkillEffectScale);
}

// 0x8059CB30
void SkillEffectManager::StopGroup13(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 13, 1);
}

// 0x8059CB40
void SkillEffectManager::StartGroup14(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 14);
    atn::EffectManager::instance_->PlayEfp(mSc016aEfp, chara->GetModel(), atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), chara->mSkillEffectScale);
}

// 0x8059CBE8
void SkillEffectManager::StopGroup14(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 14, 1);
}

// 0x8059CBF8
void SkillEffectManager::StartGroup15(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 15);
    atn::EffectManager::instance_->PlayEfp(mUi002aEfp, chara->GetModel(), atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), chara->mSkillEffectScale);
}

// 0x8059CCA0
void SkillEffectManager::StopGroup15(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 15, 1);
}

// 0x8059CCB0
void SkillEffectManager::StartArmsGroup(CharaTask* chara, int group, const atn::EffFile* eff,
                                        const atn::Vector3& offset) {
    if (chara->GetMainArms() == 0) {
        return;
    }
    ArmsParam* param = chara->GetMainArms()->mParam;
    if (strlen(param->mFileName.c_str()) == 0) {
        return;
    }
    float scale = param->mKind == 1 ? 0.5f : 1.0f;
    atn::Vector3 pos(offset * scale);
    if (IsSpecialWeapon(chara)) {
        pos.y += -9.0f * scale;
    }
    atn::eff::nbEffGroup(chara, group);
    atn::EffectManager::GetInstance()->PlayEx(eff, -1, 3, chara->GetMainArms()->GetModelBase(), &pos, 0, scale, 0, 0,
                                              -1, 1);
    if (chara->mSubArms != 0) {
        float subScale = chara->mSubArms->GetParam()->mKind == 1 ? 0.5f : 1.0f;
        pos = offset * subScale;
        if (IsSpecialWeapon(chara)) {
            pos.y += -9.0f * subScale;
        }
        atn::EffectManager::instance_->PlayEx(eff, -1, 3, chara->mSubArms->GetModelBase(), &pos, 0, subScale, 0, 0, -1,
                                              1);
    }
}

// 0x8059CF74
void SkillEffectManager::StartGroup16(CharaTask* chara) {
    StartArmsGroup(chara, 16, &mWe017Eff, atn::Vector3(0.0f, 7.0f, 0.0f));
}

// 0x8059CFB4
void SkillEffectManager::StopGroup16(const CharaTask* chara, int keep) {
    atn::EffectManager::instance_->GroupClear(chara, 16, !keep);
}

// 0x8059CFC8
void SkillEffectManager::StartGroup17(CharaTask* chara) {
    StartArmsGroup(chara, 17, &mWe029Eff, atn::Vector3(0.0f, 4.0f, 0.0f));
}

// 0x8059D008
void SkillEffectManager::StopGroup17(const CharaTask* chara, int keep) {
    atn::EffectManager::instance_->GroupClear(chara, 17, !keep);
}

// 0x8059D01C
void SkillEffectManager::StartGroup18(CharaTask* chara) {
    StartArmsGroup(chara, 18, &mWe027Eff, atn::Vector3(0.0f, 4.0f, 0.0f));
}

// 0x8059D05C
void SkillEffectManager::StopGroup18(const CharaTask* chara, int keep) {
    atn::EffectManager::instance_->GroupClear(chara, 18, !keep);
}

// 0x8059D070
void SkillEffectManager::StartGroup19(CharaTask* chara) {
    StartArmsGroup(chara, 19, &mWe028Eff, atn::Vector3(0.0f, 4.0f, 0.0f));
}

// 0x8059D0B0
void SkillEffectManager::StopGroup19(const CharaTask* chara, int keep) {
    atn::EffectManager::instance_->GroupClear(chara, 19, !keep);
}

// 0x8059D0C4
void SkillEffectManager::StartGroup20(CharaTask* chara) {
    atn::eff::nbEffGroup(chara, 20);
    atn::EffectManager::instance_->PlayEfp(mSc033dEfp, chara->GetModel(), atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), chara->mSkillEffectScale);
}

// 0x8059D16C
void SkillEffectManager::StopGroup20(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 20, 1);
}

// 0x8059D17C
void SkillEffectManager::PlayHealCircleEff() {
    for (unsigned int i = 0; i < 32; i++) {
        SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        if (effect != 0 && effect->IsActive() &&
            (effect->mOwner->IsFriend() || effect->mOwner->IsPlayer()) &&
            IsRecoverCircle(!effect->IsSkillChanged() ? effect->mSkill : &effect->mChangedSkill)) {
            effect->PlayEff(&mMw003fEff);
        }
    }
}

// 0x8059D26C
void SkillEffectManager::ClearAllEff(int atOnce) {
    for (unsigned int i = 0; i < 32; i++) {
        SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        if (effect != 0 && effect->IsActive()) {
            effect->ClearEff(atOnce);
        }
    }
}

// 0x8059D310
int SkillEffectManager::CountHealCircles(const CharaTask* chara) const {
    int count = 0;
    for (int i = 0; i < 32; i++) {
        if (mEffects[i].mOwner != 0 && mEffects[i].mOwner->IsSameSide(chara, 1)) {
            const db::SkillBase* skill = mEffects[i].mSkill;
            if (skill != 0) {
                if (mEffects[i].IsSkillChanged()) {
                    skill = mEffects[i].GetChangedSkill();
                }
                if (IsRecoverCircle(skill)) {
                    count++;
                }
            }
        }
    }
    return count;
}

// 0x8059D3B4
void SkillEffectManager::TakeEnemyCircles(CharaTask* chara) {
    if (chara == 0) {
        return;
    }
    for (int i = 0; i < 32; i++) {
        SkillEffect* effect = &mEffects[i];
        if (!effect->IsActive()) {
            continue;
        }
        if (effect->mOwner == 0 || effect->mOwner->IsSameSide(chara, 1)) {
            continue;
        }
        if (effect->IsSkillChanged()) {
            continue;
        }
        const db::Skill* skill = effect->mSkill;
        if (IsMagicCircle(skill) && !skill->mCondition.Check(CharaStatus::COND_POISON) &&
            !skill->mCondition.Check(CharaStatus::COND_WEAK_POISON) &&
            !skill->mCondition.Check(CharaStatus::COND_STONE)) {
            atn::Vector3 pos = chara->GetPosition();
            atn::Vector3 rot = chara->GetRotation();
            if (FitToGround(pos, rot, 0)) {
                effect->mPosition = pos;
                effect->mRotation = rot;
                effect->SetRadius(&effect->mChangedSkill);
                effect->mIsSkillChanged = 1;
                effect->mFrame = 0;
                effect->mOwner = chara;
                float scale = effect->GetEfpScale(0);
                atn::Sphere sphere(effect->GetPosition(), 10.0f);
                atn::Color color = MapManager::instance_->GetMagicCircleColor(sphere);
                atn::EffectManager::instance_->GroupClear(effect, effect->mSkill->mId, 1);
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mMs003eEfp, effect->GetPosition(), effect->mRotation, scale);
                atn::eff::nbEffGroup(effect, effect->mSkill->mId);
                if (IsMagicCircle(skill)) {
                    atn::EffectManager::instance_->PlayEfp(mMw003eEfp, effect->GetPosition(), effect->mRotation, scale,
                                                           color);
                } else {
                    atn::EffectManager::instance_->PlayEfp(mSp013cEfp, effect->GetPosition(), effect->mRotation, scale,
                                                           color);
                }
            }
        } else if (IsMagicCircle(skill) || IsRecoverCircle(skill)) {
            effect->mIsSkillChanged = 1;
            effect->mFrame = 0;
            effect->mOwner = chara;
            float scale = effect->GetEfpScale(0);
            atn::Sphere sphere(effect->GetPosition(), 10.0f);
            atn::Color color = MapManager::instance_->GetMagicCircleColor(sphere);
            atn::EffectManager::instance_->GroupClear(effect, effect->mSkill->mId, 1);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mMs003eEfp, effect->GetPosition(), effect->mRotation, scale);
            atn::eff::nbEffGroup(effect, effect->mSkill->mId);
            if (IsMagicCircle(skill)) {
                atn::EffectManager::instance_->PlayEfp(mMw003eEfp, effect->GetPosition(), effect->mRotation, scale,
                                                       color);
            } else {
                atn::EffectManager::instance_->PlayEfp(mSp013cEfp, effect->GetPosition(), effect->mRotation, scale,
                                                       color);
            }
        }
    }
}
