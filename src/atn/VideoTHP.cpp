#include "atn/VideoTHP.h"

#include <revolution/GX.h>
#include <revolution/OS.h>

#include "atn/AudioDevice.h"
#include "atn/File.h"
#include "atn/GraphicsDevice.h"
#include "atn/IRenderLayer.h"
#include "atn/MemoryManager.h"
#include "atn/RenderManager.h"
#include "tns/blocking_draws.hpp"
#include "tns/widescreen.hpp"

atn::VideoTHP* gVideoTHP;

namespace atn {

VideoTHP::VideoTHP(const char* name) : mName(name), mFrame(0), mScale(1.0f, 1.16f), mOffset(0.0f, -32.0f) {
    MindowsFolder* folder = mMindows.CreateFolder(FileGetLeaf(name).c_str());
    folder->AddVector2("Scale", &mScale, 0.1f, 100.0f, 0.01f, 0, 0);
    folder->AddVector2("Offset", &mOffset, -640.0f, 640.0f, 0.5f, 0, 0);
}

VideoTHP::~VideoTHP() {
    Close();
}

void VideoTHP::Open() {
    THPSimpleInit(1);
    THPSimpleOpen(mName.c_str());
    THPSimpleGetVideoInfo(&mVideoInfo);
    THPSimpleGetAudioInfo(&mAudioInfo);

    unsigned int size = THPSimpleCalcNeedMemory();
    mBuffer = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
    if (mBuffer == 0) {
        OSPanic("atn_video_thp.cpp", 0x35, "Can't allocate the memory\n");
    }
    THPSimpleSetBuffer(mBuffer);
    mState = STATE_READY;
    gVideoTHP = this;
}

void VideoTHP::Close() {
    if (mState != STATE_CLOSED) {
        if (mState == STATE_PLAY || mState == STATE_STOP) {
            THPSimpleAudioStop();
            THPSimpleLoadStop();
        }
        THPSimpleClose();
        THPSimpleQuit();
        MemoryManager::Instance()->Free(mBuffer);
        mState = STATE_CLOSED;
        gVideoTHP = 0;
    }
}

void VideoTHP::DrawRegister() {
    RenderManager::instance_->AddRender(this, RenderManager::LAYER_2D_OBJECT, mDepth);
}

void VideoTHP::Render(RenderManager* render) {
    switch (mState) {
        case STATE_START:
            THPSimplePreLoad(1);
            THPSimpleAudioStart();
            if (AudioDevice::Order() != 0) {
                THPSimpleSetOutputMode(AudioDevice::Order()->GetOutputMode() != nw4r::snd::OUTPUT_MODE_MONO);
            }
            mState = STATE_PLAY;
            mFrame = 0;
            // fall through
        case STATE_PLAY:
            if (mFrame >= THPSimpleGetTotalFrame() - 1) {
                mEnded = 1;
            }
            if (mLoop == 0 && mFrame >= THPSimpleGetTotalFrame() - 1) {
                mState = STATE_STOP;
            } else {
                THPSimpleDecode(0);
                break;
            }
            // fall through
        case STATE_STOP:
            THPSimpleAudioStop();
            THPSimpleLoadStop();
            mState = STATE_READY;
            // fall through
        case STATE_READY:
            return;
    }

    GraphicsDevice* device = GraphicsDevice::instance_;
    int screenWidth = device->GetWidth();
    int screenHeight = device->GetHeight();
    int viHeight = device->mRenderMode.viHeight;
    float ratio = (float)screenHeight / (float)viHeight;
    int x;
    int y;
    int width;
    int height;
    if (mLayout == LAYOUT_CENTER) {
        width = mVideoInfo.xSize;
        height = mVideoInfo.ySize;
        x = (int)(mPosition.x - (float)(mVideoInfo.xSize / 2));
        y = (int)(mPosition.y - (float)(mVideoInfo.ySize / 2));
    } else if (mLayout == LAYOUT_FIT || mLayout == LAYOUT_FULL) {
        if (device->mIsWide) {
            x = 0;
            y = 0;
            width = screenWidth;
            height = screenHeight;
        } else {
            if (mLayout == LAYOUT_FIT) {
                int safeHeight = screenHeight - 64;
                height = safeHeight;
                width = (int)((float)safeHeight * ((float)(screenWidth * 48 / 36) / ratio) / (float)screenHeight);
            } else {
                height = screenHeight;
                width = screenWidth * 48 / 36;
            }
            x = (screenWidth - width) / 2;
            y = (screenHeight - height) / 2;
        }
    } else {
        if (device->mIsWide) {
            height = 416;
            x = 0;
            y = (int)(0.5f * ((float)screenHeight - (float)height));
            width = screenWidth;
        } else {
            int safeHeight = screenHeight - 64;
            height = safeHeight;
            y = 32;
            width = (int)((float)(screenWidth * safeHeight / (screenHeight * 36 / 48)) / ratio);
            x = (screenWidth - width) / 2;
        }
    }
    tns::widescreen::toFrameBuffer(x, y, width, height, (float)screenWidth, (float)screenHeight);
    {
        const tns::BlockingDraws blockingDraws;  // or the first pictures are missing
        mFrame = THPSimpleDrawCurrentFrame(&device->mRenderMode, x, y, width, height);
    }
    GXDrawDone();
    RenderManager::instance_->GetLayer(RenderManager::LAYER_2D_OBJECT)->Begin();
}

void VideoTHP::Prerender(RenderManager* render) {}

void VideoTHP::SetVolume(int frame, float volume) {
    THPSimpleSetVolume((int)(127.0f * volume), frame * 1000 / 30);
}

int VideoTHP::GetVolume() {
    return THPSimpleGetVolume();
}

int VideoTHP::GetFrame() {
    return mFrame;
}

int VideoTHP::GetFrameNum() {
    return THPSimpleGetTotalFrame();
}

float VideoTHP::GetFrameRate() {
    return THPSimpleGetFrameRate();
}

}  // namespace atn
