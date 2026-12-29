#include "atn/MindowsCommon.h"
#include "atn/MindowsInt.h"
#include "atn/MindowsUInt.h"
#include "atn/MindowsFloat.h"
#include "atn/MindowsBool.h"
#include "atn/MindowsFlag.h"
#include "atn/MindowsRadian.h"
#include "atn/MindowsFolder.h"
#include "atn/Mindows.h"
#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/SequenceControl.h"
#include "atn/StringUtil.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"
#include "MemoryTag.h"
#include <stdio.h>
#include <string.h>

#define MINDOWS_KEY(code) atn::Keyboard::Order()->Repeat(atn::Keyboard::PORT_0, code)

void InputNumber(char* buf);  // 0x8008510C, name descriptive

#define MINDOWS_APPEND_CHAR(buf, c, code2)                                                     \
    do {                                                                                       \
        if (MINDOWS_KEY(c) || MINDOWS_KEY(code2)) {                                              \
            if (strlen(buf) < 62) {                                                            \
                char* p = buf + strlen(buf);                                                   \
                *p = c;                                                                        \
                p[1] = 0;                                                                      \
            }                                                                                  \
        }                                                                                      \
    } while (0)

#define MINDOWS_BACKSPACE(buf)                                                                 \
    do {                                                                                       \
        if (MINDOWS_KEY(0xF1AE) || MINDOWS_KEY(0xF1C8)) {                      \
            if (strlen(buf)) {                                                                 \
                char* end = buf + strlen(buf) - 1;                                             \
                *end = 0;                                                                      \
            }                                                                                  \
        }                                                                                      \
    } while (0)

#define MINDOWS_APPEND_UINT(c, code2, out)                                                     \
    do {                                                                                       \
        if (MINDOWS_KEY(c) || MINDOWS_KEY(code2)) {                                              \
            int len = (int)strlen(mText);                                                      \
            mText[len] = out;                                                                  \
            mText[len + 1] = 0;                                                                \
        }                                                                                      \
    } while (0)

namespace atn {

Mindows* Mindows::instance_;

MindowsCommon::~MindowsCommon() {}

void MindowsInt::ClearText() {
    mText[0] = 0;
}

void MindowsInt::CommitText() {
    if (strlen(mText) != 0) {
        *mValue = atn::atoi(mText);
    }
    if (*mValue < mMin) {
        *mValue = mMin;
    } else if (*mValue > mMax) {
        *mValue = mMax;
    }
    if (mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsInt::Activate() {
    InputNumber(mText);
    if (mNotifyFlag != 0 && mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

}  // namespace atn

void InputNumber(char* buf) {
    MINDOWS_APPEND_CHAR(buf, '0', 0xF130);
    MINDOWS_APPEND_CHAR(buf, '1', 0xF131);
    MINDOWS_APPEND_CHAR(buf, '2', 0xF132);
    MINDOWS_APPEND_CHAR(buf, '3', 0xF133);
    MINDOWS_APPEND_CHAR(buf, '4', 0xF134);
    MINDOWS_APPEND_CHAR(buf, '5', 0xF135);
    MINDOWS_APPEND_CHAR(buf, '6', 0xF136);
    MINDOWS_APPEND_CHAR(buf, '7', 0xF137);
    MINDOWS_APPEND_CHAR(buf, '8', 0xF138);
    MINDOWS_APPEND_CHAR(buf, '9', 0xF139);
    MINDOWS_APPEND_CHAR(buf, '.', 0xF12E);
    MINDOWS_APPEND_CHAR(buf, '-', 0xF12D);
    MINDOWS_BACKSPACE(buf);
}

namespace atn {

void MindowsInt::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = param->mEditFlag != 0 ? 0xFF808000 : 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f,
                                                 GetName(), -1, 0, 0, 0.0f, 0);
            if (param->mSelected == *rowCounter && param->mEditFlag != 0) {
                size_t length = strlen(mText);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, mText, -1, 0, 0, 0.0f, 0);
            } else {
                char buf[32];
                sprintf(buf, "%d", *mValue);
                size_t length = strlen(buf);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, buf, -1, 0, 0, 0.0f, 0);
            }
        }
        (*rowCounter)++;
    }
}

