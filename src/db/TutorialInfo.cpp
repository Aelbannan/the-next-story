#include "db/TutorialInfo.h"

#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Font.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"

// Reads the list of the tutorials. The file name is descriptive.

static const char* const sFileName = "/boot/tutorial_table_xx.u16";
static const char* const sDemoFileName = "/boot/tutorial_table_demo_xx.u16";

static db::TutorialInfo* sTable;
static int sTableNum;

void LoadTutorialInfo() {
    if (sTable != 0) {
        return;
    }
    int size;
    char* data =
        atn::Loader::Order()->ReadFile(Config::instance_->mIsDemo != 0 ? sDemoFileName : sFileName, &size, 0x20);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] != L';') {
            sTableNum++;
        }
    }
    sTable = new (MEMORY_TAG_12, "", "", 0) db::TutorialInfo[sTableNum];

    std::string text;
    csv.Reset();
    int index = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L';') {
            db::TutorialInfo* info = &sTable[index];
            info->mNo = atn::atoi(cell);
            info->mIsPopup = atn::atoi(csv.GetNextCell());
            atn::Font::Order()->ConvertSjis(text, csv.GetNextCell());
            info->mFileName = text.c_str();
            info->mItemText = csv.GetNextCell();
            info->mCategory = atn::atoi(csv.GetNextCell());
            atn::Font::Order()->ConvertSjis(text, csv.GetNextCell());
            info->mComment = text.c_str();
            index++;
        }
    }
    atn::Loader::Order()->FreeFile(data);
}

int GetTutorialInfoNum() { return sTableNum; }

namespace db {

const TutorialInfo* GetTutorialInfo(int no) {
    const TutorialInfo* info = sTable;
    for (int i = 0; i < sTableNum; i++, info++) {
        if (info->mNo == no) {
            return info;
        }
    }
    return 0;
}


}  // namespace db

const db::TutorialInfo* GetTutorialInfoByIndex(int index) {
    if (0 <= index && index < sTableNum) {
        return &sTable[index];
    }
    return 0;
}
