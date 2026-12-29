#include "db/RandomItemTable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Items found by chance. The file name is descriptive.


static const char* const sFileName = "/boot/random_item_table.csv";
static const char* const sMerchantFileName = "/boot/marchant_item_table.csv";

static RandomItemTable* sRandomTables;
static int sRandomTableNum;
static WindyItemTable* sWindyTables;
static int sWindyTableNum;
static MerchantItemTable* sMerchantTables;
static int sMerchantTableNum;

void LoadRandomItemTable() {
    atn::Csv csv;
    if (sRandomTables != 0) {
        return;
    }
    if (sWindyTables != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && strcmp(cell, "begin") == 0) {
            const char* type = csv.GetNextCell();
            if (strcmp(type, "Random") == 0) {
                sRandomTableNum++;
            } else if (strcmp(type, "Wind") == 0) {
                sWindyTableNum++;
            }
        }
    }
    sRandomTables = new (MEMORY_TAG_12, "", "", 0) RandomItemTable[sRandomTableNum];
    sWindyTables = new (MEMORY_TAG_12, "", "", 0) WindyItemTable[sWindyTableNum];

    csv.SetData(data, size);
    int randomIndex = 0;
    int windyIndex = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && strcmp(cell, "begin") == 0) {
            const char* type = csv.GetNextCell();
            if (strcmp(type, "Random") == 0) {
                RandomItemTable* table = &sRandomTables[randomIndex];
                table->mFirstChapter = atoi(csv.GetNextCell());
                table->mLastChapter = atoi(csv.GetNextCell());
                table->mType = atoi(csv.GetNextCell());
                while (csv.NextLine()) {
                    const char* cell = csv.GetNextCell();
                    if (cell[0] == ';') {
                        continue;
                    }
                    if (strcmp(cell, "end") == 0) {
                        break;
                    }
                    for (int i = 0; i < NUM_RANDOM_ITEM_LISTS; i++) {
                        int treasureId = atoi(csv.GetNextCell());
                        if (treasureId > 0 && !table->mLists[i].full()) {
                            RandomItemEntry entry;
                            entry.mTreasureId = treasureId;
                            entry.mName = csv.GetNextCell();
                            entry.mRate = atoi(csv.GetNextCell());
                            table->mLists[i].push_back(entry);
                        } else {
                            csv.GetNextCell();
                            csv.GetNextCell();
                        }
                    }
                }
                randomIndex++;
            } else if (strcmp(type, "Wind") == 0) {
                WindyItemTable* table = &sWindyTables[windyIndex];
                table->mFirstChapter = atoi(csv.GetNextCell());
                table->mLastChapter = atoi(csv.GetNextCell());
                while (csv.NextLine()) {
                    const char* cell = csv.GetNextCell();
                    if (cell[0] == ';') {
                        continue;
                    }
                    if (strcmp(cell, "end") == 0) {
                        break;
                    }
                    for (int i = 0; i < NUM_RANDOM_ITEM_LISTS; i++) {
                        int treasureId = atoi(csv.GetNextCell());
                        if (treasureId > 0 && !table->mLists[i].full()) {
                            RandomItemEntry entry;
                            entry.mTreasureId = treasureId;
                            entry.mName = csv.GetNextCell();
                            entry.mRate = atoi(csv.GetNextCell());
                            table->mLists[i].push_back(entry);
                        } else {
                            csv.GetNextCell();
                            csv.GetNextCell();
                        }
                    }
                }
                windyIndex++;
            }
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

const RandomItemTable* GetRandomItemTable(int chapter, int type) {
    for (int i = 0; i < sRandomTableNum; i++) {
        const RandomItemTable* table = &sRandomTables[i];
        if (table->mFirstChapter <= chapter && chapter <= table->mLastChapter && table->mType == type) {
            return table;
        }
    }
    return 0;
}

int DrawRandomItem(const RandomItemTable* table, int* treasureId, char* name, int takenIndex) {
    // BUG: the highest index is NUM_RANDOM_ITEM_LISTS - 1.
    int no = MIN(MAX(takenIndex, 0), NUM_RANDOM_ITEM_LISTS);
    int total = 0;
    int num = table->mLists[no].size();
    for (int i = 0; i < num; i++) {
        total += table->mLists[no][i].mRate;
    }
    if (total <= 0) {
        return 0;
    }
    int value = rand() % total;
    for (int i = 0; i < num; i++) {
        if (value < table->mLists[no][i].mRate) {
            *treasureId = table->mLists[no][i].mTreasureId;
            if (name != 0) {
                sprintf(name, "%s", table->mLists[no][i].mName.c_str());
            }
            return 1;
        }
        value -= table->mLists[no][i].mRate;
    }
    return 0;
}

const WindyItemTable* GetWindyItemTable(int chapter) {
    for (int i = 0; i < sWindyTableNum; i++) {
        const WindyItemTable* table = &sWindyTables[i];
        if (table->mFirstChapter <= chapter && chapter <= table->mLastChapter) {
            return table;
        }
    }
    return 0;
}

int DrawRandomItem(const WindyItemTable* table, int* treasureId, char* name, int takenIndex) {
    // BUG: the highest index is NUM_RANDOM_ITEM_LISTS - 1.
    int no = MIN(MAX(takenIndex, 0), NUM_RANDOM_ITEM_LISTS);
    int total = 0;
    int num = table->mLists[no].size();
    for (int i = 0; i < num; i++) {
        total += table->mLists[no][i].mRate;
    }
    if (total <= 0) {
        return 0;
    }
    int value = rand() % total;
    for (int i = 0; i < num; i++) {
        if (value < table->mLists[no][i].mRate) {
            *treasureId = table->mLists[no][i].mTreasureId;
            sprintf(name, "%s", table->mLists[no][i].mName.c_str());
            return 1;
        }
        value -= table->mLists[no][i].mRate;
    }
    return 0;
}

void LoadMerchantItemTable() {
    atn::Csv csv;
    if (sMerchantTables != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sMerchantFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && strcmp(cell, "begin") == 0) {
            sMerchantTableNum++;
        }
    }
    sMerchantTables = new (MEMORY_TAG_12, "", "", 0) MerchantItemTable[sMerchantTableNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && strcmp(cell, "begin") == 0) {
            MerchantItemTable* table = &sMerchantTables[index];
            table->mFirstChapter = atoi(csv.GetNextCell());
            table->mLastChapter = atoi(csv.GetNextCell());
            int i = 0;
            while (csv.NextLine()) {
                const char* cell = csv.GetNextCell();
                if (cell[0] == ';') {
                    continue;
                }
                if (strcmp(cell, "end") == 0 || i >= NUM_MERCHANT_ITEMS) {
                    break;
                }
                table->mItemIds[i] = atoi(csv.GetNextCell());
                table->mNums[i] = atoi(csv.GetNextCell());
                table->mPrices[i] = atoi(csv.GetNextCell());
                table->mRates[i] = atn::atof(csv.GetNextCell());
                i++;
            }
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

const MerchantItemTable* GetMerchantItemTable(int chapter) {
    for (int i = 0; i < sMerchantTableNum; i++) {
        const MerchantItemTable* table = &sMerchantTables[i];
        if (table->mFirstChapter <= chapter && chapter <= table->mLastChapter) {
            return table;
        }
    }
    return 0;
}

int DrawMerchantItem(const MerchantItemTable* table, int* itemId, int* num, int* price) {
    float total = 0.0f;
    for (int i = 0; i < NUM_MERCHANT_ITEMS; i++) {
        if (table->mItemIds[i] <= 0) {
            break;
        }
        total += table->mRates[i];
    }
    if (total <= 0.0f) {
        return 0;
    }
    float value = total * RANDOM_RATE();
    for (int i = 0; i < NUM_MERCHANT_ITEMS; i++) {
        if (table->mItemIds[i] <= 0) {
            break;
        }
        if (value < table->mRates[i]) {
            *itemId = table->mItemIds[i];
            *num = table->mNums[i];
            *price = table->mPrices[i];
            return 1;
        }
        value -= table->mRates[i];
    }
    return 0;
}
