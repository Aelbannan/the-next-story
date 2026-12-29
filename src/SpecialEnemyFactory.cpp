// The file name is descriptive. The strings after those of SpecialEnemyBase.cpp (0x807632A0) and the table start a
// second string pool (0x807637DC), so these two functions are a file of their own.
#include "SpecialEnemyBase.h"

#include <string.h>

#include "ChaserGuard.h"
#include "ChaserNpc.h"
#include "CopyRobotTask.h"
#include "Em001Necromancer.h"
#include "Em002Skelton.h"
#include "Em002_01BlackSkelton.h"
#include "Em002_02SkeltonKing.h"
#include "Em003LesserDaemon.h"
#include "Em005DoppelGanger.h"
#include "Em006DarkMaster.h"
#include "Em101ElderZesya.h"
#include "Em101ElderZesyaSecond.h"
#include "Em101LittleZesya.h"
#include "Em101LittleZesyaSecond.h"
#include "Em201ZanGurg.h"
#include "Em201ZanGurgFinal.h"
#include "Em202ForestSpider.h"
#include "Em202MothersSpider.h"
#include "Em202Spider.h"
#include "Em202SpiderBase.h"
#include "Em202_01_BSpider.h"
#include "Em203GreaterDaemon.h"
#include "Em203GreaterDaemonRed.h"
#include "Em203GreaterDaemonRedMp.h"
#include "Em204BigMulue.h"
#include "Em204Mulue.h"
#include "Em204MulueMp.h"
#include "Em205Ogre.h"
#include "Em206CocoonMp.h"
#include "Em206EggMonster.h"
#include "Em208Queen.h"
#include "Em209BigGolem.h"
#include "Em209SmallGolem.h"
#include "Em301LShade.h"
#include "Em302Kraken.h"
#include "Em302KrakenMp.h"
#include "Em303KrakenFoot.h"
#include "Em303KrakenFootMp.h"
#include "Em305Vampire.h"
#include "Em305VampireMp.h"
#include "Em306GurgBeast.h"
#include "Em308InvertCrab.h"
#include "Em308ParmCrab.h"
#include "Em309Ghoul.h"
#include "Em309GhoulSimple.h"
#include "Em310Gargoyle.h"
#include "Em312DarkServant.h"
#include "Em314Ivy.h"
#include "Em315Coffin.h"
#include "Em316LaserSphere.h"
#include "Em316LastLaser.h"
#include "Em401_01_WhiteLeoPard.h"
#include "Em403WarLion.h"
#include "EnemyFieldMagician.h"
#include "EnemyJill.h"
#include "EnemyLizerdBlade.h"
#include "EnemyQuarkFirst.h"
#include "EnemyQuarkSecond.h"
#include "EnemyQuarkStand.h"
#include "EnemySeaLizerd.h"
#include "EnemyTasha.h"
#include "EnemyTrista.h"
#include "LastCocoonChrysalis.h"
#include "LastCocoonEgg.h"
#include "LastCocoonImago.h"
#include "LastCocoonQuadruped.h"
#include "MemoryTag.h"
#include "Np131LivingArmor.h"
#include "QuadrupedTask.h"
#include "db/CharaParam.h"
#include "gs/NpcSetPoint.h"

static const char* const sTypeNames[] = {
    "",
    "NECROMANCER",
    "EM002",
    "EM002_01",
    "EM003",
    "EM005",
    "EM006",
    "EM101_ELDER",
    "EM101_ELDER_SECOND",
    "EM101_LITTLE",
    "EM101_LITTLE_SECOND",
    "EM201",
    "EM202",
    "EM202_01",
    "EM202_BASE",
    "EM202FOREST",
    "EM202MOTHERS",
    "EM203",
    "EM203_RED",
    "EM203_RED_MP",
    "EM204",
    "EM204_BIG",
    "EM204_MP",
    "EM205",
    "EM206",
    "EM206_MP",
    "EM208",
    "EM209_SMALL",
    "EM209_BIG",
    "EM301",
    "EM302",
    "EM303",
    "EM302_MP",
    "EM303_MP",
    "EM305",
    "EM305_MP",
    "EM306",
    "EM308",
    "EM308_INVERT",
    "EM309",
    "EM309_SIMPLE",
    "EM310",
    "EM312",
    "EM314",
    "EM315",
    "EM316",
    "EM316_LAST",
    "EM401_01",
    "EM403",
    "EM601_BIT",
    "QUADRUPED",
    "COPYROBOT",
    "LIVING_ARMOR",
    "CHASER",
    "CHASER_NPC",
    "EM_TRISTA",
    "LAST_COCOON_EGG",
    "LAST_COCOON_CHRYSALIS",
    "LAST_COCOON_QUADRUPED",
    "LAST_COCOON_IMAGO",
    "LAST_COCOON_IMAGO_FINAL",
    "EM_QUARK",
    "EM_QUARK_STAND",
    "EM_JILL",
    "EM_TASHA",
    "ZANGURG_FINAL",
    "FR_ARGANAN",
    "EM_FIELD_MAGICIAN",
    "EM002_02_SKELTON_KING",
    "EM_SEA_LIZERD",
    "EM_QUARK_1ST",
    "EM_QUARK_2ND",
    "EM_LIZERD_BLADE",
};

