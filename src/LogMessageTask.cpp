#include "LogMessageTask.h"

#include <math.h>
#include "Config.h"
#include "GameMessage.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/SE.h"
#include "std/basic_string.h"

LogMessageTask* LogMessageTask::instance_ = 0;

static const atn::Color sTextColor(0xFFCCCCCC);  // 0x807C8A68, name descriptive: normal color
static const atn::Color sNewColor(0xFFFFCC33);  // 0x807C8A78, name descriptive: color of a new message
static const atn::Color sBlinkColor(0xFFFF0000);  // 0x807C8A88, name descriptive: color that the text blinks with

static const char* const sMessageSe = "SE_UICOM_012";  // 0x80886F10, name descriptive: sound of a blinking message

LogMessageTask* LogMessageTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) LogMessageTask(parent);
    }
    return instance_;
}

LogMessageTask::LogMessageTask(atn::Task* parent) : atn::Task(parent), mAlpha(0.0f), mFrame(300) {}

LogMessageTask::~LogMessageTask() {
    instance_ = 0;
}

bool LogMessageTask::Query() {
    return true;
}

void LogMessageTask::Execute() {
    for (LogMessage* it = mMessages.begin(); it != mMessages.end();) {
        it->mFrame++;
        if (Config::instance_->mLogMessageMode == Config::LOG_MESSAGE_TIMED && it->mFrame > 150) {
            mMessages.erase(it);
        } else {
            it++;
        }
    }

    mFrame++;
    if (mFrame > 300) {
        if (mAlpha > 0.0f) {
            mAlpha = (mAlpha - 0.1f > 0.0f) ? (mAlpha - 0.1f) : 0.0f;
            if (mAlpha <= 0.0f) {
                mMessages.clear();
            }
        }
    } else {
        if (mAlpha < 1.0f) {
            mAlpha = (mAlpha + 0.1f < 1.0f) ? (mAlpha + 0.1f) : 1.0f;
        }
    }
}

void LogMessageTask::Draw() {
    if (GameTask::instance_ == 0 || GameTask::instance_->GetState() != GameTask::STATE_PLAY) {
        return;
    }
    if (mAlpha <= 0.0f) {
        return;
    }

    if (Config::instance_->mLogMessageMode == Config::LOG_MESSAGE_LIST) {
        unsigned int maxLine = 8;
        for (unsigned int i = 0; i < maxLine; i++) {
            if (i >= mMessages.size()) {
                break;
            }
            const LogMessage& msg = mMessages[mMessages.size() - 1 - i];
            int time = msg.mFrame;
            float x = 380.0f;
            if (time < 10) {
                x += 640.0f * ((float)(10 - time) / 10.0f);
            }
            float rate = (float)(6 - mFrame) / 6.0f > 0.0f ? (float)(6 - mFrame) / 6.0f : 0.0f;
            // A const variable: the game places 30.0f before 14.0f. The name is descriptive.
            const float lineHeight = 14.0f;
            float y = 30.0f + lineHeight * (float)(maxLine - i) + lineHeight * rate;
            atn::Color color(0xFFCCCCCC);

            if ((msg.mFlags & LogMessage::FLAG_BLINK) != LogMessage::FLAG_BLINK) {
                if (10 <= time && time < 40) {
                    int frame = time - 10;
                    if (frame < 5) {
                        color = atn::Lerp(sTextColor, sNewColor, (float)frame / 5.0f);
                    } else if (5 <= frame && frame < 30) {
                        color = atn::Lerp(sNewColor, sTextColor, (float)(frame - 5) / 25.0f);
                    }
                }
            } else {
                if (10 <= time && time < 41) {
                    int frame = time - 10;
                    if (frame < 2) {
                        color = atn::Lerp(sTextColor, sBlinkColor, (float)frame / 2.0f);
                    } else if (2 <= frame && frame < 4) {
                        color = atn::Lerp(sBlinkColor, sTextColor, (float)(frame - 2) / 2.0f);
                    } else if (4 <= frame && frame < 6) {
                        color = atn::Lerp(sTextColor, sBlinkColor, (float)(frame - 4) / 2.0f);
                    } else if (6 <= frame && frame < 31) {
                        color = atn::Lerp(sBlinkColor, sTextColor, (float)(frame - 6) / 25.0f);
                    }
                    if (frame == 2) {
                        atn::SE::Play(sMessageSe, 0.7f, 0, -1);
                    }
                }
            }

            color.a = mAlpha * sinf(0.5f * ((float)M_PI * ((float)(maxLine - i) / (float)maxLine)));
            atn::DrawHelper::instance_->DrawFontU(
                x + 1.0f, y + 1.0f, 200.0f, 12.0f, 14.0f, msg.mText.c_str(),
                color.ToArgb() & 0xFF000000, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(
                x, y, 200.0f, 12.0f, 14.0f, msg.mText.c_str(),
                color.ToArgb(), true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        }
    } else if (Config::instance_->mLogMessageMode == Config::LOG_MESSAGE_TIMED) {
        for (unsigned int i = 0; i < mMessages.size(); i++) {
            const LogMessage& msg = mMessages[i];
            float x = 400.0f;
            float y = 85.0f + 14.0f * (float)i;
            atn::DrawHelper::instance_->DrawFontU(
                x, y, 200.0f, 12.0f, 14.0f, msg.mText.c_str(),
                (msg.mColor & 0xFF000000) | 0x00CCCCCC, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        }
    }
}

void LogMessageTask::AddMessage(const wchar_t* text, int color, unsigned int flags, int level) {
    if (Config::instance_->mLogMessageMode <= Config::LOG_MESSAGE_OFF) {
        return;
    }
    if (level < Config::instance_->mLogMessageLimitLevel) {
        return;
    }
    if (text == 0) {
        return;
    }

    if ((flags & LogMessage::FLAG_NO_REPEAT) == LogMessage::FLAG_NO_REPEAT && mAlpha > 0.25f) {
        bool isSame = !mMessages.empty() && mMessages.back().IsSameText(text);
        if (isSame) {
            return;
        }
    }

    if (mMessages.full()) {
        mMessages.erase(mMessages.begin());
    }

    std::wstring str(text);
    ReplaceTextValues(str);
    LogMessage msg;
    msg.mText = str.c_str();
    msg.mColor = color;
    msg.mFlags = flags;
    mMessages.push_back(msg);
    mFrame = 0;
}
