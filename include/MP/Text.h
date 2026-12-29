#ifndef MP_TEXT_H
#define MP_TEXT_H

#include "MP/TextList.h"
#include "atn/LH_Binary.h"
#include "atn/Task.h"
#include "atn/ptr_string.h"

namespace MP {

// Texts of the multiplayer menus by number, read from message_table_xx.u16. sizeof 0xA18.
class Text : public atn::Task {
public:
    explicit Text(atn::Task* parent);
    virtual ~Text();
    virtual bool Query();

    static Text* SetTask(atn::Task* parent);  // 0x80505DD4

    static Text* instance_;  // 0x8087F86C, name descriptive as in the sister classes

    const wchar_t* GetText(int index) { return mTexts[index].c_str(); }

private:
    enum { TEXT_NUM = 313 };

    void Parse(const char* data, unsigned int size);  // 0x80505FC8, name descriptive: splits the file into mTexts

    atn::ptr_string_base<wchar_t, 0> mTexts[TEXT_NUM];  // +0x48, they point into the buffer 0x8087F868
    atn::LH_Binary mFile;                               // +0xA10
};

}  // namespace MP

#endif  // MP_TEXT_H
