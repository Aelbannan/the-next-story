#include "db/Database.h"

#include "GameTextList.h"
#include "db/ArrowSet.h"
#include "db/BattleEffSe.h"
#include "db/BgmIdTable.h"
#include "db/CharaParam.h"
#include "db/ColliAttrTable.h"
#include "db/ColorPalette.h"
#include "db/CostumeEdit.h"
#include "db/EquipParam.h"
#include "db/EventTable.h"
#include "db/Growth.h"
#include "db/InitSetting.h"
#include "db/Item.h"
#include "db/ItemRare.h"
#include "db/LevelEquip.h"
#include "db/MapEnvSe.h"
#include "db/MapLink.h"
#include "db/MapTable.h"
#include "db/MarketPrice.h"
#include "db/MemberTable.h"
#include "db/MotionTable.h"
#include "db/PlayerPriority.h"
#include "db/RandomItemTable.h"
#include "db/ReverbPresetParam.h"
#include "db/Skill.h"
#include "db/SpText.h"
#include "db/StrategyAiTable.h"
#include "db/TreasureBoxParam.h"
#include "db/TreasureTable.h"
#include "db/TutorialInfo.h"
#include "db/VoiceLength.h"
#include "db/VoiceTable.h"

// Reads all tables of the database. The file name is descriptive.

void db::Create() {
    LoadCharaIdTable();
    LoadCharaParam();
    LoadArmsParam();
    LoadWeaponEffect();
    LoadEquipParam();
    LoadAITable();
    LoadHateParam();
    LoadMotionTable();
    LoadSkillParam();
    LoadItemParam();
    LoadColliAttrTable();
    LoadMapIdTable();
    db::Event::Table::Instance()->Load();
    LoadCharaMotionParam();
    LoadReverbPresetParam();
    LoadBgmIdTable();
    LoadInitSetting();
    db::LoadGrowthCurve();
    LoadBattleEffSe();
    LoadVoiceTable();
    LoadChaseParam();
    LoadStrategyAiTable();
    LoadChapterTable();
    LoadTreasureBoxParam();
    LoadTreasureTable();
    CreateGameTextList();
    LoadVoiceLength();
    LoadPlayerParam();
    LoadLevelEquip();
    LoadColorPalette();
    LoadColorPreset();
    LoadArrowSet();
    LoadRandomItemTable();
    LoadMerchantItemTable();
    LoadMemberTable();
    LoadSkillGrowth();
    LoadTutorialInfo();
    LoadOptionParts();
    LoadOptionLevel();
    LoadSpTypesText();
    LoadSpCondsText();
    LoadSpText();
    LoadMapLink();
    LoadPlayerPriority();
    LoadMarketPrice();
    LoadMapEnvSe();
    LoadItemRare();
}
