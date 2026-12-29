#include "NewStaffRoll.h"

#include <wchar.h>

#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "GameTask.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/FadeColor.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "db/EventTable.h"

NewStaffRoll::NewStaffRoll(atn::Task* parent)
    : atn::Task(parent), mScrollPos(0.0f), mSpeed(1.3812156f), mBrakePos(0.0f), mStartWaitTime(0.0f), mStopPos(0.0f),
      mStopTime(0.0f), mEndTime(0.0f), mDrawOff(0), mFade(0) {
    mFile.LoadRequest("database/staffroll/staffroll_type1_xx.u16");
    atn::MindowsFolder* folder = mMindows.CreateFolder("StaffRoll");
    folder->AddBool("DrawOff", &mDrawOff, 0, 0);
    folder->AddFloat("Speed", &mSpeed, 0.0f, 10000.0f, 1.0f, 0, 0);
    mLogoTexture.LoadRequest("ui_logo_nm.texture");
}

NewStaffRoll::~NewStaffRoll() {
    if (GameTask::instance_ != 0) {
        mFade = atn::FadeColor::SetTask(GameTask::instance_, 15, 0xFF000000, 0);
        mFade->mStart = 99999;
        mFade->mDepth = 10.0f;
        mFade->mDeleteAtEnd = 1;
        mFade->mActive = 1;
    }
}

bool NewStaffRoll::Query() {
    if (mFile.IsLoading() || mLogoTexture.IsLoading()) {
        return false;
    }
    ParseFile();
    return true;
}

static inline int GetKind(const wchar_t* str) {
    if (wcscmp(str, L"FONT") == 0) {
        return NewStaffRoll::Line::KIND_FONT;
    }
    if (wcscmp(str, L"END") == 0) {
        return NewStaffRoll::Line::KIND_END;
    }
    if (wcscmp(str, L"BRAKE") == 0) {
        return NewStaffRoll::Line::KIND_BRAKE;
    }
    return wcscmp(str, L"COPYRIGHT") != 0 ? 0 : 2;  // KIND_NONE or KIND_COPYRIGHT
}

static inline int GetAlign(const wchar_t* str) {
    if (wcscmp(str, L"CENTER") == 0) {
        return NewStaffRoll::Line::ALIGN_CENTER;
    }
    if (wcscmp(str, L"LEFT") == 0) {
        return NewStaffRoll::Line::ALIGN_LEFT;
    }
    if (wcscmp(str, L"RIGHT") == 0) {
        return NewStaffRoll::Line::ALIGN_RIGHT;
    }
    if (wcscmp(str, L"LEFT_R") == 0) {
        return NewStaffRoll::Line::ALIGN_LEFT_R;
    }
    return wcscmp(str, L"RIGHT_L") != 0 ? 0 : 4;  // ALIGN_CENTER or ALIGN_RIGHT_L
}

void NewStaffRoll::ParseFile() {
    atn::CsvU csv((const wchar_t*)mFile.GetBuffer(), mFile.GetSize() / sizeof(wchar_t));

    unsigned int count = 0;
    while (csv.NextLine()) {
        if (GetKind(csv.GetNextCell()) != Line::KIND_NONE) {
            count++;
        }
    }

    csv.Reset();
    mLines.Create(count);

    float y = 0.0f;
    unsigned int index = 0;
    while (csv.NextLine()) {
        if (index >= mLines.size()) {
            break;
        }
        mLines[index].mKind = GetKind(csv.GetNextCell());
        if (mLines[index].mKind == Line::KIND_NONE) {
            continue;
        }
        mLines[index].mPos = y + atn::atof(csv.GetNextCell()) * 3.0f;
        mLines[index].mFontSize = wcscmp(csv.GetNextCell(), L"SML") == 0 ? 16.0f : 16.0f;  // the same size for all
        mLines[index].mAlign = GetAlign(csv.GetNextCell());
        mLines[index].mText = csv.GetNextCell();
        y = mLines[index].mPos;
        if (mLines[index].mKind == Line::KIND_BRAKE) {
            mBrakePos = y;
        }
        index++;
    }
}

