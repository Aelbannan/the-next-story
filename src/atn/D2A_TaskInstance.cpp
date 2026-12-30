#include "atn/D2A_TaskInstance.h"

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/D2A_Manager.h"
#include "atn/StringUtil.h"

namespace atn {

// Layouts that are shared by instances, by the CRC of the file name. sizeof 0xC04, pointer 0x8087F148.
// The class and its members have descriptive names.
class D2A_TaskList {
public:
    struct Entry {
        unsigned int mCrc;  // +0x00
        D2A_Task* mTask;    // +0x04
        int mRefCount;      // +0x08
    };

    static D2A_TaskList* GetInstance();

    // Loads the layout when no instance uses it yet.
    D2A_Task* Get(Task* parent, const char* name);
    // Deletes the layout with its last instance.
    void Release(D2A_Task* task);

    static D2A_TaskList* instance_;  // 0x8087F148

private:
    static_vector<Entry, 256> mEntries;  // +0x00
};

D2A_TaskList* D2A_TaskList::instance_;

D2A_TaskList* D2A_TaskList::GetInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2A_TaskList;
    }
    return instance_;
}

D2A_Task* D2A_TaskList::Get(Task* parent, const char* name) {
    unsigned int crc = crc32(name);
    for (unsigned int i = 0; i < mEntries.size(); i++) {
        if (crc == mEntries[i].mCrc) {
            mEntries[i].mRefCount++;
            return mEntries[i].mTask;
        }
    }
    Entry entry;
    entry.mCrc = crc;
    entry.mTask = D2A_Task::SetTask(parent->GetRoot(), name, 0);
    entry.mTask->SetTaskPause(1);
    entry.mRefCount = 1;
    mEntries.push_back(entry);
    return entry.mTask;
}

void D2A_TaskList::Release(D2A_Task* task) {
    for (unsigned int i = 0; i < mEntries.size(); i++) {
        if (mEntries[i].mTask == task) {
            Entry* entry = &mEntries[i];
            entry->mRefCount--;
            if (entry->mRefCount <= 0) {
                task->DeleteTask();
                mEntries.erase(entry);
            }
            break;
        }
    }
}

template <int VAR_MAX, int TEXT_MAX>
D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>* D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetTask(Task* parent,
                                                                                            const char* name) {
    if (parent != 0) {
        return new (MEMORY_TAG_8, "", "", 0) D2A_TaskInstanceBase(parent, name);
    }
    return 0;
}

template <int VAR_MAX, int TEXT_MAX>
D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::D2A_TaskInstanceBase(Task* parent, const char* name)
    : ID2A_TaskInstance(parent),
      mTask(D2A_TaskList::GetInstance()->Get(parent, name)),
      mPlaying(1),
      mLoop(1),
      mVisible(1),
      mTimer(0.0f),
      mStep(1.0f) {
}

template <int VAR_MAX, int TEXT_MAX>
D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::~D2A_TaskInstanceBase() {
    D2A_TaskList::GetInstance()->Release(mTask);
}

