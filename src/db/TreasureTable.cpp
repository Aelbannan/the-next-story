#include "db/TreasureTable.h"

#include <stdlib.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"

// Reads the list of the treasure boxes. The file name is descriptive.

static const char* const sFileName = "/boot/treasure_list.csv";

static db::TreasureTable* sTable;
static int sTableNum;

// The tests for ';' and '#' are inferred: '\0' alone decides, so they leave no instructions. But the compiler then
// joins the tests of the first character and does not optimise the loop around them, as in the game.
// The other tables have the same test.
void LoadTreasureTable() {
    atn::Csv csv;
    if (sTable != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::Order()->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && cell[0] == '\0') {
            sTableNum++;
        }
    }
    sTable = new (MEMORY_TAG_12, "", "", 0) db::TreasureTable[sTableNum];

    int index = 0;
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && cell[0] == '\0') {
            db::TreasureTable* param = &sTable[index];
            param->mId = atoi(csv.GetNextCell());
            csv.GetNextCell();
            param->mGimmickNo = atoi(csv.GetNextCell());
            param->mTreasureBoxId = atoi(csv.GetNextCell());
            param->mFlagNo = atoi(csv.GetNextCell());
            index++;
        }
    }
    atn::Loader::Order()->FreeFile(data);
}

const db::TreasureTable* db::GetTreasureTable(int id) {
    const db::TreasureTable* param = sTable;
    for (int i = 0; i < sTableNum; i++, param++) {
        if (param->mId == id) {
            return param;
        }
    }
    return 0;
}
