#include "db/ArrowSet.h"

#include <stdlib.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "std/vector.h"

// Reads /boot/arrow_set.csv (0x80207310). The file name is descriptive.
static const char* const sFileName = "/boot/arrow_set.csv";

static ArrowSet* sArrowSets;
static int sArrowSetNum;

void LoadArrowSet() {
    if (sArrowSets != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            sArrowSetNum++;
        }
    }
    sArrowSets = new (MEMORY_TAG_3, "", "", 0) ArrowSet[sArrowSetNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            ArrowSet& set = sArrowSets[index];
            set.mId = atn::atoi(cell);
            csv.GetNextCell();
            std::vector<int> numbers;
            while (true) {
                cell = csv.GetNextCell();
                if (cell[0] == '\0') {
                    break;
                }
                numbers.push_back(atoi(cell));
            }
            set.mItemIds.Create(numbers.size(), MEMORY_TAG_1, "");
            for (unsigned int i = 0; i < numbers.size(); i++) {
                set.mItemIds[i] = numbers[i];
            }
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

const ArrowSet* GetArrowSet(int id) {
    for (int i = 0; i < sArrowSetNum; i++) {
        if (id == sArrowSets[i].mId) {
            return &sArrowSets[i];
        }
    }
    return 0;
}
