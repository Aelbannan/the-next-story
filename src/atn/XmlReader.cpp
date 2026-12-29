// Reads XML files. The names of the file and of the class XmlReader are descriptive.
#include "atn/XmlReader.h"

#include "atn/XmlDocument.h"
#include "std/sstream.h"
#include "std/vector.h"

namespace atn {

// Removed by the linker: everything from here to the constructor of XmlReader. Reconstructed from the strings at
// 0x80735164 ("&lt;" "&gt;" "=\"" "\"" "\t" "<!--" "-->" "" "/>" "</" and that of a vector that grows), from the weak
// functions 0x800E0A64-0x800E0C8C and 0x800E19AC (setstate, size() and empty() of a vector of pointers, the parts of a
// string stream, a string copy) and from the classes in LastWorld_tools.rso, see XmlDocument.h; the bodies are not
// proven. The "" is also what an allocation with a memory tag would leave.
static std::string Escape(std::string text) {
    std::string result;
    for (const char* p = text.c_str(); *p != '\0'; p++) {
        if (*p == '<') {
            result += "&lt;";
        } else if (*p == '>') {
            result += "&gt;";
        } else {
            result += *p;
        }
    }
    return result;
}

void XmlAttribute::Write(std::ostream& stream) const {
    stream << ' ' << mName;
    stream << "=\"" << Escape(mValue);
    stream << "\"";
}

static void Indent(std::ostream& stream, int depth) {
    for (int i = 0; i < depth; i++) {
        stream << "\t";
    }
}

void XmlComment::Write(std::ostream& stream, int depth) const {
    Indent(stream, depth);
    stream << "<!--" << mText << "-->" << '\n';
}

void XmlText::Write(std::ostream& stream, int depth) const {
    if (mText != "") {
        Indent(stream, depth);
        stream << Escape(mText) << '\n';
    }
}

void XmlElement::Write(std::ostream& stream, int depth) const {
    Indent(stream, depth);
    stream << '<' << mName;
    for (unsigned int i = 0; i < mAttributes.size(); i++) {
        mAttributes[i]->Write(stream);
    }
    if (mChildNodes.empty()) {
        stream << "/>" << '\n';
        return;
    }
    stream << '>' << '\n';
    for (unsigned int i = 0; i < mChildNodes.size(); i++) {
        mChildNodes[i]->Write(stream, depth + 1);
    }
    Indent(stream, depth);
    stream << "</" << mName << '>' << '\n';
}

// Holds the text of a tree while it is written; the name is descriptive. XmlDocument::Save(const char*) of the module
// is the function that needs it. How the text gets from here into the file is unknown: str() (0x803AD668) is not the
// way, its weak copy would stand in this file.
class XmlWriter {
public:
    XmlWriter();
    void Write(const XmlElement* root);

private:
    std::ostringstream mStream;
};

XmlWriter::XmlWriter() {}

void XmlWriter::Write(const XmlElement* root) {
    root->Write(mStream, 0);
}

// Both are inline in the header of the module. They stand here because the function of this file that calls them, which
// is not rebuilt (perhaps XmlDomReader::Parse of the module), left only the text of the vector.
void XmlElement::AddAttribute(XmlAttribute* attribute) {
    mAttributes.push_back(attribute);
}

void XmlElement::AddChildNode(XmlNode* node) {
    mChildNodes.push_back(node);
}

XmlReader::XmlReader(const char* text, unsigned int size)
    : mText(text), mSize(size), mPos(0), mType(TYPE_NONE), mIsEmpty(0) {
    SkipDeclarations();
}

bool XmlReader::HasText() const {
    return mPos < mSize;
}

void XmlReader::Next() {
    mIsEmpty = 0;
    switch (mType) {
        case TYPE_ELEMENT:
            while (mPos < mSize) {
                if (mText[mPos] == '>') {
                    mPos++;
                    break;
                }
                if (mText[mPos] == '/' && mText[mPos + 1] == '>') {
                    mIsEmpty = 1;
                    mPos += 2;
                    break;
                }
                Skip();
            }
            break;
        case TYPE_COMMENT:
            while (mPos < mSize) {
                if (mText[mPos] == '>') {
                    mPos++;
                    break;
                }
                Skip();
            }
            break;
        case TYPE_END_ELEMENT:
        case TYPE_TEXT:
            while (mPos < mSize) {
                if (mText[mPos] == '<') {
                    break;
                }
                Skip();
            }
            break;
    }

    if (mIsEmpty) {
        mType = TYPE_END_ELEMENT;
        return;
    }
    if (mText[mPos] == '<') {
        if (mText[mPos + 1] == '/') {
            mType = TYPE_END_ELEMENT;
            mPos += 2;
            return;
        }
        // BUG: a comment starts with "<!--". It is read as an element like this.
        if (mText[mPos + 1] == '-' && mText[mPos + 2] == '-') {
            mType = TYPE_COMMENT;
            mPos += 3;
            return;
        }
        mType = TYPE_ELEMENT;
        mPos++;
        return;
    }
    if (mType == TYPE_ELEMENT) {
        mType = TYPE_TEXT;
        return;
    }
    mType = TYPE_NONE;
}

const std::string& XmlReader::GetName() {
    if (mIsEmpty) {
        return mName;
    }
    mBuffer.clear();
    for (unsigned int pos = mPos; pos < mSize; pos++) {
        // BUG: in "<name/>" the '/' becomes a part of the name.
        if (IsSpace(mText[pos]) || mText[pos] == '>') {
            break;
        }
        mBuffer += mText[pos];
        if (IsLead(mText[pos])) {
            mBuffer += mText[++pos];
        }
    }
    mResult = mBuffer.c_str();
    mName = mResult;
    return mResult;
}

const std::string& XmlReader::GetAttribute(int no) {
    mBuffer.clear();
    if (mType != TYPE_ELEMENT) {
        mResult.clear();
        return mResult;
    }

    unsigned int pos = mPos;
    while (pos < mSize) {
        if (IsSpace(mText[pos]) || mText[pos] == '>') {
            break;
        }
        if (IsLead(mText[pos])) {
            pos++;
        }
        pos++;
    }

    int count = 0;
    bool quoted = false;
    for (; pos < mSize; pos++) {
        if (mText[pos] == '>') {
            break;
        }
        if (!quoted && IsSpace(mText[pos])) {
            continue;
        }
        if (mText[pos] == '"') {
            quoted = !quoted;
            if (!quoted) {
                count++;
            }
        } else if (quoted && no == count) {
            mBuffer += mText[pos];
            if (IsLead(mText[pos])) {
                mBuffer += mText[++pos];
            }
        }
        if (no < count) {
            break;
        }
    }
    mResult = mBuffer.c_str();
    return mResult;
}

void XmlReader::SkipDeclarations() {
    while (true) {
        while (mPos < mSize) {
            if (!IsSpace(mText[mPos])) {
                break;
            }
            Skip();
        }
        if (mPos >= mSize) {
            return;
        }
        if (mText[mPos] != '<') {
            return;
        }
        if (mText[mPos + 1] != '?' && mText[mPos + 1] != '!') {
            return;
        }
        mPos += 3;
        while (mPos < mSize) {
            // BUG: a declaration with "<!" ends with ">" and not with "!>", so the text behind it is skipped as well.
            if ((mText[mPos - 1] == '?' || mText[mPos - 1] == '!') && mText[mPos] == '>') {
                mPos++;
                break;
            }
            Skip();
        }
    }
}

}  // namespace atn
