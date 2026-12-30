#include "atn/D2A_Task.h"

#include "MemoryTag.h"
#include "atn/D2A_Manager.h"
#include "atn/D2A_Message.h"
#include "atn/D2A_Texture.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "tns/widescreen.hpp"

namespace atn {

D2A_Task* D2A_Task::SetTask(Task* parent, const char* name, int noWait) {
    if (parent != 0) {
        return new (MEMORY_TAG_8, "", "", 0) D2A_Task(parent, name, noWait);
    }
    return 0;
}

D2A_Task::D2A_Task(Task* parent, const char* name, int noWait)
    : Task(parent),
      mState(STATE_FILE),
      mNoWait(noWait),
      mVisible(1),
      mPlaying(1),
      mLoop(1),
      mLoaded(0),
      mRequested(0),
      mTimer(0.0f),
      mTimerStep(1.0f),
      mLayer(RenderManager::LAYER_2D_OBJECT),
      mCoversWindow(false) {
    std::string path = name;
    FileChangeExtension(path, "d2b");
    mRequested = 1;
    mHandle.LoadRequest(path.c_str());
}

D2A_Task::~D2A_Task() {
}

bool D2A_Task::Query() {
    switch (mState) {
    case STATE_START:
        mState = STATE_FILE;
        break;
    case STATE_FILE:
        if (mHandle.IsLoading() != 0) {
            break;
        }
        if (D2A_Manager::instance_->mTexts.IsLoading() != 0) {
            break;
        }
        if (mHandle.GetBuffer() != 0) {
            mLoaded = 1;
            ReadLayout(mHandle.GetBuffer(), mHandle.GetSize(), &mData, &D2A_Manager::instance_->mTexts, 1);
            mData.CalcLastFrame();
            mHandle.Release();
            if (mNoWait != 0) {
                mState = STATE_READY;
            } else {
                mState = STATE_PARTS;
            }
        } else {
            mState = STATE_ERROR;
            return true;
        }
        break;
    case STATE_PARTS:
        if (mData.IsLoading() != 0) {
            break;
        }
        mState = STATE_READY;
        return true;
    case STATE_READY:
        return true;
    default:
        break;
    }
    return false;
}

void D2A_Task::Execute() {
    if (mVisible == 0) {
        return;
    }
    if (mLoaded == 0) {
        return;
    }
    if (mPlaying == 0) {
        return;
    }
    float maxValue = mData.mLastFrame;
    mTimer = mTimer + mTimerStep;
    if (mTimer >= maxValue) {
        if (mLoop != 0) {
            mTimer = mTimer - maxValue;
        } else {
            mTimer = maxValue;
        }
    }
    if (mTimer < 0.0f) {
        if (mLoop != 0) {
            mTimer = mTimer + mData.mLastFrame;
        } else {
            mTimer = 0.0f;
        }
    }
}

void D2A_Task::AdvanceTimer() {
    if (mLoaded == 0) {
        return;
    }
    if (mPlaying == 0) {
        return;
    }
    float maxValue = mData.mLastFrame;
    mTimer = mTimer + mTimerStep;
    if (mTimer >= maxValue) {
        if (mLoop != 0) {
            mTimer = mTimer - maxValue;
        } else {
            mTimer = maxValue;
        }
    }
    if (mTimer < 0.0f) {
        if (mLoop != 0) {
            mTimer = mTimer + mData.mLastFrame;
        } else {
            mTimer = 0.0f;
        }
    }
}

void D2A_Task::Draw() {
    if (mVisible == 0) {
        return;
    }
    int saved = DrawHelper::instance_->mLayer;
    DrawHelper::instance_->mLayer = mLayer;
    if (mLoaded != 0) {
        if (D2A_Manager::instance_ != 0) {
            D2A_Manager::instance_->mDrawTask = this;
        }
        UpdateParts();
        if (mCoversWindow && tns::widescreen::isExtended()) {
            const tns::config::ViewExtent extent = tns::config::getViewExtent();
            const Vector3 center(0.5f * GraphicsDevice::instance_->GetWidth(),
                                 0.5f * GraphicsDevice::instance_->GetHeight(), 0.0f);
            const Matrix3x4 matrix = DrawHelper::instance_->mMatrix;
            DrawHelper::instance_->mMatrix =
                matrix * (TransMatrix(center) * (ScaleMatrix(extent.x, extent.y, 1.0f) * TransMatrix(center * -1.0f)));
            mData.Draw();
            DrawHelper::instance_->mMatrix = matrix;
        } else {
            DrawParts();
        }
        if (D2A_Manager::instance_ != 0) {
            D2A_Manager::instance_->mDrawTask = 0;
        }
    }
    DrawHelper::instance_->mLayer = saved;
}

void D2A_Task::UpdateParts() {
    if (mLoaded != 0) {
        mData.mFrame = mTimer;
        mData.mVars.Update(mTimer);
        mData.Update();
    }
}

void D2A_Task::DrawParts() {
    using tns::hud::HudAnchor;
    const float scale = mHudAnchor.mType == HudAnchor::EDGE ? 1.0f : MIN(tns::hud::getScale(), mHudAnchor.mMaxScale);
    tns::hud::Offset offset = {0.0f, 0.0f};
    if (mHudAnchor.mType == HudAnchor::FIXED || mHudAnchor.mType == HudAnchor::EDGE) {
        offset = tns::hud::getEdgeOffset(mHudAnchor.mX, mHudAnchor.mY);
    }
    if (mHudAnchor.mType == HudAnchor::NONE || (scale == 1.0f && offset.x == 0.0f && offset.y == 0.0f)) {
        mData.Draw();
        return;
    }
    Vector3 anchor(mHudAnchor.mX, mHudAnchor.mY, 0.0f);
    if (mHudAnchor.mType == HudAnchor::VARIABLE) {
        const d2a::VarPos* position =
            mHudAnchor.mVariable != 0 ? mData.mVars.GetVariablePos(mHudAnchor.mVariable) : 0;
        if (position == 0) {
            mData.Draw();
            return;
        }
        anchor.Set(position->mValues[0], position->mValues[1], 0.0f);
    }
    const Matrix3x4 matrix = DrawHelper::instance_->mMatrix;
    const Matrix3x4 textMatrix = DrawHelper::instance_->mTextMatrix;
    const Vector3 place(anchor.x + offset.x, anchor.y + offset.y, 0.0f);
    const Matrix3x4 change = TransMatrix(place) * (ScaleMatrix(scale, scale, 1.0f) * TransMatrix(anchor * -1.0f));
    DrawHelper::instance_->mMatrix = matrix * change;
    DrawHelper::instance_->mTextMatrix = textMatrix * change;
    mData.Draw();
    DrawHelper::instance_->mMatrix = matrix;
    DrawHelper::instance_->mTextMatrix = textMatrix;
}

void D2A_Task::DrawLayout(int asDrawTask) {
    if (mLoaded == 0) {
        return;
    }
    if (D2A_Manager::instance_ != 0 && asDrawTask != 0) {
        D2A_Manager::instance_->mDrawTask = this;
    }
    UpdateParts();
    DrawParts();
    if (D2A_Manager::instance_ != 0 && asDrawTask != 0) {
        D2A_Manager::instance_->mDrawTask = 0;
    }
}

void D2A_Task::SetVRect(const char* name, D2ARect& rect) {
    mData.mVars.SetVariablePos(name, rect.mX, 0);
    mData.mVars.SetVariablePos(name, rect.mY, 1);
    mData.mVars.SetVariablePos(name, rect.mWidth, 2);
    mData.mVars.SetVariablePos(name, rect.mHeight, 3);
    mData.mVars.SetVariablePos(name, rect.mZ, 4);
}

void D2A_Task::SetVariablePosRect(const char* name, D2ARect& rect) {
    mData.mVars.SetVariablePos(name, rect.mX, 0);
    mData.mVars.SetVariablePos(name, rect.mY, 1);
    mData.mVars.SetVariablePos(name, rect.mZ, 4);
}

void D2A_Task::SetVariableUv(const char* name, Vector4 uv) {
    mData.mVars.SetVariableUv(name, uv.x, 0);
    mData.mVars.SetVariableUv(name, uv.y, 1);
    mData.mVars.SetVariableUv(name, uv.z, 2);
    mData.mVars.SetVariableUv(name, uv.w, 3);
}

void D2A_Task::SetVColor(const char* name, unsigned int argb) {
    mData.mVars.SetVariableColor(name, argb >> 24, 0);
    SetVColorRGB(name, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
}

void D2A_Task::SetVColorRGB(const char* name, float r, float g, float b) {
    mData.mVars.SetVariableColor(name, r, 1);
    mData.mVars.SetVariableColor(name, g, 2);
    mData.mVars.SetVariableColor(name, b, 3);
}

void D2A_Task::SetVColorRGB(const char* name, Color color) {
    mData.mVars.SetVariableColor(name, 255.0f * color.r, 1);
    mData.mVars.SetVariableColor(name, 255.0f * color.g, 2);
    mData.mVars.SetVariableColor(name, 255.0f * color.b, 3);
}

void D2A_Task::SetVString(const char* name, const char* text) {
    std::wstring wide;
    Font::instance_->ConvertUnicode(wide, text);
    mData.mVars.SetVariableString(name, wide.c_str());
}

void D2A_Task::SetVInt(const char* name, int value, int width) {
    wchar_t format[32];
    wchar_t text[256];
    if (width > 0) {
        swprintf(format, L"%%%dd\0", width);
    } else if (width < 0) {
        swprintf(format, L"%%0%dd\0", -width);
    } else {
        swprintf(format, L"%%d\0");
    }
    swprintf(text, format, value);
    mData.mVars.SetVariableString(name, text);
}

// Removed by the linker. Reconstructed from the format at the end of the wide texts (0x80782C68);
// the name and body are not proven.
void D2A_Task::SetVariableNumber(const char* name, float value) {
    wchar_t text[256];
    swprintf(text, L"%f\0", value);
    mData.mVars.SetVariableString(name, text);
}

void D2A_Task::SetTexture(const char* name, const char* texture) {
    D2A_Texture* part = static_cast<D2A_Texture*>(mData.GetPart(crc32(name)));
    if (part != 0) {
        part->LoadTexture(texture, 1);
    }
}

void D2A_Task::SetLineSpace(const char* name, float value) {
    D2A_Message* part = static_cast<D2A_Message*>(mData.GetPart(crc32(name)));
    if (part != 0) {
        part->mLineSpace = value;
    }
}

void D2A_Task::SetMaskTexture(const char* name, const char* texture) {
    D2A_Texture* part = static_cast<D2A_Texture*>(mData.GetPart(crc32(name)));
    if (part != 0) {
        part->LoadMask(texture, 1);
    }
}

D2ARect D2A_Task::GetRect(unsigned int crc) {
    D2ARect rect;
    D2A_Common* part = mData.GetPart(crc);
    if (part != 0) {
        Color color;
        D2AParam param;
        D2AOutTransform transform;
        part->CalcPlacement(&rect, &color, &param, &transform);
    }
    return rect;
}

Color D2A_Task::GetColor(unsigned int crc) {
    D2ARect rect;
    Color color;
    D2A_Common* part = mData.GetPart(crc);
    if (part != 0) {
        D2AParam param;
        D2AOutTransform transform;
        part->CalcPlacement(&rect, &color, &param, &transform);
    }
    return color;
}

void D2A_Task::GetPlacement(unsigned int crc, D2ARect* rect, Color* color, D2AParam* param,
                            D2AOutTransform* transform) {
    D2A_Common* part = mData.GetPart(crc);
    if (part != 0) {
        part->CalcPlacement(rect, color, param, transform);
    }
}

}  // namespace atn