void NewStaffRoll::Execute() {
    if (mStartWaitTime > 0.0f) {
        mStartWaitTime -= atn::RenderConfig::instance_->GetFrameStep();
        if (mStartWaitTime <= 0.0f) {
            mStartWaitTime = 0.0f;
        }
        return;
    }
    if (mScrollPos >= mStopPos && mStopTime > 0.0f) {
        mStopTime -= atn::RenderConfig::instance_->GetFrameStep();
        if (mStopTime <= 0.0f) {
            mStopTime = 0.0f;
        }
        return;
    }
    if (IsEndReached()) {
        if (Event::Manager::s_Instance != 0 && Event::Manager::s_Instance->GetCurrentSequence() != 0 &&
            Event::Manager::s_Instance->GetCurrentSequence()->GetId() == db::EVENT_STAFF_ROLL) {
            return;
        }
        mEndTime += atn::RenderConfig::instance_->GetFrameStep();
        if (mEndTime > 420.0f) {
            Event::Manager::s_Instance->EndBlackMask(1);
            Event::Manager::s_Instance->DeleteSequences();
            Event::Manager::s_Instance->EndFadeColor();
            DeleteTask();
        }
    } else {
        if (mBrakePos > 0.0f && mScrollPos >= mBrakePos) {
            mSpeed *= 0.95f;
        }
        mScrollPos += mSpeed * atn::RenderConfig::instance_->GetFrameStep();
    }
}

void NewStaffRoll::Draw() {
    if (mDrawOff != 0) {
        return;
    }
    float screenW = (float)atn::GraphicsDevice::instance_->GetWidth();
    float screenH = (float)atn::GraphicsDevice::instance_->GetHeight();
    for (unsigned int i = 0; i < mLines.size(); i++) {
        const Line& item = mLines[i];
        float y = screenH - (mScrollPos - item.mPos);
        if (y >= -item.mFontSize && y <= screenH) {
            if (item.mKind == Line::KIND_COPYRIGHT) {
                float texW = (int)GXGetTexObjWidth(mLogoTexture.GetTexObj()) * 0.95f;
                float texH = (int)GXGetTexObjHeight(mLogoTexture.GetTexObj()) * 0.95f;
                float x = 0.0f;
                switch (item.mAlign) {
                    case Line::ALIGN_CENTER:
                        x = (screenW - texW) * 0.5f - 100.0f;
                        break;
                    case Line::ALIGN_LEFT:
                        x = (screenW - texW) * 0.5f - (screenW - 40.0f) * 0.25f;
                        break;
                    case Line::ALIGN_RIGHT:
                        x = (screenW - texW) * 0.5f + (screenW - 40.0f) * 0.25f;
                        break;
                    case Line::ALIGN_LEFT_R:
                        x = screenW * 0.5f - 20.0f - texW;
                        break;
                    case Line::ALIGN_RIGHT_L:
                        x = screenW * 0.5f + 20.0f;
                        break;
                }
                atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_DEBUG;
                atn::DrawHelper::instance_->DrawD2UVWholeMask(x, y, -1.05f, texW, texH, 0.0f, 0.0f, 1.0f, 1.0f,
                                                              0xFFFFFFFF, 0, &mLogoTexture);
                atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
            } else {
                float textW =
                    atn::Font::instance_->GetFontSizeUnicode(item.mFontSize, item.mText.c_str(), true, 1, 0.0f);
                float x = 0.0f;
                switch (item.mAlign) {
                    case Line::ALIGN_CENTER:
                        x = (screenW - textW) * 0.5f;
                        break;
                    case Line::ALIGN_LEFT:
                        x = (screenW - textW) * 0.5f - (screenW - 40.0f) * 0.25f;
                        break;
                    case Line::ALIGN_RIGHT:
                        x = (screenW - textW) * 0.5f + (screenW - 40.0f) * 0.25f;
                        break;
                    case Line::ALIGN_LEFT_R:
                        x = screenW * 0.5f - 20.0f - textW;
                        break;
                    case Line::ALIGN_RIGHT_L:
                        x = screenW * 0.5f + 20.0f;
                        break;
                }
                atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_DEBUG;
                atn::DrawHelper::instance_->DrawFontU(x + 1.0f, y + 1.0f, -1.05f, item.mFontSize, item.mFontSize,
                                                      item.mText.c_str(), 0xFF000000, true, 1, 0.0f, false, 0, 0.0f,
                                                      0.0f, 0xFF000000);
                atn::DrawHelper::instance_->DrawFontU(x, y, -1.05f, item.mFontSize, item.mFontSize, item.mText.c_str(),
                                                      0xFFFFFFFF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
            }
        }
    }
    if (mEndTime > 300.0f) {
        float rate = MIN(MAX((mEndTime - 300.0f) / 90.0f, 0.0f), 1.0f);
        unsigned int alpha = (unsigned int)(rate * 255.0f) << 24;
        atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_DEBUG;
        atn::DrawHelper::instance_->DrawD2Rect(0.0f, 0.0f, -3.0f, (float)atn::GraphicsDevice::instance_->GetWidth(),
                                               (float)atn::GraphicsDevice::instance_->GetHeight(), alpha);
        atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    }
}

bool NewStaffRoll::IsEndReached() const {
    if (mLines.size() == 0) {
        return true;
    }
    const Line& last = mLines[mLines.size() - 1];
    if (last.mKind == Line::KIND_END && mScrollPos >= last.mPos) {
        return true;
    }
    return false;
}
