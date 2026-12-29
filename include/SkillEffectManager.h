#pragma once
#ifndef SKILLEFFECTMANAGER_H
#define SKILLEFFECTMANAGER_H

#include "SkillEffect.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/Task.h"

// Owner of the running skill effects and of the effect files that they share. sizeof 0x2930 (allocation in
// 0x8059AB9C), constructor 0x8059AC0C, primary vtable 0x80796B28.
// The names of the members are descriptive, unless a comment says something else.
class SkillEffectManager : public atn::Task {
public:
    static SkillEffectManager* SetTask(atn::Task* parent);  // 0x8059AB9C, creates the instance when needed

    explicit SkillEffectManager(atn::Task* parent);
    virtual ~SkillEffectManager();  // slot 0, 0x8059AD10
    virtual bool Query();           // slot 1, 0x8059AF70
    virtual void Execute();         // slot 2, 0x8059B32C
    virtual void Draw();            // slot 3, 0x8059B5FC

    // The names of the next three are descriptive.
    void LoadRequest();  // 0x8059AFDC
    void Release();      // 0x8059B0F4
    int IsLoading();     // 0x8059B1B8

    SkillEffect* Play(const db::SkillBase* skill, CharaTask* owner, CharaTask* target,
                      const atn::Vector3& position, const atn::Vector3& rotation, float scale,
                      const boost::function<void(SkillEffect*)>& callback);  // 0x8059B670, name descriptive
    // Without a callback. The place of the empty callback on the stack at 0x802F2864 and 0x802F8330 shows an inline
    // function. The name is descriptive.
    SkillEffect* Play(const db::SkillBase* skill, CharaTask* owner, CharaTask* target, const atn::Vector3& position,
                      const atn::Vector3& rotation, float scale) {
        return Play(skill, owner, target, position, rotation, scale, 0);
    }
    void DiffuseCircles(const db::SkillBase* skill, CharaTask* owner, const atn::Vector3& position,
                        const atn::Vector3& rotation);  // 0x8059B8AC, name descriptive

    // Each stops one group of the effects of a character: the bits 1 to 0x800 of CharaTask::mSkillEffectFlags. With
    // keep the particles that are there stay.
    void StopGroup10(const CharaTask* chara);                  // 0x8059C8DC, name descriptive: group 10
    void StopGroup11(const CharaTask* chara);                  // 0x8059C990, name descriptive: group 11
    void StopGroup12(const CharaTask* chara);                  // 0x8059CA78, name descriptive: group 12
    void StopGroup13(const CharaTask* chara);                  // 0x8059CB30, name descriptive: group 13
    void StopGroup14(const CharaTask* chara);                  // 0x8059CBE8, name descriptive: group 14
    void StopGroup15(const CharaTask* chara);                  // 0x8059CCA0, name descriptive: group 15
    void StopGroup16(const CharaTask* chara, int keep);        // 0x8059CFB4, name descriptive: group 16
    void StopGroup17(const CharaTask* chara, int keep);        // 0x8059D008, name descriptive: group 17
    void StopGroup18(const CharaTask* chara, int keep);        // 0x8059D05C, name descriptive: group 18
    void StopGroup19(const CharaTask* chara, int keep);        // 0x8059D0B0, name descriptive: group 19
    void StopGroup20(const CharaTask* chara);                  // 0x8059D16C, name descriptive: group 20

    // 0x8059C088, name descriptive: buffers the skills of the effects that apply to the character
    void BufferSkills(CharaTask* chara);

