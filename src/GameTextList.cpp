#include "GameTextList.h"

#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/StringUtil.h"

// Reads the texts of the menus. The file name is descriptive.

static wchar_t* sBuffer;  // the texts, one after the other
GameTextList* GameTextList::instance_;

void CreateGameTextList() {
    if (GameTextList::instance_ == 0) {
        GameTextList::instance_ = new (MEMORY_TAG_1, "", "", 0) GameTextList;
    }
}

// Removed by the linker. Reconstructed from the weak destructor of atn::ptr_string_base before the constructor; the
// name and body are not proven.
GameTextList::~GameTextList() {
    delete[] sBuffer;
    sBuffer = 0;
}

GameTextList::GameTextList() {
    const wchar_t* text;
    int length;
    int position;
    int index;

    unsigned int size = 0;
    char* data = atn::FileReadBuffer("/boot/common_text_xx.u16", size, false);
    unsigned int shopSize = 0;
    char* shopData = atn::FileReadBuffer("/boot/shop_name_table_xx.u16", shopSize, false);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    atn::CsvU shopCsv((wchar_t*)shopData, shopSize / sizeof(wchar_t));

    length = 0;
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != L'\0') {
            length += wcslen(csv.GetNextCell()) + 1;
        }
    } while (csv.NextLine());
    do {
        const wchar_t* cell = shopCsv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != L'\0') {
            length += wcslen(shopCsv.GetNextCell()) + 1;
        }
    } while (shopCsv.NextLine());

    sBuffer = new (MEMORY_TAG_1, "", "", 0) wchar_t[length];
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    shopCsv.SetData((wchar_t*)shopData, shopSize / sizeof(wchar_t));

    index = 0;
    position = 0;
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != L'\0') {
            text = csv.GetNextCell();
            atn::swprintf(&sBuffer[position], L"%s", text);
            mTexts[index].mText = &sBuffer[position];
            position += wcslen(text) + 1;
            index++;
        }
    } while (csv.NextLine());
    index++;  // the names of the shops begin after a free entry
    do {
        const wchar_t* cell = shopCsv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != L'\0') {
            text = shopCsv.GetNextCell();
            atn::swprintf(&sBuffer[position], L"%s", text);
            mTexts[index].mText = &sBuffer[position];
            position += wcslen(text) + 1;
            index++;
        }
    } while (shopCsv.NextLine());

    atn::FileFreeBuffer(data, false);
    atn::FileFreeBuffer(shopData, false);
}
