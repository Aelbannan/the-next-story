// Reads the files of 2D layouts (.d2b). The name of the file is descriptive.
#include "atn/D2A_Data.h"
#include "atn/D2A_Frame.h"
#include "atn/D2A_Line.h"
#include "atn/D2A_Manager.h"
#include "atn/D2A_Message.h"
#include "atn/D2A_Reference.h"
#include "atn/D2A_Texture.h"
#include "atn/D2A_Window.h"
#include "atn/ParseByteCode.h"
#include "std/basic_string.h"
#include "std/ios_base/Init.h"
#include "std/vector.h"

#include <string.h>

#include <tns/endian.hpp>

namespace atn {

namespace {

// The names of the reader classes and functions are descriptive.
struct LoadContext {
    LoadContext() : mVersion(0) {}

    D2A_Data* mData;                  // +0x00
    D2A_Manager::TextTable* mTexts;   // +0x04
    int mVersion;                     // +0x08
    int mLoadTexture;                 // +0x0C: second argument of D2A_Texture::LoadTexture
};

class LoadReader {
public:
    LoadReader(const char* file, unsigned int size) : mFile(file), mSize(size), mPosition(0) {}

    template <typename T>
    void Read(T& value) {
        value = tns::be_load<T>(mFile + mPosition);
        mPosition += sizeof(T);
    }
    template <typename T>
    void ReadBytes(T* buffer, int size) {
        if (size > 0) {
            memcpy(buffer, mFile + mPosition, size);
            mPosition += size;
        }
    }
    void Read(wchar_t* buffer, int num) {
        // Inferred: the guard before the loop of atn::ReadLayout is made for a local that has the address of mPosition.
        // The characters have 16 bits in the file, wchar_t may have more.
        int& position = mPosition;
        for (int i = 0; i < num; i++) {
            buffer[i] = tns::be_load<u16>(mFile + position);
            position += sizeof(u16);
        }
    }
    template <typename T>
    void Read(const char* name, T& value);
    void Skip(int size) { mPosition += size; }
    LoadContext* GetContext() const { return mContext; }

