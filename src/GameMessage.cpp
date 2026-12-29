#include "GameMessage.h"

#include "GameTask.h"
#include "Inventory.h"
#include "atn/Csv.h"
#include "atn/Font.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Item.h"
#include "db/TreasureBoxParam.h"

#include <extras.h>
#include <string.h>
#include <wchar.h>

// Texts that are replaced by another one while a flag is set. The name is descriptive.
struct MessageReplacement {
    int mId;       // +0x00
    int mOtherId;  // +0x04
    int mFlag;     // +0x08, global flag
};

static const MessageReplacement sMessageReplacements[] = {
    {15120, 15123, 200}, {15121, 15124, 201}, {15122, 15125, 202},
    {15110, 15113, 200}, {15111, 15114, 201}, {15112, 15115, 202},
};

// Reads the table: UTF-16 text, four lines of headings, then one message in each line. A 1 in the first cell leaves
// the line out.
void GameMessageList::Parse(const wchar_t* data, unsigned int size) {
    if (data == 0) {
        return;
    }

    atn::CsvU csv(data, size / sizeof(wchar_t) - 1);
    int num = 0;
    int length = 0;
    for (unsigned int i = 0; i < 4; i++) {
        csv.NextLine();
    }
    do {
        if (atn::atoi(csv.GetNextCell()) != 1) {
            num++;
            csv.GetNextCell();
            csv.GetNextCell();
            csv.GetNextCell();
            length += wcslen(csv.GetNextCell()) + 1;
        }
    } while (csv.NextLine());

    mTexts.Create(length, MEMORY_TAG_1);
    mMessages.Create(num, MEMORY_TAG_1);

    csv.SetData(data, size / sizeof(wchar_t) - 1);
    int index = 0;
    unsigned long position = 0;
    for (unsigned int i = 0; i < 4; i++) {
        csv.NextLine();
    }
    do {
        if (atn::atoi(csv.GetNextCell()) != 1) {
            GameMessage& message = mMessages[index];
            csv.GetNextCell();
            message.mId = atn::atoi(csv.GetNextCell());
            message.mUnk04 = atn::atoi(csv.GetNextCell());
            message.mText = &mTexts[position];
            wcscpy(message.mText, csv.GetNextCell());

            // Removes each carriage return without a line feed.
            unsigned int textLength = wcslen(message.mText);
            for (unsigned int i = 0; i < textLength; i++) {
                if (message.mText[i] == L'\r' && message.mText[i + 1] != L'\n') {
                    for (unsigned int j = i; j < textLength; j++) {
                        message.mText[j] = message.mText[j + 1];
                    }
                    textLength--;
                    if (textLength == 0) {
                        break;
                    }
                }
            }

            char name[16];
            atn::Font::Order()->ConvertSjis(name, csv.GetNextCell(), sizeof(name));
            message.mCharaId = GetCharaIdFromName(name);
            atn::Font::Order()->ConvertSjis(name, csv.GetNextCell(), sizeof(name));
            message.mVoiceName = name;
            message.mWaitFrame = atn::atoi(csv.GetNextCell());
            message.mTime = atn::atoi(csv.GetNextCell());

            index++;
            position += wcslen(message.mText) + 1;
        }
    } while (csv.NextLine());
}

void GameMessageList::Destroy() {
    mMessages.Destroy();
    mTexts.Destroy();
    mFile.Release();
}

const GameMessage* GameMessageList::GetMessage(int id) const {
    if (GameTask::instance_ != 0) {
        for (unsigned int i = 0; i < sizeof(sMessageReplacements) / sizeof(sMessageReplacements[0]); i++) {
            const MessageReplacement& entry = sMessageReplacements[i];
            if (entry.mId == id && GameTask::instance_->GetGlobalFlag(entry.mFlag) == 1) {
                id = entry.mOtherId;
                break;
            }
        }
    }
    for (unsigned int i = 0; i < mMessages.size(); i++) {
        if (id == mMessages[i].mId) {
            return &mMessages[i];
        }
    }
    return 0;
}

void GameMessageList::LoadRequest(const char* name) {
    Destroy();
    mFile.LoadRequest(name);
}

bool GameMessageList::IsLoading() {
    if (mFile.IsLoading()) {
        return true;
    }
    if (mMessages.size() == 0) {
        unsigned int size = mFile.GetSize();
        Parse((const wchar_t*)mFile.GetBuffer(), size);
        mFile.Release();
    }
    return false;
}

// BUG: endless loop, a $ without a following [ or ] is searched again and again.
bool ReplaceTextValues(std::wstring& text) {
    unsigned long position = 0;
    while (true) {
        std::wstring::size_type begin = text.find(L'$', position);
        if (begin == std::wstring::npos) {
            break;
        }
        std::wstring::size_type open = text.find(L'[', begin + 1);
        if (open == std::wstring::npos) {
            continue;
        }
        std::wstring::size_type close = text.find(L']', open + 1);
        if (close == std::wstring::npos) {
            continue;
        }

        int value;
        wchar_t kind = text[open + 1];
        // substr gets the end and not the length: harmless, the number stops at the bracket.
        if (kind == L'L') {
            value = atn::atoi(text.substr(open + 2, close).c_str());
            if (GameTask::instance_ != 0) {
                value = GameTask::instance_->GetLocalFlag(value);
            }
        } else if (kind == L'G') {
            value = atn::atoi(text.substr(open + 2, close).c_str());
            if (GameTask::instance_ != 0) {
                value = GameTask::instance_->GetGlobalFlag(value);
            }
        } else {
            value = atn::atoi(text.substr(open + 1, close).c_str());
        }

        std::wstring word(L"");
        switch (text[begin + 1]) {
        case L'V': {
            wchar_t number[32];
            itow(value, number, 10);
            word += number;
            break;
        }
        case L'I': {
            const db::Item* item = db::GetItem(value);
            if (item != 0) {
                word += item->mName;
            }
            break;
        }
        case L'T': {
            const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(value);
            if (boxParam != 0 && boxParam->mItemNum != 0) {
                const db::TBItem& item = boxParam->mItems[0].mItem;
                wchar_t name[256];
                memset(name, 0, sizeof(name));
                int num = 1;
                if (item.mItemId == ITEM_MONEY || item.mItemId == ITEM_MONEY_2) {
                    num = item.mNum;
                }
                if (Inventory::GetItemMessage(name, item.mItemId, num, 1)) {
                    word += name;
                }
            }
            break;
        }
        }
        text.replace(begin, close + 1 - begin, word);
        position = begin + word.size() + 1;  // BUG: skips a $ that follows at once.
    }
    return true;
}
