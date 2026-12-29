#include <wchar.h>

#include "atn/Csv.h"
#include "atn/D2A_Manager.h"
#include "atn/StringUtil.h"

// The names of this file and of its class are descriptive. In the link order it stands between D2A_Message.cpp and
// D2A_Reference.cpp.

namespace atn {

D2A_Manager::TextTable::TextTable() : mState(STATE_NONE), mBuffer(0) {}

D2A_Manager::TextTable::~TextTable() { Clear(); }

void D2A_Manager::TextTable::LoadRequest(const char* name, int wait) {
    if (wait) {
        mFile.LoadRequestWait(name);
        if (mFile.GetBuffer() != 0) {
            mState = STATE_READY;
        } else {
            mState = STATE_NONE;
        }
    } else {
        mState = STATE_LOADING;
        mFile.LoadRequest(name);
    }
}

int D2A_Manager::TextTable::IsLoading() {
    if (mState == STATE_LOADING) {
        if (mFile.IsLoading()) {
            return 1;
        }
        if (mFile.GetBuffer() != 0) {
            unsigned int length = mFile.GetSize() / sizeof(wchar_t);
            Parse((const wchar_t*)mFile.GetBuffer(), length - 1);
        }
        mFile.Release();
        mState = STATE_READY;
    }
    return 0;
}

void D2A_Manager::TextTable::Parse(const wchar_t* text, unsigned int length) {
    Clear();

    std::vector<std::pair<int, std::wstring> > lines;
    unsigned int size = 0;
    CsvU csv(text, length);
    csv.NextLine();
    csv.NextLine();
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != 0 && cell[0] != L';') {
            std::pair<int, std::wstring> line;
            line.first = atoi(cell);
            line.second = csv.GetNextCell();
            size += line.second.size() + 1;
            lines.push_back(line);
        }
    } while (csv.NextLine());

    Create(lines.size(), MEMORY_TAG_8);
    mBuffer = new (MEMORY_TAG_8, "", "", 0) wchar_t[size];
    unsigned int position = 0;
    for (unsigned int i = 0; i < this->size(); i++) {
        (*this)[i].mId = lines[i].first;
        (*this)[i].mText = &mBuffer[position];
        wcscpy(&mBuffer[position], lines[i].second.c_str());
        position += lines[i].second.size() + 1;
    }
}

int D2A_Manager::TextTable::FindText(std::wstring& text, unsigned int id) {
    for (unsigned int i = 0; i < size(); i++) {
        if (id == (*this)[i].mId) {
            text = (*this)[i].mText;
            return 1;
        }
    }
    return 0;
}

}  // namespace atn