void MindowsUInt::ClearText() {
    mText[0] = 0;
}

void MindowsUInt::CommitText() {
    if (strlen(mText) != 0) {
        sscanf(mText, "%x", mValue);
    }
    if (*mValue < mMin) {
        *mValue = mMin;
    } else if (*mValue > mMax) {
        *mValue = mMax;
    }
    if (mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsUInt::Activate() {
    MINDOWS_APPEND_UINT('0', 0xF130, '0');
    MINDOWS_APPEND_UINT('1', 0xF131, '1');
    MINDOWS_APPEND_UINT('2', 0xF132, '2');
    MINDOWS_APPEND_UINT('3', 0xF133, '3');
    MINDOWS_APPEND_UINT('4', 0xF134, '4');
    MINDOWS_APPEND_UINT('5', 0xF135, '5');
    MINDOWS_APPEND_UINT('6', 0xF136, '6');
    MINDOWS_APPEND_UINT('7', 0xF137, '7');
    MINDOWS_APPEND_UINT('8', 0xF138, '8');
    MINDOWS_APPEND_UINT('9', 0xF139, '9');
    MINDOWS_APPEND_UINT('A', 'a', 'a');
    MINDOWS_APPEND_UINT('B', 'b', 'b');
    MINDOWS_APPEND_UINT('C', 'c', 'c');
    MINDOWS_APPEND_UINT('D', 'd', 'd');
    MINDOWS_APPEND_UINT('E', 'e', 'e');
    MINDOWS_APPEND_UINT('F', 'f', 'f');
    if (MINDOWS_KEY(0xF1AE) || MINDOWS_KEY(0xF1C8)) {
        // BUG: without a text this writes in front of mText; MINDOWS_BACKSPACE tests the length.
        char* end = mText + strlen(mText) - 1;
        *end = 0;
    }
    if (mNotifyFlag != 0 && mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsUInt::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = param->mEditFlag != 0 ? 0xFF808000 : 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f,
                                                 GetName(), -1, 0, 0, 0.0f, 0);
            if (param->mSelected == *rowCounter && param->mEditFlag != 0) {
                size_t length = strlen(mText);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, mText, -1, 0, 0, 0.0f, 0);
            } else {
                char buf[32];
                sprintf(buf, "%08x", *mValue);
                size_t length = strlen(buf);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, buf, -1, 0, 0, 0.0f, 0);
            }
        }
        (*rowCounter)++;
    }
}

void MindowsFloat::ClearText() {
    mText[0] = 0;
}

void MindowsFloat::CommitText() {
    if (strlen(mText) != 0) {
        *mValue = atn::atof(mText);
    }
    if (*mValue < mMin) {
        *mValue = mMin;
    } else if (*mValue > mMax) {
        *mValue = mMax;
    }
    if (mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsFloat::Activate() {
    InputNumber(mText);
    if (mNotifyFlag != 0 && mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsFloat::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = param->mEditFlag != 0 ? 0xFF808000 : 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f,
                                                 GetName(), -1, 0, 0, 0.0f, 0);
            if (param->mSelected == *rowCounter && param->mEditFlag != 0) {
                size_t length = strlen(mText);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, mText, -1, 0, 0, 0.0f, 0);
            } else {
                char buf[32];
                sprintf(buf, "%.4f", *mValue);
                size_t length = strlen(buf);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, buf, -1, 0, 0, 0.0f, 0);
            }
        }
        (*rowCounter)++;
    }
}

void MindowsRadian::ClearText() {
    mText[0] = 0;
}