    // Each starts one of these groups.
    void StartGroup10(CharaTask* chara);  // 0x8059C804, name descriptive: group 10
    void StartGroup11(CharaTask* chara);  // 0x8059C8EC, name descriptive: group 11
    void StartGroup12(CharaTask* chara);  // 0x8059C9A0, name descriptive: group 12
    void StartGroup13(CharaTask* chara);  // 0x8059CA88, name descriptive: group 13
    void StartGroup14(CharaTask* chara);  // 0x8059CB40, name descriptive: group 14
    void StartGroup15(CharaTask* chara);  // 0x8059CBF8, name descriptive: group 15
    // 0x8059C2AC, name descriptive: ends the effect of a skill
    void Stop(const CharaTask* chara, const db::Skill* skill);
    void FinishAll(int clearCallback);  // 0x8059C330, name descriptive
    bool HasEffect(const db::Skill* skill, const CharaTask* owner);  // 0x8059C6E0, name descriptive
    // 0x8059CCB0, name descriptive
    void StartArmsGroup(CharaTask* chara, int group, const atn::EffFile* eff, const atn::Vector3& offset);
    // 0x8059D310, name descriptive: number of effects of TYPE_RECOVER_CIRCLE on its side
    int CountHealCircles(const CharaTask* chara) const;
    void StartGroup16(CharaTask* chara);  // 0x8059CF74, name descriptive: group 16
    void StartGroup17(CharaTask* chara);  // 0x8059CFC8, name descriptive: group 17
    void StartGroup18(CharaTask* chara);  // 0x8059D01C, name descriptive: group 18
    void StartGroup19(CharaTask* chara);  // 0x8059D070, name descriptive: group 19
    void StartGroup20(CharaTask* chara);  // 0x8059D0C4, name descriptive: group 20
    int CountMagicCircles(const CharaTask* player);  // on its side, inlined, name descriptive
    void PlayHealCircleEff();  // 0x8059D17C, name descriptive
    void ClearAllEff(int atOnce);  // 0x8059D26C, name descriptive
    void TakeEnemyCircles(CharaTask* chara);  // 0x8059D3B4, name descriptive: area magic of the other side

    // 0x8059C5E0, name descriptive: the first active effect of this owner and this skill whose
    // Skill::mFlags has all these flags; 0 is any.
    SkillEffect* FindEffect(const CharaTask* owner, int skillId, int flags);

    // Inlined in Em205Ogre; the name is descriptive.
    SkillEffect* GetEffect(unsigned int index) {
        if (index >= 32) {
            return 0;
        }
        return &mEffects[index];
    }

    // Inlined in SkillEffectManager::Play, the name is descriptive.
    SkillEffect* FindFree() {
        SkillEffect* effect = mEffects;
        for (int i = 0; i < 32; effect++, i++) {
            if (!effect->IsActive()) {
                return &mEffects[i];
            }
        }
        return 0;
    }

    void SetPaused(int isPaused) { mIsPaused = isPaused; }  // inlined in GameTask::UpdateSpecialAttackCamera
    static SkillEffectManager* GetInstance() { return instance_; }  // 0x80356FFC
    static SkillEffectManager* instance_;  // 0x8087F9E8

private:
    SkillEffect mEffects[32];  // +0x0048
    int mLoaded;               // +0x2848: 1 from LoadRequest to Release
    // The first two groups are named by the pointers from 0x808881C0 on.
    atn::EfpFile mSc001aEfp;   // +0x284C, "ef_sc001a.efp"
    atn::EfpFile mSc021aEfp;   // +0x2858, "ef_sc021a.efp"
    atn::EfpFile mSc006aEfp;   // +0x2864, "ef_sc006a.efp"
    atn::EfpFile mSc028aEfp;   // +0x2870, "ef_sc028a.efp"
    atn::EfpFile mSc020aEfp;   // +0x287C, "ef_sc020a.efp"
    atn::EfpFile mSc034Efp;    // +0x2888, "ef_sc034.efp"
    atn::EfpFile mSc016aEfp;   // +0x2894, "ef_sc016a.efp"
    atn::EffFile mMw003fEff;   // +0x28A0, "ef_mw003f_01.eff"
    atn::EfpFile mUi002aEfp;   // +0x28AC, "ef_ui002a.efp"
    atn::EfpFile mUnk28B8;     // +0x28B8: never requested by LoadRequest
    atn::EffFile mWe017Eff;    // +0x28C4: "ef_we017_01.eff"
    atn::EffFile mWe029Eff;    // +0x28D0: "ef_we029_01.eff"
    atn::EffFile mWe027Eff;    // +0x28DC: "ef_we027_01.eff"
    atn::EffFile mWe028Eff;    // +0x28E8: "ef_we028_01.eff"
    atn::EfpFile mSc033dEfp;   // +0x28F4, "ef_sc033d.efp"
    atn::EfpFile mMs003eEfp;   // +0x2900, "ef_ms003e.efp"
    atn::EfpFile mSp013cEfp;   // +0x290C, "ef_sp013c.efp"
    atn::EfpFile mMw003eEfp;   // +0x2918, "ef_mw003e.efp"
    int mUnk2924;              // +0x2924, only set by the constructor
    int mIsPaused;             // +0x2928, 1: the duration does not run
};

#endif  // SKILLEFFECTMANAGER_H
