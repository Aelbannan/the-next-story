#include "HomeButtonMenu.h"

#include <revolution/KPAD.h>

#include "HomeButtonMenuUtil.h"
#include "MemoryTag.h"
#include "ResetShutdown.h"
#include "atn/AudioDevice.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/NandManager.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SoundManager.h"
#include "atn/WiiPad.h"

HomeButtonMenu* HomeButtonMenu::instance_;

void HomeButtonMenu::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) HomeButtonMenu(parent);
    }
}

HomeButtonMenu::HomeButtonMenu(atn::Task* parent)
    : mState(STATE_CLOSED), mIsEnabled(1), mIsIconVisible(0), mIsIconEnabled(1), mParent(parent), mIconTime(0) {
    InitHomeButton(&mInfo, &mSoundData, &mSoundBuffer);
    mIcon.LoadRequestWait("/hbm/ban_home_button.texture");
}

HomeButtonMenu::~HomeButtonMenu() {
    ExitHomeButton(&mInfo, &mSoundData, &mSoundBuffer);
}

void HomeButtonMenu::Update() {
    if (mState == STATE_CLOSED) {
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_HOME) ||
            atn::Pad::instance_->Press(atn::Pad::PORT_1, atn::Pad::KEY_HOME) ||
            atn::Pad::instance_->Press(atn::Pad::PORT_2, atn::Pad::KEY_HOME) ||
            atn::Pad::instance_->Press(atn::Pad::PORT_3, atn::Pad::KEY_HOME)) {
            if (mIsEnabled && !atn::NandManager::instance_->IsBusy()) {
                mState = STATE_OPEN;
                atn::SoundManager::instance_->SetPauseAll(1, atn::SoundManager::PAUSE_HOME_MENU, 9);
                atn::AudioDevice::Order()->SetPauseSoundFx(1, 1, 8);
                OpenHomeButton(&mControllers);
                atn::WiiPad::instance_->SetPointerEnabled(1);
                atn::WiiPad::instance_->mRequireFreestyle[0] = 0;
                for (int i = 0; i < 4; i++) {
                    KPADEnableDPD(i);
                }
                mIsIconVisible = 0;
            } else if (!mIsIconVisible && mIsIconEnabled) {
                mIsIconVisible = 1;
                mIconTime = 0;
            }
        }
        if (mIsIconVisible) {
            DrawIcon();
        }
    } else if (mState == STATE_OPEN) {
        int button = UpdateHomeButton(&mControllers);
        if (button >= 0) {
            switch (button) {
            case HBM_SELECT_BTN1:
                ResetShutdown::instance_->RequestReturnToMenu(1);
                mState = STATE_END;
                break;
            case HBM_SELECT_BTN2:
                ResetShutdown::instance_->RequestRestart(1);
                mState = STATE_END;
                break;
            default:
                atn::SoundManager::instance_->SetPauseAll(0, atn::SoundManager::PAUSE_HOME_MENU, 9);
                atn::AudioDevice::Order()->SetPauseSoundFx(0, 1, 0);
                atn::WiiPad::instance_->SetPointerEnabled(0);
                atn::WiiPad::instance_->mRequireFreestyle[0] = 1;
                mState = STATE_CLOSED;
                break;
            }
        } else {
            atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_DEBUG, -100000.0f);
        }
    }
}

void HomeButtonMenu::Render(atn::RenderManager* render) {
    DrawHomeButton();
}

// 0x80440994
void HomeButtonMenu::DrawIcon() {
    float alpha = 1.0f;
    if (mIconTime < 8) {
        alpha = mIconTime / 8.0f;
    } else if (mIconTime > 38) {
        alpha = (46 - mIconTime) / 8.0f;
    }
    unsigned int color = ((unsigned int)(255.0f * alpha) << 24) | 0xFFFFFF;

    // The icon keeps its shape on a 16:9 picture.
    atn::GraphicsDevice* device = atn::GraphicsDevice::instance_;
    float aspect = device->mIsWide ? 4.0f / 3.0f : 1.0f;
    int viWidth = device->mRenderMode.viWidth;
    int viHeight = device->mRenderMode.viHeight;
    float scaleX = (float)device->GetWidth() / (float)viWidth;
    float scaleY = (float)device->GetHeight() / (float)viHeight;
    float width = 64.0f;
    float height = 64.0f;
    width /= scaleY * (aspect * scaleX);
    height *= scaleY;
    atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_DEBUG;
    atn::DrawHelper::instance_->DrawD2(60.0f, 60.0f, -10000.0f, width, height, color, &mIcon, true);
    atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_2D_OBJECT;

    mIconTime++;
    if (mIconTime > 46) {
        mIsIconVisible = 0;
    }
}