void MindowsRadian::CommitText() {
    if (strlen(mText) != 0) {
        *mValue = atn::atof(mText) * 0.017453292f;
    }
    if (*mValue < mMin) {
        *mValue = mMin;
    } else if (*mValue > mMax) {
        *mValue = mMax;
    }
    if (mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsRadian::Activate() {
    InputNumber(mText);
    if (mNotifyFlag != 0 && mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsRadian::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = param->mEditFlag != 0 ? 0xFF808000 : 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f,
                                                 GetName(), -1, 0, 0, 0.0f, 0);
            if (param->mSelected == *rowCounter && param->mEditFlag != 0) {
                size_t length = strlen(mText);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, mText, -1, 0, 0, 0.0f, 0);
            } else {
                char buf[32];
                sprintf(buf, "%.4f", RadToDeg(*mValue));
                size_t length = strlen(buf);
                float x = param->mX + param->mWidth - 8.0f * length;
                atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, buf, -1, 0, 0, 0.0f, 0);
            }
        }
        (*rowCounter)++;
    }
}

void MindowsBool::Activate() {
    *mValue = !*mValue;
    if (mNotifyFlag != 0 && mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsBool::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f,
                                                 GetName(), -1, 0, 0, 0.0f, 0);
            char buf[32];
            sprintf(buf, "%s", *mValue != 0 ? "TRUE" : "FALSE");
            size_t length = strlen(buf);
            float x = param->mX + param->mWidth - 8.0f * length;
            atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, buf, -1, 0, 0, 0.0f, 0);
        }
        (*rowCounter)++;
    }
}

void MindowsFlag::Activate() {
    if ((*mValue & mMask) == mMask) {
        *mValue &= ~mMask;
    } else {
        *mValue |= mMask;
    }
    if (mNotifyFlag != 0 && mCallback != 0) {
        mCallback(mListener, &mValue);
    }
}

void MindowsFlag::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f,
                                                 GetName(), -1, 0, 0, 0.0f, 0);
            char buf[32];
            sprintf(buf, "%s", (*mValue & mMask) == mMask ? "TRUE" : "FALSE");
            size_t length = strlen(buf);
            float x = param->mX + param->mWidth - 8.0f * length;
            atn::DrawHelper::instance_->DrawFont(x, y, -1000000.0f, 16.0f, 16.0f, buf, -1, 0, 0, 0.0f, 0);
        }
        (*rowCounter)++;
    }
}

MindowsFolder::~MindowsFolder() {
    MindowsCommon* child = mFirstChild;
    while (child != 0) {
        MindowsCommon* next = child->mNext;
        delete child;
        child = next;
    }
}

void MindowsFolder::Activate() {
    mOpen = !mOpen;
}

void MindowsFolder::Draw(const MindowsDrawParam* param, int indent, int* rowCounter) {
    if (*rowCounter < param->mLastRow) {
        if (param->mFirstRow <= *rowCounter) {
            float y = param->mY + 16.0f * (float)(*rowCounter - param->mFirstRow);
            if (param->mSelected == *rowCounter) {
                unsigned int color = 0xFF8080FF;
                atn::DrawHelper::instance_->DrawD2Rect(param->mX, y, -1000000.0f, param->mWidth, 16.0f, color);
            }
            char buf[32];
            sprintf(buf, "%c%s", mOpen != 0 ? '-' : '+', GetName());
            atn::DrawHelper::instance_->DrawFont(param->mX + 16.0f * (float)indent, y, -1000000.0f, 16.0f, 16.0f, buf,
                                                 -1, 0, 0, 0.0f, 0);
        }
        (*rowCounter)++;
        if (mOpen != 0) {
            for (MindowsCommon* child = mFirstChild; child != 0; child = child->mNext) {
                child->Draw(param, indent + 1, rowCounter);
            }
        }
    }
}

void MindowsFolder::AddInt(const char* name, int* value, int min, int max, int step,
                       MindowsCallback callback, void* listener) {
    MindowsInt* item = new (MEMORY_TAG_14, "", "", 0) MindowsInt(this, name, value, min, max, step);
    if (item != 0) {
        item->SetListener(callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = item;
            mLastChild = item;
        } else {
            mLastChild->mNext = item;
            mLastChild = item;
        }
    }
}

void MindowsCommon::SetListener(MindowsCallback callback, void* listener) {
    mCallback = callback;
    mListener = listener;
}

