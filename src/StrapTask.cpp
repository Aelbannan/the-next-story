#include "StrapTask.h"

#include <revolution/sc.h>
#include <stdio.h>

#include "GameTextList.h"
#include "HomeButtonMenu.h"
#include "MemoryTag.h"
#include "ResetShutdown.h"
#include "Sequence.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/Pad.h"
#include "atn/WiiPad.h"
#include "atn/WordWrap.h"

// Frames of a fade.
static const int FADE_TIME = 15;

inline void StrapTask::SetFreestyleRequired(int isRequired) {
    if (atn::WiiPad::instance_ != 0) {
        atn::WiiPad::instance_->mRequireFreestyle[0] = isRequired;
    }
}

// 0x805A620C
StrapTask* StrapTask::SetTask(atn::Task* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) StrapTask(parent);
    }
    return 0;
}

// 0x805A6270
StrapTask::StrapTask(atn::Task* parent) : atn::Task(parent), mState(STATE_FADE_IN), mStateTime(0), mShowTime(0) {
    u8 language = SCGetLanguage();
    for (int i = 0; i < PAGE_MAX; i++) {
        char name[256];
        if (language == SC_LANG_NL) {
            sprintf(name, "/strap/strap%c_du.texture", 'A' + i);
        } else {
            sprintf(name, "/strap/strap%c_xx.texture", 'A' + i);
        }
        mPages[i].LoadRequest(name);
    }
    HomeButtonMenu::instance_->mIsEnabled = 0;
    HomeButtonMenu::instance_->mIsIconEnabled = 0;
    SetFreestyleRequired(0);
}

// 0x805A6370
StrapTask::~StrapTask() {
    SetFreestyleRequired(1);
}

// 0x805A6404
bool StrapTask::Query() {
    bool isLoaded = true;
    for (int i = 0; i < PAGE_MAX; i++) {
        if (mPages[i].IsLoading()) {
            isLoaded = false;
        }
    }
    return isLoaded;
}

// 0x805A646C
void StrapTask::Execute() {
    switch (mState) {
        case STATE_SHOW: {
            bool isEnd = false;
            if (++mShowTime >= 30 && atn::Pad::instance_->IsAnyKeyPressed(atn::Pad::PORT_0, 0)) {
                isEnd = true;
            }
            if (mShowTime >= 599) {
                isEnd = true;
            }
            if (isEnd) {
                mState = STATE_FADE_OUT;
                mStateTime = 0;
            }
            break;
        }
        case STATE_FADE_IN:
            if ((float)(int)atn::GraphicsDevice::instance_->mRenderMode.viHeight > 500.0f) {
                mStateTime = 0;
                mState = STATE_MESSAGE;
            }
            if (++mStateTime >= FADE_TIME) {
                mState = STATE_SHOW;
            }
            break;
        case STATE_FADE_OUT:
            if (++mStateTime >= FADE_TIME) {
                DeleteTask();
                HomeButtonMenu::instance_->mIsEnabled = 1;
                HomeButtonMenu::instance_->mIsIconEnabled = 1;
                Sequence::instance_->SetNextSequence("Title");
            }
            break;
        case STATE_MESSAGE:
            if (++mStateTime > 45 && atn::Pad::instance_->IsAnyKeyPressed(atn::Pad::PORT_0, 0)) {
                mStateTime = FADE_TIME;
                mState = STATE_MESSAGE_END;
                ResetShutdown::instance_->RequestReturnToMenu(0);
            }
            break;
    }
}

// 0x805A6614
void StrapTask::Draw() {
    int page = mShowTime / 150 % PAGE_MAX;
    float alpha = 1.0f;
    switch (mState) {
        case STATE_FADE_IN:
            alpha = mStateTime / (float)FADE_TIME;
            break;
        case STATE_FADE_OUT:
            alpha = (FADE_TIME - mStateTime) / (float)FADE_TIME;
            break;
        case STATE_MESSAGE:
        case STATE_MESSAGE_END: {
            alpha = alpha < mStateTime / (float)FADE_TIME ? alpha : mStateTime / (float)FADE_TIME;
            std::vector<std::wstring> lines;
            WrapTextLines(lines, GameTextList::instance_->GetText(ID_WARNING_PAL50), 560.0f, 20.0f, true, 1, 0.0f, 0);
            for (unsigned int i = 0; i < lines.size(); i++) {
                float width = atn::Font::instance_->GetFontSizeUnicode(20.0f, lines[i].c_str(), true, 1, 0.0f);
                float x = 0.5f * (640.0f - width);
                float y = 50.0f + 30.0f * i;
                unsigned int color = ((unsigned int)(255.0f * alpha) << 24) | 0xFFFFFF;
                atn::DrawHelper::instance_->DrawFontU(x, y, 0.0f, 20.0f, 20.0f, lines[i].c_str(), color, true, 1, 0.0f,
                                                      false, 0, 0.0f, 0.0f, 0xFF000000);
            }
            return;
        }
    }

    const atn::GraphicsDevice* device = atn::GraphicsDevice::instance_;
    float offset;
    float screenWidth = (float)device->GetWidth();
    // Never read. The game has no instruction of it, only the stack slot of its conversion (0x805A6928).
    float screenHeight = (float)device->GetHeight();
    float aspect = 1.0f;
    float width = 1024.0f;
    float height = 512.0f;
    int viWidth = device->mRenderMode.viWidth;
    int viHeight = device->mRenderMode.viHeight;
    float scaleX = (float)device->GetWidth() / (float)viWidth;
    float scaleY = (float)device->GetHeight() / (float)viHeight;
    float zoom = 1.0f;
    if (device->mIsWide) {
        aspect = 4.0f / 3.0f;
        scaleX = 1.0f;
        offset = 30.0f;
    } else {
        zoom = 0.88f;
        offset = 3.0f;
    }
    float scale = scaleY * (aspect * scaleX) / zoom;
    width /= scale;
    height *= scaleY * zoom;
    screenWidth *= scale;
    float x = 0.5f * (screenWidth - 1024.0f) + offset;
    float y = 0.0f;
    unsigned int color = ((unsigned int)(255.0f * alpha) << 24) | 0xFFFFFF;
    atn::DrawHelper::instance_->DrawD2(x, y, 0.0f, width, height, color, &mPages[page], true);
}