    const char* mFile;       // +0x00
    unsigned int mSize;      // +0x04
    int mPosition;           // +0x08
    LoadContext* mContext;   // +0x0C
};

inline SimpleArray<d2a::KeyFloat>& GetKeys(D2A_Data* data, const d2a::KeyFloatList& list) {
    return data->mKeyFloats;
}
inline SimpleArray<d2a::KeyInt>& GetKeys(D2A_Data* data, const d2a::KeyIntList& list) {
    return data->mKeyInts;
}
inline SimpleArray<d2a::KeyWstr>& GetKeys(D2A_Data* data, const d2a::KeyWstrList& list) {
    return data->mKeyStrings;
}

template <typename T, typename Key, typename List, int N, int LIST>
inline void ReadVar(LoadReader& reader, d2a::VarBase<T, Key, List, N, LIST>& variable) {
    SimpleArray<Key>& keys = GetKeys(reader.GetContext()->mData, variable.mKeys[0]);
    unsigned int crc = 0;
    reader.Read(crc);
    variable.mCrc = crc;
    for (unsigned int i = 0; i < N; i++) {
        int size = 0;
        int index = 0;
        reader.Read(size);
        reader.Read(index);
        if (index >= 0 && keys.size() != 0) {
            variable.mKeys[i].SetKeys(&keys[index], size);
        }
    }
}

inline void ReadFormula(LoadReader& reader, D2A_Data* data, int& offset, D2AFormula& formula) {
    reader.Read(offset);
    if (offset >= 0 && data->mFormulas.size() != 0) {
        formula.mCode = &data->mFormulas[offset];
    }
}

inline void ReadString(LoadReader& reader, std::string& text) {
    char buffer[256];
    int size;
    reader.Read(size);
    reader.ReadBytes(buffer, size);
    buffer[size] = '\0';
    text = buffer;
}

// 0x80200ED0
template <typename Reader>
void Read(Reader& reader, const char* name, D2A_Common& part) {
    D2A_Data* data = reader.GetContext()->mData;
    unsigned int crc = 0;
    unsigned short number = 0;
    reader.Read(crc);
    reader.Read(number);
    part.mCrc = crc;
    reader.Read(part.mFlags);
    reader.Read(part.mStartFrame);
    reader.Read(part.mEndFrame);
    ReadVar(reader, part.mPos);
    ReadVar(reader, part.mColor);
    ReadVar(reader, part.mRotate);
    ReadVar(reader, part.mBlend);
    reader.Read(part.mCenterX);
    reader.Read(part.mCenterY);
    reader.Read(part.mShadowKind);
    ReadVar(reader, part.mShadowColor);
    ReadVar(reader, part.mShadowLength);
    int offset = 0;
    ReadFormula(reader, data, offset, part.mPosFormulas[0]);
    ReadFormula(reader, data, offset, part.mPosFormulas[1]);
    ReadFormula(reader, data, offset, part.mPosFormulas[2]);
    ReadFormula(reader, data, offset, part.mPosFormulas[3]);
    ReadFormula(reader, data, offset, part.mPosFormulas[4]);
    ReadFormula(reader, data, offset, part.mColorFormulas[0]);
    ReadFormula(reader, data, offset, part.mColorFormulas[1]);
    ReadFormula(reader, data, offset, part.mColorFormulas[2]);
    ReadFormula(reader, data, offset, part.mColorFormulas[3]);
    ReadFormula(reader, data, offset, part.mRotateFormula);
}

// 0x80201794
template <typename Reader>
void Read(Reader& reader, const char* name, D2A_Texture& texture) {
    D2A_Data* data = reader.GetContext()->mData;
    reader.Read("Common", (D2A_Common&)texture);
    std::string file;
    std::string mask;
    ReadString(reader, file);
    ReadString(reader, mask);
    ReadVar(reader, texture.mUv);
    ReadVar(reader, texture.mMaskUv);
    int offset = 0;
    ReadFormula(reader, data, offset, texture.mUvFormulas[0]);
    ReadFormula(reader, data, offset, texture.mUvFormulas[1]);
    ReadFormula(reader, data, offset, texture.mUvFormulas[2]);
    ReadFormula(reader, data, offset, texture.mUvFormulas[3]);
    ReadFormula(reader, data, offset, texture.mMaskUvFormulas[0]);
    ReadFormula(reader, data, offset, texture.mMaskUvFormulas[1]);
    ReadFormula(reader, data, offset, texture.mMaskUvFormulas[2]);
    ReadFormula(reader, data, offset, texture.mMaskUvFormulas[3]);
    texture.LoadTexture(file.c_str(), reader.GetContext()->mLoadTexture);
    if ((texture.mFlags & D2A_Texture::FLAG_MASK) == D2A_Texture::FLAG_MASK) {
        texture.LoadMask(mask.c_str(), reader.GetContext()->mLoadTexture);
    }
}

// These five are inlined in atn::ReadLayout, which has only the names of the two functions above.
inline void ReadPart(LoadReader& reader, D2A_Message& message) {
    reader.Read("Common", (D2A_Common&)message);
    reader.Read(message.mLang);
    reader.Read(message.mAlign);
    ReadVar(reader, message.mText);
}

inline void ReadPart(LoadReader& reader, D2A_Frame& frame) {
    reader.Read("Common", (D2A_Common&)frame);
}

inline void ReadPart(LoadReader& reader, D2A_Line& line) {
    reader.Read("Common", (D2A_Common&)line);
}

inline void ReadPart(LoadReader& reader, D2A_Window& window) {
    reader.Read("Common", (D2A_Common&)window);
    reader.Read(window.mResource);
    reader.Read(window.mScale.x);
    reader.Read(window.mScale.y);
    reader.Read(window.mBorder.x);
    reader.Read(window.mBorder.y);
}

inline void ReadPart(LoadReader& reader, D2A_Reference& reference) {
    reader.Read("Common", (D2A_Common&)reference);
    int partNum = 0;
    reader.Read(partNum);
    reference.mParts.Create(partNum, MEMORY_TAG_8);
    for (unsigned int i = 0; i < reference.mParts.size(); i++) {
        unsigned short number = 0;
        reader.Read(number);
        reference.mParts[i] = (D2A_Common*)(uintptr_t)number;
    }
}

inline void ReadItem(LoadReader& reader, d2a::KeyInt& key) {
    reader.Read(key.mFrame);
    reader.Read(key.mValue);
}

inline void ReadItem(LoadReader& reader, d2a::KeyFloat& key) {
    reader.Read(key.mFrame);
    reader.Read(key.mValue);
}

inline void ReadItem(LoadReader& reader, d2a::KeyWstr& key) {
    reader.Read(key.mFrame);
    wchar_t buffer[256];
    int size;
    reader.Read(size);
    reader.Read(buffer, size);
    buffer[size] = L'\0';
    key.mValue = buffer;
}

inline void ReadItem(LoadReader& reader, d2a::VarFloat& variable) { ReadVar(reader, variable); }

// The four lists of atn::ReadLayout have their own counter and end.
template <typename T>
inline void ReadArray(LoadReader& reader, T* items, int num) {
    for (int i = 0; i < num; i++) {
        ReadItem(reader, items[i]);
    }
}

template <typename T>
inline void LoadReader::Read(const char* name, T& value) {
    atn::Read(*this, name, value);
}

}  // namespace

int ReadLayout(const char* file, unsigned int size, D2A_Data* data, D2A_Manager::TextTable* texts, int loadTexture) {
    LoadReader reader(file, size);
    LoadContext context;
    context.mData = data;
    context.mTexts = texts;
    context.mLoadTexture = loadTexture;
    reader.mContext = &context;
    reader.Read(context.mVersion);

    int textureNum = 0;
    int messageNum = 0;
    int frameNum = 0;
    int lineNum = 0;
    int referenceNum = 0;
    int windowNum = 0;
    reader.Read(textureNum);
    reader.Read(messageNum);
    reader.Read(frameNum);
    reader.Read(lineNum);
    reader.Read(referenceNum);
    if (context.mVersion >= 0x514) {
        reader.Read(windowNum);
    }
    data->ReserveParts(textureNum, messageNum, frameNum, lineNum, referenceNum, windowNum);

    if (context.mVersion >= 0x578) {
        float value = 0.0f;
        reader.Read(value);
        data->mField60 = value;
        reader.Read(value);
        data->mField64 = value;
    }

    int formulaSize = 0;
    int keyIntNum = 0;
    int keyFloatNum = 0;
    int keyStringNum = 0;
    int animNum = 0;
    int nameNum = 0;
    reader.Read(formulaSize);
    data->mFormulas.Create(formulaSize, MEMORY_TAG_8);
    reader.Read(keyIntNum);
    data->mKeyInts.Create(keyIntNum, MEMORY_TAG_8);
    reader.Read(keyFloatNum);
    data->mKeyFloats.Create(keyFloatNum, MEMORY_TAG_8);
    reader.Read(keyStringNum);
    data->mKeyStrings.Create(keyStringNum, MEMORY_TAG_8);
    reader.Read(animNum);
    data->mAnims.Create(animNum, MEMORY_TAG_8);

    d2a::VarCounts counts;
    reader.Read(counts.mFloats);
    reader.Read(counts.mPositions);
    reader.Read(counts.mUvs);
    reader.Read(counts.mColors);
    reader.Read(counts.mStrings);
    reader.Read(counts.mInts);
    data->mVars.Reserve(&counts);
    reader.Read(nameNum);

    reader.ReadBytes(data->mFormulas.GetData(), formulaSize);

    ReadArray(reader, data->mKeyInts.GetData(), data->mKeyInts.size());
    ReadArray(reader, data->mKeyFloats.GetData(), data->mKeyFloats.size());
    ReadArray(reader, data->mKeyStrings.GetData(), data->mKeyStrings.size());
    // The names are not needed.
    int nameSize = 0;
    reader.Read(nameSize);
    reader.Skip(nameSize);
    reader.Skip(nameNum * 8);

    ReadArray(reader, data->mAnims.GetData(), data->mAnims.size());
    std::vector<float*> variables;
    variables.resize(data->mAnims.size());
    for (unsigned int i = 0; i < data->mAnims.size(); i++) {
        variables[i] = &data->mAnims[i].mValues[0];
    }
    ParseByteCode::Link(&data->mFormulas, variables);

    int partNum = textureNum + messageNum + frameNum + lineNum + referenceNum + windowNum;
    for (int i = 0; i < partNum; i++) {
        unsigned short type = 0;
        unsigned short index = 0;
        reader.Read(type);
        reader.Read(index);
        switch (type) {
        case PART_TEXTURE:
            reader.Read("Texture", *(D2A_Texture*)data->AddPart(type, index));
            break;
        case PART_MESSAGE:
            ReadPart(reader, *(D2A_Message*)data->AddPart(type, index));
            break;
        case PART_FRAME:
            ReadPart(reader, *(D2A_Frame*)data->AddPart(type, index));
            break;
        case PART_LINE:
            ReadPart(reader, *(D2A_Line*)data->AddPart(type, index));
            break;
        case PART_WINDOW:
            ReadPart(reader, *(D2A_Window*)data->AddPart(type, index));
            break;
        case PART_REFERENCE:
            ReadPart(reader, *(D2A_Reference*)data->AddPart(type, index));
            break;
        }
    }

    for (unsigned int i = 0; i < data->mAnims.size(); i++) {
        data->mVars.AddVariable(&data->mAnims[i]);
    }

    for (unsigned int i = 0; i < data->mChildren.size(); i++) {
        if ((PartType)data->mChildren[i]->mType == PART_REFERENCE) {
            D2A_Reference* reference = (D2A_Reference*)data->mChildren[i];
            for (unsigned int j = 0; j < reference->mParts.size(); j++) {
                D2A_Common* child = data->FindPartByIndex((unsigned int)(uintptr_t)reference->mParts[j]);
                reference->mParts[j] = child;
                child->SetParent(reference);
            }
        }
    }

    if (texts != 0) {
        // A text of 0xFFFF and a number is replaced by one of the table.
        for (unsigned int i = 0; i < data->mChildren.size(); i++) {
            if ((PartType)data->mChildren[i]->mType == PART_MESSAGE) {
                D2A_Message* message = (D2A_Message*)data->mChildren[i];
                for (int j = 0; j < message->mText.mKeys[0].GetSize(); j++) {
                    if (message->mText.mKeys[0].GetKey(j).mValue.size() == 0) {
                        continue;
                    }
                    std::wstring& text = message->mText.mKeys[0].GetKey(j).mValue;
                    if (text[0] == 0xFFFF) {
                        unsigned int id;
                        if (context.mVersion >= 0x581) {
                            id = text[1] << 20;
                            id += (text[2] & 0xFFF) << 8;
                            id += text[3] & 0xFF;
                        } else {
                            id = text[1];
                        }
                        texts->FindText(text, id);
                    }
                }
            }
        }
    }
    return 1;
}

}  // namespace atn