void MindowsFolder::AddUInt(const char* name, unsigned int* value, unsigned int min,
                        unsigned int max, unsigned int step, MindowsCallback callback, void* listener) {
    MindowsUInt* item = new (MEMORY_TAG_14, "", "", 0) MindowsUInt(this, name, value, min, max, step);
    if (item != 0) {
        item->SetListener(callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = item;
            mLastChild = item;
        } else {
            mLastChild->mNext = item;
            mLastChild = item;
        }
    }
}

void MindowsFolder::AddFloat(const char* name, float* value, float min, float max, float step,
                         MindowsCallback callback, void* listener) {
    MindowsFloat* item = new (MEMORY_TAG_14, "", "", 0) MindowsFloat(this, name, value, min, max, step);
    if (item != 0) {
        item->SetListener(callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = item;
            mLastChild = item;
        } else {
            mLastChild->mNext = item;
            mLastChild = item;
        }
    }
}

void MindowsFolder::AddRadian(const char* name, float* value, float min, float max, float step,
                          MindowsCallback callback, void* listener) {
    MindowsRadian* item = new (MEMORY_TAG_14, "", "", 0) MindowsRadian(this, name, value, min, max, step);
    if (item != 0) {
        item->SetListener(callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = item;
            mLastChild = item;
        } else {
            mLastChild->mNext = item;
            mLastChild = item;
        }
    }
}

void MindowsFolder::AddBool(const char* name, int* value, MindowsCallback callback, void* listener) {
    MindowsBool* item = new (MEMORY_TAG_14, "", "", 0) MindowsBool(this, name, value);
    if (item != 0) {
        item->SetListener(callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = item;
            mLastChild = item;
        } else {
            mLastChild->mNext = item;
            mLastChild = item;
        }
    }
}

void MindowsFolder::AddFlag(const char* name, unsigned int* value, unsigned int mask,
                        MindowsCallback callback, void* listener) {
    MindowsFlag* item = new (MEMORY_TAG_14, "", "", 0) MindowsFlag(this, name, value, mask);
    if (item != 0) {
        item->SetListener(callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = item;
            mLastChild = item;
        } else {
            mLastChild->mNext = item;
            mLastChild = item;
        }
    }
}

void MindowsFolder::AddVector2(const char* name, Vector2* value, float min, float max, float step,
                          MindowsCallback callback, void* listener) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        folder->AddFloat("x", &value->x, min, max, step, callback, listener);
        folder->AddFloat("y", &value->y, min, max, step, callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
    }
}

void MindowsFolder::AddVector3(const char* name, Vector3* value, float min, float max, float step,
                          MindowsCallback callback, void* listener) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        folder->AddFloat("x", &value->x, min, max, step, callback, listener);
        folder->AddFloat("y", &value->y, min, max, step, callback, listener);
        folder->AddFloat("z", &value->z, min, max, step, callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
    }
}

void MindowsFolder::AddVector4(const char* name, Vector4* value, float min, float max, float step,
                          MindowsCallback callback, void* listener) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        folder->AddFloat("x", &value->x, min, max, step, callback, listener);
        folder->AddFloat("y", &value->y, min, max, step, callback, listener);
        folder->AddFloat("z", &value->z, min, max, step, callback, listener);
        folder->AddFloat("w", &value->w, min, max, step, callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
    }
}

void MindowsFolder::AddVector3Radian(const char* name, Vector3* value, float min, float max, float step,
                           MindowsCallback callback, void* listener) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        folder->AddRadian("x", &value->x, min, max, step, callback, listener);
        folder->AddRadian("y", &value->y, min, max, step, callback, listener);
        folder->AddRadian("z", &value->z, min, max, step, callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
    }
}

void MindowsFolder::AddColorRGBA(const char* name, Color* value, float min, float max, float step,
                            MindowsCallback callback, void* listener) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        folder->AddFloat("R", &value->r, min, max, step, callback, listener);
        folder->AddFloat("G", &value->g, min, max, step, callback, listener);
        folder->AddFloat("B", &value->b, min, max, step, callback, listener);
        folder->AddFloat("A", &value->a, min, max, step, callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
    }
}

