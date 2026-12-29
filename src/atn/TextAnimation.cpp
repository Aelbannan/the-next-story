#include "atn/TextAnimation.h"

#include <math.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleArray.h"
#include "atn/StringUtil.h"

namespace atn {

// Weak at 0x800DAD48, name descriptive: the same body as floorf, but another function.
inline float Floor(float value) {
    return (float)floor(value);
}

TextAnimation* TextAnimation::instance_;

TextAnimation::TextAnimation(Task* parent)
    : Task(parent), mFadeMax(-1), mFade(-1), mCharTime(5.0f), mIntervalRate(0.2f) {
    mEffects[0] = EffectFade;
    mEffects[1] = EffectFromLeft;
    mEffects[2] = EffectFromRight;
    mEffects[3] = EffectFromBelow;
}

TextAnimation* TextAnimation::SetTask(Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) TextAnimation(parent);
    }
    return instance_;
}

void TextAnimation::Update() {
    float step = RenderConfig::instance_->GetFrameStep();
    for (int i = 0; i < (int)mTexts.size(); i++) {
        int length = mTexts[i].mText.length();
        if (length <= 0) {
            // BUG: an empty text also stops all texts behind it.
            break;
        }
        for (int j = 0; j < mCurrent[i] + 1; j++) {
            if (mTimers[i][j] < mDuration[i]) {
                mTimers[i][j] += step;
            } else {
                mTimers[i][j] = mDuration[i];
            }
        }
        if (mTimers[i][mCurrent[i]] >= mInterval[i]) {
            mCurrent[i]++;
            if (mCurrent[i] >= length) {
                mCurrent[i] = length - 1;
            }
        }
        if (mTexts[i].mTimer < mTexts[i].mTimerMax) {
            mTexts[i].mTimer += step;
        } else {
            mTexts[i].mTimer = mTexts[i].mTimerMax;
        }
        if (mWait[i] > 0) {
            mWait[i]--;
            if (mWait[i] <= 0) {
                mTexts[i].mTimer = 0.0f;
                mCurrent[i] = 0;
                std::vector<float> timers;
                for (int j = 0; j < (int)mTimers[i].size(); j++) {
                    mTimers[i][j] = 0.0f;
                }
                mWait[i] = 0;
            }
        }
    }
    if (mFade == 0) {
        mTexts.clear();
        mCurrent.clear();
        mTimers.clear();
        mInterval.clear();
        mDuration.clear();
        mWait.clear();
    }
    if (mFade >= 0) {
        mFade--;
    }
}

TextAnimation::Param TextAnimation::EffectFade(float rate) {
    Param param;
    param.mAlpha = rate;
    return param;
}

TextAnimation::Param TextAnimation::EffectFromLeft(float rate) {
    Param param;
    param.mOffset.x = -10.0f * (1.0f - rate);
    param.mAlpha = rate;
    return param;
}

TextAnimation::Param TextAnimation::EffectFromRight(float rate) {
    Param param;
    param.mOffset.x = 10.0f * (1.0f - rate);
    param.mAlpha = rate;
    return param;
}

TextAnimation::Param TextAnimation::EffectFromBelow(float rate) {
    Param param;
    param.mOffset.y = 10.0f * (1.0f - rate);
    param.mAlpha = rate;
    return param;
}