int SpecialEnemyBase::FindTypeByName(const char* name) {
    int type = 0;
    for (int i = 0; i < 73; i++) {
        if (strcmp(name, sTypeNames[i]) == 0) {
            type = i;
            break;
        }
    }
    return type;
}

EnemyTask* SpecialEnemyBase::CreateEnemy(atn::Task* parent, const gs::NpcSetPoint* point) {
    int charaId = point->mCharaId;
    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(charaId);
    if (table != 0) {
        int type = table->mSpecialType;
        EnemyTask* enemy = 0;
        switch (type) {
        case TYPE_NECROMANCER:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em001Necromancer(parent, point);
            break;
        case TYPE_QUADRUPED:
            enemy = new (MEMORY_TAG_3, "", "", 0) QuadrupedTask(parent, charaId);
            break;
        case TYPE_EM306:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em306GurgBeast(parent, point);
            break;
        case TYPE_EM202:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em202Spider(parent, point);
            break;
        case TYPE_EM202_BASE:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em202SpiderBase(parent, point);
            break;
        case TYPE_EM301:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em301LShade(parent, point);
            break;
        case TYPE_EM204:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em204Mulue(parent, point);
            break;
        case TYPE_EM204_BIG:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em204BigMulue(parent, point);
            break;
        case TYPE_EM204_MP:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em204MulueMp(parent, point);
            break;
        case TYPE_EM305:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em305Vampire(parent, point);
            break;
        case TYPE_EM202_01:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em202_01_BSpider(parent, charaId);
            break;
        case TYPE_EM201:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em201ZanGurg(parent, point);
            break;
        case TYPE_EM206:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em206EggMonster(parent, charaId);
            break;
        case TYPE_EM002:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em002Skelton(parent, charaId);
            break;
        case TYPE_EM002_01:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em002_01BlackSkelton(parent, charaId);
            break;
        case TYPE_EM309:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em309Ghoul(parent, point);
            break;
        case TYPE_EM309_SIMPLE:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em309GhoulSimple(parent, point);
            break;
        case TYPE_EM310:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em310Gargoyle(parent, point);
            break;
        case TYPE_EM401_01:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em401_01_WhiteLeoPard(parent, point);
            break;
        case TYPE_EM403:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em403WarLion(parent, charaId);
            break;
        case TYPE_EM205:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em205Ogre(parent, point);
            break;
        case TYPE_EM208:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em208Queen(parent, charaId);
            break;
        case TYPE_LIVING_ARMOR:
            enemy = new (MEMORY_TAG_3, "", "", 0) Np131LivingArmor(parent, point);
            break;
        case TYPE_EM314:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em314Ivy(parent, point);
            break;
        case TYPE_EM308:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em308ParmCrab(parent, point);
            break;
        case TYPE_EM308_INVERT:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em308InvertCrab(parent, point);
            break;
        case TYPE_EM202FOREST:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em202ForestSpider(parent, point);
            break;
        case TYPE_EM003:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em003LesserDaemon(parent, point);
            break;
        case TYPE_EM203:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em203GreaterDaemon(parent, point);
            break;
        case TYPE_EM203_RED:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em203GreaterDaemonRed(parent, point);
            break;
        case TYPE_EM203_RED_MP:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em203GreaterDaemonRedMp(parent, point);
            break;
        case TYPE_EM005:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em005DoppelGanger(parent, point);
            break;
        case TYPE_EM302:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em302Kraken(parent, point);
            break;
        case TYPE_EM303:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em303KrakenFoot(parent, point);
            break;
        case TYPE_EM302_MP:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em302KrakenMp(parent, point);
            break;
        case TYPE_EM303_MP:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em303KrakenFootMp(parent, point);
            break;
        case TYPE_COPYROBOT:
            enemy = new (MEMORY_TAG_3, "", "", 0) CopyRobotTask(parent, point);
            break;
        case TYPE_EM315:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em315Coffin(parent, point);
            break;
        case TYPE_EM006:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em006DarkMaster(parent, point);
            break;
        case TYPE_EM312:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em312DarkServant(parent, point);
            break;
        case TYPE_CHASER:
            enemy = new (MEMORY_TAG_3, "", "", 0) ChaserGuard(parent, point);
            break;
        case TYPE_CHASER_NPC:
            enemy = new (MEMORY_TAG_3, "", "", 0) ChaserNpc(parent, point);
            break;
        case TYPE_EM_TRISTA:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyTrista(parent, point);
            break;
        case TYPE_EM601_BIT:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em316LaserSphere(parent, point);
            break;
        case TYPE_LAST_COCOON_EGG:
            enemy = new (MEMORY_TAG_3, "", "", 0) LastCocoonEgg(parent, point);
            break;
        case TYPE_LAST_COCOON_CHRYSALIS:
            enemy = new (MEMORY_TAG_3, "", "", 0) LastCocoonChrysalis(parent, point);
            break;
        case TYPE_LAST_COCOON_QUADRUPED:
            enemy = new (MEMORY_TAG_3, "", "", 0) LastCocoonQuadruped(parent, point);
            break;
        case TYPE_LAST_COCOON_IMAGO:
            enemy = new (MEMORY_TAG_3, "", "", 0) LastCocoonImago(parent, point);
            break;
        case TYPE_EM101_ELDER:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em101ElderZesya(parent, point);
            break;
        case TYPE_EM101_LITTLE:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em101LittleZesya(parent, point);
            break;
        case TYPE_EM_JILL:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyJill(parent, point);
            break;
        case TYPE_EM316:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em316LaserSphere(parent, point);
            break;
        case TYPE_EM316_LAST:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em316LastLaser(parent, point);
            break;
        case TYPE_EM209_SMALL:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em209SmallGolem(parent, point);
            break;
        case TYPE_EM209_BIG:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em209BigGolem(parent, point);
            break;
        case TYPE_EM_QUARK_STAND:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyQuarkStand(parent, point);
            break;
        case TYPE_EM_QUARK_1ST:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyQuarkFirst(parent, point);
            break;
        case TYPE_EM_QUARK_2ND:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyQuarkSecond(parent, point);
            break;
        case TYPE_EM_TASHA:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyTasha(parent, point);
            break;
        case TYPE_EM101_ELDER_SECOND:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em101ElderZesyaSecond(parent, point);
            break;
        case TYPE_EM101_LITTLE_SECOND:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em101LittleZesyaSecond(parent, point);
            break;
        case TYPE_ZANGURG_FINAL:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em201ZanGurgFinal(parent, point);
            break;
        case TYPE_EM206_MP:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em206CocoonMp(parent, point);
            break;
        case TYPE_EM_FIELD_MAGICIAN:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyFieldMagician(parent, point);
            break;
        case TYPE_EM002_02_SKELTON_KING:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em002_02SkeltonKing(parent, point);
            break;
        case TYPE_EM_SEA_LIZERD:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemySeaLizerd(parent, point);
            break;
        case TYPE_EM202MOTHERS:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em202MothersSpider(parent, point);
            break;
        case TYPE_EM305_MP:
            enemy = new (MEMORY_TAG_3, "", "", 0) Em305VampireMp(parent, point);
            break;
        case TYPE_EM_LIZERD_BLADE:
            enemy = new (MEMORY_TAG_3, "", "", 0) EnemyLizerdBlade(parent, point);
            break;
        }
        if (enemy != 0) {
            enemy->mSpecialType = type;
            return enemy;
        }
    }
    return 0;
}
