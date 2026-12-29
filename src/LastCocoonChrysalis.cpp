#include "LastCocoonChrysalis.h"

#include <string.h>

#include <boost/tokenizer.hpp>

#include "CopyRobotTask.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

LastCocoonChrysalis::LastCocoonChrysalis(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mUnk14B8(0), mUnk14BC(0), mFrame(0), mUnk14C4(0), mDebugDisp(0) {
    mBoss = 1;
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
    mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
    Event::String path("database/chara/special/");
    Event::String name("db_last_cocoon.csv");
    Event::String text(point->mUserData);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
}

LastCocoonChrysalis::~LastCocoonChrysalis() {}

bool LastCocoonChrysalis::Query() {
    if (!IsLoading() && !mParamFile.IsLoading()) {
        atn::MindowsFolder* folder = mMindows.CreateFolder("LastCocoonChrysalis");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mParamFile.GetBuffer() != 0 && GameTask::Order() != 0) {
            if (GameTask::Order()->GetCurrentScene() != 0) {
                atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
                do {
                    csv.GetNextCell();
                } while (csv.NextLine());
            }
        }
        mPlayerId = 2;
        mEnemyId = 5;
        mCopyRobotId = 6;
        mPlayerChara = PlayerManager::Order()->FindByScriptId(mPlayerId);
        mEnemy = EnemyManager::Order()->FindByScriptId(mEnemyId);
        mCopyRobot = static_cast<CopyRobotTask*>(EnemyManager::Order()->FindByScriptId(mCopyRobotId));
        SetShowHateLine(0);
        return true;
    }
    return false;
}

void LastCocoonChrysalis::Execute() {
    mFrame++;
    if (mAIData.mBattleMode == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    }
    if (GameTask::Order()->GetLocalFlag(200) == 1) {
        if (mCopyRobot != 0) {
            mCopyRobot->mCopyChara = mPlayerChara;
        }
        GameTask::Order()->SetLocalFlag(200, 2);
    }
    if (GameTask::Order()->GetLocalFlag(230) == 1) {
        PlayerTask* player = PlayerManager::Order()->GetCharaTop();
        player->SetType(TYPE_PLAYER);
        player->SetAITable(player->mAiType, 1);
        player->ClearAiAction(0, 1, 1, 1);
        player->GetAIData()->mTarget = 0;
        player->SetType(TYPE_FRIEND);
        GameTask::Order()->SetLocalFlag(230, 0);
    } else if (GameTask::Order()->GetLocalFlag(230) == 2) {
        PlayerTask* player = PlayerManager::Order()->GetCharaTop();
        player->ClearAiAction(0, 1, 1, 1);
        player->GetAIData()->mTarget = 0;
        player->SetType(TYPE_PLAYER);
        GameTask::Order()->SetLocalFlag(230, 0);
    }
    if (GameTask::Order()->GetLocalFlag(231) == 1) {
        mCopyRobot->SetVisible(1);
        mCopyRobot->mDoppelGanger = mEnemy;
        mCopyRobot->SetCopyMode(CopyRobotTask::COPY_DOPPEL_GANGER);
        mEnemy->SetFlag(CHARA_FLAG_HIDDEN);
        GameTask::Order()->SetLocalFlag(231, 2);
    } else if (GameTask::Order()->GetLocalFlag(231) == 2) {
        mEnemy->AddBufferedSkill(db::GetSkill(db::SKILL_ID_DIFFUSE_ACCELERATE), 0, 2, mEnemy, 0);
        atn::Vector3 pos = mEnemy->GetOverheadPosition();
        const wchar_t* text = GameTextList::instance_->GetText(ID_POPUP_HASTE);
        float fontSize = 12.0f;
        float width = atn::Font::Order()->GetFontSizeUnicode(fontSize, text, true, 1, 0.0f);
        atn::Vector3 screenPos = atn::RenderManager::Order()->GetScreenPosition(pos);
        if (screenPos.z > 0.0f && screenPos.z < 1.0f) {
            atn::DrawHelper::GetInstance()->DrawFontU(
                screenPos.x - width * 0.5f, screenPos.y, 0.0f, fontSize, fontSize,
                text, 0xA000FFFF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        }
        PlayerTask* player = PlayerManager::Order()->GetCharaTop();
        if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_GUARD_COUNTER) {
            GameTask::Order()->SetLocalFlag(231, 3);
        }
        if (mEnemy->GetCtrlMode() == CONTROL_MODE_PROGRAM && mEnemy->GetCtrlModeSub() == CTRL_SUB_GUARD_COUNTER &&
            GameTask::Order()->GetLocalFlag(75) == 0) {
            GameTask::Order()->SetLocalFlag(75, 1);
        }
    } else if (GameTask::Order()->GetLocalFlag(231) == 3) {
        mEnemy->AddBufferedSkill(db::GetSkill(db::SKILL_ID_DIFFUSE_ACCELERATE), 0, 2, mEnemy, 0);
        if (PlayerManager::Order()->GetCharaTop()->IsAttackEnd()) {
            GameTask::Order()->SetLocalFlag(91, 1);
        }
    }
}

void LastCocoonChrysalis::Draw() {}

void LastCocoonChrysalis::Damaged(AttackInfo& info, int unused) {}

void LastCocoonChrysalis::DamagedSub(AttackInfo& info) {}
