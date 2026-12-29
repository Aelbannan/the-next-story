#include "Gun.h"
#include "MemoryTag.h"
#include "Sword.h"
#include "db/EquipParam.h"

// The file name is descriptive.

Arms* CreateArms(int category, int number, int c, CharaTask* owner, int unused) {
    if (category < 3 && GetArmsParam(category, number) == 0) {
        return 0;
    }
    Arms* arms = 0;
    switch (category) {
    case ArmsParam::CATEGORY_SWORD:
        arms = new (MEMORY_TAG_3, "", "", 0) Sword(category, number, c, owner, unused);
        break;
    case ArmsParam::CATEGORY_CROSSBOW:
        arms = new (MEMORY_TAG_3, "", "", 0) Gun(category, number, c, owner, unused);
        break;
    case ArmsParam::CATEGORY_MAGIC:
        arms = new (MEMORY_TAG_3, "", "", 0) Gun(category, number, c, owner, unused);
        break;
    }
    return arms;
}
