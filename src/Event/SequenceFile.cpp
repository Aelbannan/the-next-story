// The file of an Event::Sequence. The name of this source file is descriptive.
#include "Event/Sequence.h"

#include <string.h>

#include "Event/Manager.h"
#include "atn/File.h"
#include "db/EventTable.h"

namespace Event {

unsigned int Sequence::GetFileSize() const {
    if (mFlag.mReadAtOnce == 1) {
        return mFileSize;
    }
    if (mFile.IsLoading()) {
        return 0;
    }
    return mFile.GetSize();
}

const char* Sequence::GetFileData() {
    if (mFlag.mReadAtOnce == 1) {
        return mFileBuffer;
    }
    if (mFile.IsLoading()) {
        return 0;
    }
    return mFile.GetBuffer();
}

void Sequence::FreeFile() {
    if (mFlag.mReadAtOnce == 1) {
        atn::FileFreeBuffer(mFileBuffer, false);
        mFileBuffer = 0;
        mFileSize = 0;
    } else {
        mFile.IsLoading();
        mFile.Release();
    }
}

void Sequence::Import(const char* name, unsigned long direct) {
    if (strstr(name, ".event") != 0) {
        CreateFromBinary(name, direct);
        if (mId == -1) {
            char text[256] = {0};
            const char* start = name;
            if (*start == '/') {
                start = name + 1;
            }
            start += strlen("event2/");
            strcpy(text, start);
            char* extension = strstr(text, ".event");
            if (extension != 0) {
                *extension = '\0';
            }
            mId = db::Event::Table::Instance()->GetIdByFilename(text);
        }
    } else {
        mState = STATE_ERROR;
        return;
    }
    if (mState == STATE_LOADED) {
        SetLightCommandInfos();
    }
    if (Manager::s_Instance != 0) {
        Manager::s_Instance->RequestMap(this, direct);
    }
    std::string path(name);
    mPackName = (atn::FileGetNameWithoutExtension(atn::FileGetLeaf(path)) + ".pk").c_str();
}

// Removed by the linker. Reconstructed from the string ".xml" at 0x80760D83, which stands behind the ".pk" of
// 0x80576034; the name and body are not proven. It follows the name of the ".pk" file above.
std::string Sequence::GetXmlName(const char* name) const {
    std::string path(name);
    return atn::FileGetNameWithoutExtension(atn::FileGetLeaf(path)) + ".xml";
}

void Sequence::SetLightCommandInfos() {
    for (unsigned int i = 0; i < mCuts.size(); i++) {
        Cut* cut = mCuts[i].get();
        for (int j = 0; j < cut->GetSectionCount(); j++) {
            Section* section = cut->GetSection(j);
            if (section->mEnabled != 0) {
                for (int k = 0; k < section->GetChannelCount(); k++) {
                    Channel* channel = section->GetChannel(k);
                    if (channel->mEnabled != 0) {
                        for (int l = 0; l < channel->GetActionCount(); l++) {
                            Action* action = channel->GetAction(l);
                            if (action->GetType() == ActionType::TYPE_LIGHT_SUN) {
                                cut->mLightCommandInfo.mSun = 1;
                            } else if (action->GetType() == ActionType::TYPE_LIGHT_POINT) {
                                cut->mLightCommandInfo.mPoint = 1;
                            } else if (action->GetType() == ActionType::TYPE_LIGHT_SPOT) {
                                cut->mLightCommandInfo.mSpot = 1;
                            } else if (action->GetType() == ActionType::TYPE_LIGHT_AMBIENT) {
                                cut->mLightCommandInfo.mAmbient = 1;
                            }
                        }
                    }
                }
            }
        }
    }
}

}  // namespace Event