void MindowsFolder::AddColorRGB(const char* name, Color* value, float min, float max, float step,
                             MindowsCallback callback, void* listener) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        folder->AddFloat("R", &value->r, min, max, step, callback, listener);
        folder->AddFloat("G", &value->g, min, max, step, callback, listener);
        folder->AddFloat("B", &value->b, min, max, step, callback, listener);
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
    }
}

MindowsFolder* MindowsFolder::AddFolder(const char* name) {
    MindowsFolder* folder = new (MEMORY_TAG_14, "", "", 0) MindowsFolder(this, name);
    if (folder != 0) {
        if (mFirstChild == 0) {
            mFirstChild = folder;
            mLastChild = folder;
        } else {
            mLastChild->mNext = folder;
            mLastChild = folder;
        }
        return folder;
    }
    return &Mindows::instance_->mTemp;
}

MindowsCommon* MindowsFolder::FindByIndex(int index, int* counter) {
    if (index == *counter) {
        return this;
    }
    (*counter)++;
    if (mOpen != 0) {
        for (MindowsCommon* child = mFirstChild; child != 0; child = child->mNext) {
            MindowsCommon* found = child->FindByIndex(index, counter);
            if (found != 0) {
                return found;
            }
        }
    }
    return 0;
}

MindowsCommon* MindowsCommon::FindByIndex(int index, int* counter) {
    MindowsCommon* result;
    if (index == *counter) {
        result = this;
    } else {
        result = 0;
    }
    (*counter)++;
    return result;
}

int MindowsFolder::GetNodeCount() const {
    int count = 1;
    if (mOpen != 0) {
        for (MindowsCommon* child = mFirstChild; child != 0; child = child->mNext) {
            count += child->GetNodeCount();
        }
    }
    return count;
}

int MindowsCommon::GetNodeCount() const {
    return 1;
}

bool MindowsFolder::RemoveChild(MindowsCommon* child) {
    MindowsCommon* prev = 0;
    for (MindowsCommon* node = mFirstChild; node != 0; node = node->mNext) {
        if (node == child) {
            if (prev == 0) {
                mFirstChild = node->mNext;
            } else {
                prev->mNext = node->mNext;
            }
            if (node == mLastChild) {
                mLastChild = prev;
            }
            return true;
        }
        prev = node;
    }
    return false;
}

Mindows::Mindows(Task* task)
    : mTask(task), mIsOpen(0), mField08(0), mField0C(0),
      mRoot(0, "Mindows Root"), mTemp(0, "Mindows Temp"),
      mFieldD8(340.0f), mFieldDC(40.0f), mFieldE0(260.0f),
      mFieldE4(160.0f), mFieldE8(0), mFieldEC(0), mFieldF0(0) {
    mRoot.Activate();
}

void Mindows::Create(Task* task) {
    if (instance_ != 0) {
        return;
    }
    Mindows* obj = new (MEMORY_TAG_1, "", "", 0) Mindows(task);
    instance_ = obj;
}

// Removed by the linker. Reconstructed from the text "DebugMenu" at 0x8073223E, the name of a sequence;
// the name and body are not proven.
void Mindows::SetDebugMenu() {
    SequenceControl* control = SequenceControl::m_pSequenceControl;
    control->SetNextId(control->GetSequenceId("DebugMenu"));
}

bool MindowsCommon::IsFolder() {
    return false;
}

void MindowsCommon::ClearText() {}

void MindowsCommon::CommitText() {}

void Mindows::DeleteParam(MindowsCommon* param) {
    MindowsCommon* parent = param->mParent;
    if (parent != 0 && &mTemp != param) {
        parent->RemoveChild(param);
        delete param;
    }
}

bool MindowsCommon::RemoveChild(MindowsCommon* child) {
    return false;
}

}  // namespace atn

#undef MINDOWS_KEY
#undef MINDOWS_APPEND_CHAR
#undef MINDOWS_BACKSPACE
#undef MINDOWS_APPEND_UINT
