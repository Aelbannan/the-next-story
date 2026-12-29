#include "atn/ErrorMessage.h"

#include "MemoryTag.h"
#include "atn/DrawHelper.h"

#include <std/basic_string.h>
#include <string.h>

#include <revolution/OS.h>

namespace atn {

ErrorMessage* ErrorMessage::instance_;

void ErrorMessage::Create() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ErrorMessage();
    }
}

void ErrorMessage::AddError(const char* text) {
    // Also in the log: the list on the screen is off by default.
    OSReport("[error] %s\n", text);
    if (!mMessages.full()) {
        MessageInfo info;
        info.mTime = 300;
        info.mColor = 0xFFFF0000;
        if (strlen(text) >= 127) {
            strncpy(&info.mText[0], text, 126);
            info.mText[126] = 0;
        } else {
            info.mText = text;
        }
        mMessages.push_back(info);
    }
}

void ErrorMessage::AddLoadError(const char* name) {
    std::string message("LoadError: ");
    std::string file(name);
    std::string::size_type position = file.find("dvdroot");
    if (position != std::string::npos) {
        file = file.substr(position + 7);
    }
    message += file;
    AddError(message.c_str());
}

void ErrorMessage::AddMessage(const char* text) {
    if (!mMessages.full()) {
        MessageInfo info;
        info.mTime = 300;
        info.mColor = 0xFF00FFFF;
        if (strlen(text) >= 127) {
            strncpy(&info.mText[0], text, 126);
            info.mText[126] = 0;
        } else {
            info.mText = text;
        }
        mMessages.push_back(info);
    }
}

void ErrorMessage::Update(int isDraw) {
    if (isDraw) {
        for (unsigned int i = 0; i < mMessages.size(); i++) {
            DrawHelper::instance_->DrawFont(10.0f, 12.0f * i + 20.0f, -1000.0f, 12.0f, 12.0f,
                                            mMessages[i].mText.c_str(), mMessages[i].mColor, true, 1, 0.0f, false);
        }
    }
    MessageInfo* message = mMessages.begin();
    while (message != mMessages.end()) {
        if (--message->mTime <= 0) {
            mMessages.erase(message);
        } else {
            message++;
        }
    }
}

}  // namespace atn
