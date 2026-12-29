// Which character's script runs, and waiting times for the scripts. The name of the file is descriptive.
#include "AI/Script/ScriptLibrary.h"
#include "CharaTask.h"
#include "Config.h"

#include <macros.h>

CharaTask* gScriptChara;
TeamAIManager::Team* gScriptTeam;

void SetScriptChara(CharaTask* chara) { gScriptChara = chara; }

void SetScriptTeam(TeamAIManager::Team* team) { gScriptTeam = team; }

int GetSlowTimeFriend(const CharaTask* chara) {
    int time = 0;
    if ((chara->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        time = Config::instance_->mFastSlowTime;
    }
    if (0.0f < chara->mStatus.GetMotionSpeedRate() && chara->mStatus.GetMotionSpeedRate() < 1.0f) {
        time += (int)(30.0f * MIN(MAX(1.0f - (0.3f + chara->mStatus.GetMotionSpeedRate()), 0.0f), 1.0f));
    }
    return time;
}

int GetSlowTimeEnemy(const CharaTask* chara) {
    int time = 0;
    if ((chara->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        time = Config::instance_->mFastSlowTime;
    }
    if (0.0f < chara->mStatus.GetMotionSpeedRate() && chara->mStatus.GetMotionSpeedRate() < 1.0f) {
        time += (int)(60.0f * MIN(MAX(1.0f - (0.3f + chara->mStatus.GetMotionSpeedRate()), 0.0f), 1.0f));
    }
    return time;
}