void TextAnimation::DrawText(const Text& text, int count, int index) const {
    float outline;
    float bold = 0.0f;
    if (text.mFlags & FLAG_BOLD) {
        outline = 1.2f;
        bold = 0.1f;
    } else {
        outline = 1.0f;
    }
    int length = text.mText.length();
    if (length == 0) {
        return;
    }

    SimpleArray<Param> params;
    SimpleArray<float> alphas;
    params.Create(count, MEMORY_TAG_0);
    alphas.Create(count, MEMORY_TAG_0);
    if (text.mEffect < NUM_EFFECTS && mEffects[text.mEffect] != 0) {
        for (int i = 0; i < count; i++) {
            float rate;
            if (mTimers[index][i] <= 0.0f) {
                rate = 0.0f;
            } else {
                rate = mTimers[index][i] / mDuration[index];
                rate = rate <= 1.0f ? rate : 1.0f;
            }
            params[i] = mEffects[text.mEffect](rate);
            alphas[i] = params[i].mAlpha;
            if (mFade >= 0) {
                alphas[i] *= (float)mFade / (float)mFadeMax;
            }
        }
    }

    // A line break can be written as \n.
    wchar_t buffer[0x100];
    wcscpy(buffer, text.mText.c_str());
    for (int i = 0; i < length - 1; i++) {
        if (buffer[i] == L'\\' && buffer[i + 1] == L'n') {
            buffer[i] = buffer[i + 1] = L'\n';
        }
    }

    int lineNo = 0;
    wchar_t* next;
    wchar_t* token = wcstok(buffer, L"\n", &next);
    float startX = text.mPosition.x;
    while (token != 0) {
        float charSpace = 0.0f;
        std::wstring line(token);
        float width = Font::instance_->GetFontSizeUnicode(text.mSize, line.c_str(), true, 1, 0.0f);
        switch (text.mAlign) {
        case ALIGN_CENTER:
            startX = text.mPosition.x - 0.5f * width;
            break;
        case ALIGN_RIGHT:
            startX = text.mPosition.x - width;
            break;
        }
        // Never read. The game has no instruction of it, only the stack slot of its conversion (0x800D9D9C).
        float lineY = text.mSize * lineNo;
        float space = charSpace * (count - 1);
        std::wstring drawn(L"");
        // BUG: count belongs to the whole text, so a line also draws the characters of the lines behind it.
        for (int i = 0; i < count; i++) {
            Color color(text.mColor);
            color.a = alphas[i];
            int shadowAlpha = 255.0f * alphas[i];
            float offsetX = params[i].mOffset.x;
            float y = params[i].mOffset.y;
            std::wstring character(L"");
            character = token[i];
            float x;
            switch (text.mAlign) {
            case ALIGN_CENTER:
                x = startX -
                    0.5f * (space + Font::instance_->GetFontSizeUnicode(text.mSize, character.c_str(), true, 1, 0.0f)) +
                    offsetX;
                break;
            case ALIGN_LEFT:
                x = startX + offsetX;
                break;
            case ALIGN_RIGHT:
                x = startX - (text.mSize + space) + offsetX;
                break;
            }
            x += Font::instance_->GetFontSizeUnicode(text.mSize, drawn.c_str(), true, 1, 0.0f);
            x += charSpace * i;
            y += text.mSize * lineNo + text.mPosition.y;
            drawn.append(character);

            if (text.mFlags & FLAG_OUTLINE) {
                DrawHelper::instance_->DrawFontU(x - outline, y - outline, -1.0f, text.mSize, text.mSize,
                                                 character.c_str(), shadowAlpha << 24, true, 1, 0.0f, false, 0, 0.0f,
                                                 0.0f, 0xFF000000);
                DrawHelper::instance_->DrawFontU(x - outline, y + outline, -1.0f, text.mSize, text.mSize,
                                                 character.c_str(), shadowAlpha << 24, true, 1, 0.0f, false, 0, 0.0f,
                                                 0.0f, 0xFF000000);
                DrawHelper::instance_->DrawFontU(x + outline, y + outline, -1.0f, text.mSize, text.mSize,
                                                 character.c_str(), shadowAlpha << 24, true, 1, 0.0f, false, 0, 0.0f,
                                                 0.0f, 0xFF000000);
                DrawHelper::instance_->DrawFontU(x + outline, y - outline, -1.0f, text.mSize, text.mSize,
                                                 character.c_str(), shadowAlpha << 24, true, 1, 0.0f, false, 0, 0.0f,
                                                 0.0f, 0xFF000000);
            } else if (text.mFlags & FLAG_SHADOW) {
                DrawHelper::instance_->DrawFontU(x + outline, y + outline, -1.0f, text.mSize, text.mSize,
                                                 character.c_str(), shadowAlpha << 24, true, 1, 0.0f, false, 0, 0.0f,
                                                 0.0f, 0xFF000000);
            }

            if (text.mFlags & FLAG_BOLD) {
                DrawHelper::instance_->DrawFontU(x - bold, y - bold, -1.0f, text.mSize, text.mSize, character.c_str(),
                                                 color.ToArgb(), true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                DrawHelper::instance_->DrawFontU(x - bold, y + bold, -1.0f, text.mSize, text.mSize, character.c_str(),
                                                 color.ToArgb(), true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                DrawHelper::instance_->DrawFontU(x + bold, y + bold, -1.0f, text.mSize, text.mSize, character.c_str(),
                                                 color.ToArgb(), true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                DrawHelper::instance_->DrawFontU(x + bold, y - bold, -1.0f, text.mSize, text.mSize, character.c_str(),
                                                 color.ToArgb(), true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            } else {
                DrawHelper::instance_->DrawFontU(x, y, -1.0f, text.mSize, text.mSize, character.c_str(),
                                                 color.ToArgb(), true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            }
        }
        lineNo++;
        token = wcstok(0, L"\n", &next);
    }
}

void TextAnimation::Draw() {
    for (int i = 0; i < (int)mTexts.size(); i++) {
        if (mWait[i] == 0) {
            DrawText(mTexts[i], mCurrent[i] + 1, i);
        }
    }
}

void TextAnimation::FadeOut(int frame) {
    if (frame == 0) {
        mTexts.clear();
        mCurrent.clear();
        mTimers.clear();
        mInterval.clear();
        mDuration.clear();
        mWait.clear();
        mFade = -1;
    } else {
        mFade = frame;
        mFadeMax = frame;
    }
}

void TextAnimation::AddText(const Text& text) {
    int wait = 0;
    if (text.mWait != 0) {
        for (int i = 0; i < (int)mTexts.size(); i++) {
            if (text.mId == mTexts[i].mId) {
                wait += ((int)mTexts[i].mText.length() - 1) * (int)mInterval[i] + (int)mDuration[i];
            }
        }
    }
    mWait.push_back(wait);
    mTexts.push_back(text);
    mTexts.back().ResetTimer();
    mCurrent.push_back(0);

    std::vector<float> timers;
    for (int i = 0; i < (int)text.mText.length(); i++) {
        timers.push_back(0.0f);
    }
    mTimers.push_back(timers);

    float speed = text.mSpeed;
    if (speed <= 0.0f) {
        speed = 0.1f;
    }
    float duration = mCharTime / speed;
    mInterval.push_back(Floor(mCharTime * mIntervalRate / speed));
    mDuration.push_back(Floor(duration));
}

void TextAnimation::ShowAll() {
    for (int i = 0; i < (int)mTexts.size(); i++) {
        mCurrent[i] = mTexts[i].mText.length() - 1;
        mWait[i] = 0;
        for (int j = 0; j < mCurrent[i] + 1; j++) {
            mTimers[i][j] = mDuration[i];
        }
    }
}

bool TextAnimation::IsShownAll() {
    if (mTexts.size() == 0) {
        return false;
    }
    for (int i = 0; i < (int)mTexts.size(); i++) {
        int last = mTexts[i].mText.length() - 1;
        if (mTimers[i][last] != mDuration[i]) {
            return false;
        }
    }
    return true;
}

TextAnimation::~TextAnimation() { instance_ = 0; }

bool TextAnimation::Query() { return true; }

void TextAnimation::Execute() {}

}  // namespace atn
