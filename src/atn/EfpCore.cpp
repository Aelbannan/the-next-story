#include "atn/Crc.h"
#include "atn/LoadEfp.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "atn/XmlReader.h"

#include <macros.h>
#include <stdio.h>

namespace atn {

// 0x8024373C
EfpCore::EfpCore() : mState(STATE_NONE), mLength(0), mLastFrame(0) {}

// 0x802437B4
void EfpCore::StartLoad(const char* name) {
    mState = STATE_PARSE;
}

// 0x802437C0
void EfpCore::Release() {
    mEntries.Destroy();
    mState = STATE_NONE;
}

// 0x80243814
int EfpCore::UpdateLoad(char* buffer, unsigned int size) {
    switch (mState) {
        case STATE_PARSE:
            Parse(buffer, size);
            mState = STATE_LOADING;
            // fall through
        case STATE_LOADING:
            for (unsigned int i = 0; i < mEntries.size(); i++) {
                if (mEntries[i].mFile.IsLoading()) {
                    return 1;
                }
            }
            CalcLength();
            mState = STATE_READY;
            break;
    }
    return 0;
}

// 0x802438C4
EfpCore::Entry& EfpCore::GetEntry(unsigned int no) {
    return mEntries[no];
}

// 0x802438D4: reads the XML text of the file
void EfpCore::Parse(const char* text, unsigned int size) {
    // Which element the text is in. The names are descriptive.
    enum { STATE_SEQUENCE = 0, STATE_EFFECT = 1, STATE_THROW = 2 };

    XmlReader reader(text, size);
    int no = 0;
    int state = STATE_SEQUENCE;
    int version = 1;
    mLastFrame = 0;
    while (reader.HasText()) {
        XmlReader::Type type = reader.GetType();
        if (type == XmlReader::TYPE_ELEMENT) {
            std::string name = reader.GetName();
            switch (state) {
                case STATE_SEQUENCE:
                    if (name == "EffectSequencer") {
                        version = atoi(reader.GetAttribute(0).c_str());
                    } else if (name == "EffectLine") {
                        mEntries.Create(atoi(reader.GetAttribute(0).c_str()), MEMORY_TAG_7, "EffectLine");
                    } else if (name == "Effect") {
                        char path[256];
                        sprintf(path, "%s", reader.GetAttribute(0).c_str());
                        GetEntry(no).mFile.LoadRequest(path);
                        GetEntry(no).mEnabled = atoi(reader.GetAttribute(1).c_str());
                        state = STATE_EFFECT;
                    }
                    break;
                case STATE_EFFECT:
                    if (name == "Frame") {
                        GetEntry(no).mStart = atoi(reader.GetAttribute(0).c_str());
                        GetEntry(no).mEnd = atoi(reader.GetAttribute(1).c_str());
                        mLastFrame = MAX(mLastFrame, GetEntry(no).mEnd);
                    } else if (name == "Pos") {
                        GetEntry(no).mPosition.x = atof(reader.GetAttribute(0).c_str());
                        GetEntry(no).mPosition.y = atof(reader.GetAttribute(1).c_str());
                        GetEntry(no).mPosition.z = atof(reader.GetAttribute(2).c_str());
                    } else if (name == "Rot") {
                        GetEntry(no).mRotation.x = atof(reader.GetAttribute(0).c_str());
                        GetEntry(no).mRotation.y = atof(reader.GetAttribute(1).c_str());
                        GetEntry(no).mRotation.z = atof(reader.GetAttribute(2).c_str());
                        DegreeToRadian(GetEntry(no).mRotation);
                    } else if (name == "Scl") {
                        GetEntry(no).mScale = atof(reader.GetAttribute(0).c_str());
                    } else if (name == "Color") {
                        GetEntry(no).mColor.a = atof(reader.GetAttribute(0).c_str());
                        GetEntry(no).mColor.r = atof(reader.GetAttribute(1).c_str());
                        GetEntry(no).mColor.g = atof(reader.GetAttribute(2).c_str());
                        GetEntry(no).mColor.b = atof(reader.GetAttribute(3).c_str());
                    } else if (name == "Parent") {
                        GetEntry(no).mType = atoi(reader.GetAttribute(0).c_str());
                        std::string node = reader.GetAttribute(1);
                        GetEntry(no).mNodeId = crc32(node.c_str());
                        GetEntry(no).mLocatorFlags = atoi(reader.GetAttribute(3).c_str());
                        GetEntry(no).mLife = atoi(reader.GetAttribute(4).c_str());
                        if (version < 2 && GetEntry(no).mLife == 0) {
                            GetEntry(no).mLife = -1;
                        }
                    } else if (name == "Throw") {
                        state = STATE_THROW;
                    } else if (name == "Erase") {
                    }
                    break;
            }
        } else if (type == XmlReader::TYPE_END_ELEMENT) {
            std::string name = reader.GetName();
            switch (state) {
                case STATE_EFFECT:
                    if (name == "Effect") {
                        state = STATE_SEQUENCE;
                        no++;
                    }
                    break;
                case STATE_THROW:
                    if (name == "Throw") {
                        state = STATE_EFFECT;
                    }
                    break;
            }
        }
        reader.Next();
    }
}

// 0x802440F0: finds out how long the effects last
void EfpCore::CalcLength() {
    mLength = 1;
    for (unsigned int i = 0; i < mEntries.size(); i++) {
        const Entry& entry = mEntries[i];
        if (entry.mEnabled != 0) {
            int length = entry.mEnd - entry.mStart;
            int frame = entry.mFile.GetEndFrame(length < 0 ? 0 : length);
            if (frame == 0) {
                mLength = 0;
                break;
            }
            mLength = MAX(mLength, frame + entry.mStart);
        }
    }
    if (mLength < mLastFrame) {
        mLastFrame = mLength;
    }
}

}  // namespace atn
