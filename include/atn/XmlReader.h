#pragma once
#ifndef ATN_XMLREADER_H
#define ATN_XMLREADER_H

#include "atn/static_string.h"
#include "std/basic_string.h"
#include "std/ios_base/Init.h"

namespace atn {

// Reads an XML text from the front to the back, one part after the other, sizeof 0x12C. EfpCore::Parse reads an .efp
// file with it. The names of the class, the methods and the members are descriptive.
class XmlReader {
public:
    enum Type {
        TYPE_NONE = 0,
        TYPE_ELEMENT = 1,      // after the '<' of a start tag
        TYPE_END_ELEMENT = 2,  // after the "</" of an end tag, or an element that ends with "/>"
        TYPE_TEXT = 3,         // after a start tag
        TYPE_COMMENT = 4       // after "<--", see Next()
    };

    XmlReader(const char* text, unsigned int size);    // 0x800E0CF0

    bool HasText() const;                           // 0x800E0D54, name descriptive: is there text left
    void Next();                                    // 0x800E0D70, name descriptive: goes to the next part
    const std::string& GetName();                   // 0x800E0F84, name descriptive: name of the element
    // 0x800E114C, name descriptive: value of an attribute, empty if it is no start tag
    const std::string& GetAttribute(int no);
    Type GetType() const { return mType; }          // 0x80243EF0, weak

private:
    void SkipDeclarations();  // 0x800E1374, name descriptive: goes behind the declarations at the start of the text

    static bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    // The first byte of a character with two bytes.
    static bool IsLead(unsigned char c) { return c >= 0x80; }
    void Skip() {
        if (IsLead(mText[mPos])) {
            mPos++;
        }
        mPos++;
    }

    const char* mText;    // +0x000
    unsigned int mSize;   // +0x004
    unsigned int mPos;    // +0x008
    std::string mResult;  // +0x00C, of the last call
    std::string mName;    // +0x018, of the last element
    static_string<256, char> mBuffer;  // +0x024
    Type mType;           // +0x124
    int mIsEmpty;         // +0x128, the element has ended with "/>"
};

}  // namespace atn

#endif  // ATN_XMLREADER_H