template <int VAR_MAX, int TEXT_MAX>
bool D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::Query() {
    if (mTask->IsQueriedTask()) {
        mTask->SetTaskPause(0);
        mTask->FreezeTask();
        return true;
    }
    return false;
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::Execute() {
    if (mVisible) {
        AdvanceTimer();
    }
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::Draw() {
    if (mVisible) {
        DrawTask();
    }
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::AdvanceTimer() {
    if (mTask != 0 && mPlaying != 0) {
        mTimer += mStep;
        if (mTimer >= GetLastFrame()) {
            if (mLoop) {
                mTimer -= GetLastFrame();
            } else {
                mTimer = GetLastFrame();
            }
        }
        if (mTimer < 0.0f) {
            if (mLoop) {
                mTimer += mTask->GetLastFrame();
            } else {
                mTimer = 0.0f;
            }
        }
    }
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::DrawTask() {
    if (D2A_Manager::instance_ != 0) {
        D2A_Manager::instance_->mDrawInstance = this;
    }
    Apply();
    // The layout is shared with other instances, which may not be displays
    mTask->SetHudAnchor(mHudAnchor);
    mTask->DrawLayout(1);
    mTask->SetHudAnchor(tns::hud::HudAnchor());
    if (D2A_Manager::instance_ != 0) {
        D2A_Manager::instance_->mDrawInstance = 0;
    }
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::Apply() {
    mTask->SetTimer(mTimer);
    for (unsigned int i = 0; i < mVars.size(); i++) {
        const Var& var = mVars[i];
        switch (var.mType) {
            case VAR_FLOAT:
                mTask->mData.mVars.SetVariableFloatCrc(var.mCrc, var.GetFloat());
                break;
            case VAR_POS:
                mTask->mData.mVars.SetVariablePosCrc(var.mCrc, var.GetFloat(), var.mIndex);
                break;
            case VAR_UV:
                mTask->mData.mVars.SetVariableUvCrc(var.mCrc, var.GetFloat(), var.mIndex);
                break;
            case VAR_COLOR:
                mTask->mData.mVars.SetVariableColorCrc(var.mCrc, var.GetFloat(), var.mIndex);
                break;
            case VAR_INT:
                mTask->mData.mVars.SetVariableIntCrc(var.mCrc, var.mValue.mInt);
                break;
        }
    }
    for (unsigned int i = 0; i < mTexts.size(); i++) {
        mTask->mData.mVars.SetVariableStringCrc(mTexts[i].mCrc, mTexts[i].mText.c_str());
    }
}

template <int VAR_MAX, int TEXT_MAX>
D2A_Data* D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::GetData() {
    return mTask != 0 ? &mTask->mData : 0;
}

template <int VAR_MAX, int TEXT_MAX>
float D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::GetLastFrame() const {
    return mTask->GetLastFrame();
}

template <int VAR_MAX, int TEXT_MAX>
d2a::VarFloat* D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::GetVariableFloat(const char* name) {
    Apply();
    return mTask->mData.mVars.GetVariableFloat(name);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableFloat(const char* name, float value) {
    Var var;
    var.mType = VAR_FLOAT;
    var.mIndex = 0;
    var.mCrc = crc32(name);
    var.mValue.mFloat = value;
    SetVar(var);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariablePos(const char* name, float value, int index) {
    Var var;
    var.mType = VAR_POS;
    var.mIndex = index;
    var.mCrc = crc32(name);
    var.mValue.mFloat = value;
    SetVar(var);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableRect(const char* name, D2ARect& rect) {
    SetVariablePos(name, rect.mX, 0);
    SetVariablePos(name, rect.mY, 1);
    SetVariablePos(name, rect.mWidth, 2);
    SetVariablePos(name, rect.mHeight, 3);
    SetVariablePos(name, rect.mZ, 4);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariablePosNoSize(const char* name, D2ARect& rect) {
    SetVariablePos(name, rect.mX, 0);
    SetVariablePos(name, rect.mY, 1);
    SetVariablePos(name, rect.mZ, 4);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableUv(const char* name, float value, int index) {
    Var var;
    var.mType = VAR_UV;
    var.mIndex = index;
    var.mCrc = crc32(name);
    var.mValue.mFloat = value;
    SetVar(var);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableUv(const char* name, Vector4 uv) {
    SetVariableUv(name, uv.x, 0);
    SetVariableUv(name, uv.y, 1);
    SetVariableUv(name, uv.z, 2);
    SetVariableUv(name, uv.w, 3);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableColor(const char* name, float value, int index) {
    Var var;
    var.mType = VAR_COLOR;
    var.mIndex = index;
    var.mCrc = crc32(name);
    var.mValue.mFloat = value;
    SetVar(var);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableColor(const char* name, unsigned int argb) {
    SetVariableColor(name, argb >> 24, 0);
    SetVariableColor(name, (argb >> 16) & 0xFF, 1);
    SetVariableColor(name, (argb >> 8) & 0xFF, 2);
    SetVariableColor(name, argb & 0xFF, 3);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableColor(const char* name, float r, float g, float b) {
    SetVariableColor(name, r, 1);
    SetVariableColor(name, g, 2);
    SetVariableColor(name, b, 3);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableColor(const char* name, Color color) {
    SetVariableColor(name, 255.0f * color.r, 1);
    SetVariableColor(name, 255.0f * color.g, 2);
    SetVariableColor(name, 255.0f * color.b, 3);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableString(const char* name, const wchar_t* text) {
    Text item;
    item.mCrc = crc32(name);
    item.mText = text;
    SetText(item);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableNumber(const char* name, int value, int width) {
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
    SetVariableString(name, text);
}

// Removed by the linker. Reconstructed from the format at the end of the wide texts (0x80782D50);
// the name and body are not proven.
template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableNumber(const char* name, float value) {
    wchar_t text[256];
    swprintf(text, L"%f\0", value);
    SetVariableString(name, text);
}

template <int VAR_MAX, int TEXT_MAX>
void D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::SetVariableInt(const char* name, int value) {
    Var var;
    var.mType = VAR_INT;
    var.mIndex = 0;
    var.mCrc = crc32(name);
    var.mValue.mInt = value;
    SetVar(var);
}

template <int VAR_MAX, int TEXT_MAX>
D2ARect D2A_TaskInstanceBase<VAR_MAX, TEXT_MAX>::GetRect(const char* name) {
    D2ARect rect;
    if (GetData() == 0) {
        return rect;
    }
    Apply();
    mTask->UpdateParts();
    D2A_Common* part = GetData()->GetPart(crc32(name));
    if (part != 0) {
        Color color;
        D2AParam param;
        D2AOutTransform transform;
        part->CalcPlacement(&rect, &color, &param, &transform);
    }
    return rect;
}

template class D2A_TaskInstanceBase<64, 8>;
template class D2A_TaskInstanceBase<32, 8>;
template class D2A_TaskInstanceBase<8, 2>;

}  // namespace atn
