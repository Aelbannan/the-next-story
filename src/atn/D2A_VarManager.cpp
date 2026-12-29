#include "atn/D2A_Var.h"

namespace atn {

namespace d2a {

VarManager::VarManager() {}

VarManager::~VarManager() {
    mFloats.clear();
    mPositions.clear();
    mUvs.clear();
    mColors.clear();
    mStrings.clear();
    mInts.clear();
}

void VarManager::Reserve(VarCounts* counts) {
    mFloats.reserve(counts->mFloats, MEMORY_TAG_8);
    mPositions.reserve(counts->mPositions, MEMORY_TAG_8);
    mUvs.reserve(counts->mUvs, MEMORY_TAG_8);
    mColors.reserve(counts->mColors, MEMORY_TAG_8);
    mStrings.reserve(counts->mStrings, MEMORY_TAG_8);
    mInts.reserve(counts->mInts, MEMORY_TAG_8);
}

void VarManager::RemoveVariable(VarFloat* variable) {
    for (VarFloat** it = mFloats.begin(); it != mFloats.end(); ++it) {
        if (*it == variable) {
            mFloats.erase(it);
            return;
        }
    }
}

void VarManager::RemoveVariable(VarPos* variable) {
    for (VarPos** it = mPositions.begin(); it != mPositions.end(); ++it) {
        if (*it == variable) {
            mPositions.erase(it);
            return;
        }
    }
}

void VarManager::RemoveVariable(VarUv* variable) {
    for (VarUv** it = mUvs.begin(); it != mUvs.end(); ++it) {
        if (*it == variable) {
            mUvs.erase(it);
            return;
        }
    }
}

void VarManager::RemoveVariable(VarColor* variable) {
    for (VarColor** it = mColors.begin(); it != mColors.end(); ++it) {
        if (*it == variable) {
            mColors.erase(it);
            return;
        }
    }
}

void VarManager::RemoveVariable(VarString* variable) {
    for (VarString** it = mStrings.begin(); it != mStrings.end(); ++it) {
        if (*it == variable) {
            mStrings.erase(it);
            return;
        }
    }
}

void VarManager::RemoveVariable(VarInt* variable) {
    for (VarInt** it = mInts.begin(); it != mInts.end(); ++it) {
        if (*it == variable) {
            mInts.erase(it);
            return;
        }
    }
}

VarFloat* VarManager::GetVariableFloat(const char* name) {
    unsigned int crc = crc32(name);
    for (VarFloat** it = mFloats.begin(); it != mFloats.end(); ++it) {
        if (crc == (*it)->mCrc) {
            return *it;
        }
    }
    return 0;
}

VarPos* VarManager::GetVariablePos(const char* name) {
    unsigned int crc = crc32(name);
    for (VarPos** it = mPositions.begin(); it != mPositions.end(); ++it) {
        if (crc == (*it)->mCrc) {
            return *it;
        }
    }
    return 0;
}

VarString* VarManager::GetVariableString(const char* name) {
    unsigned int crc = crc32(name);
    for (VarString** it = mStrings.begin(); it != mStrings.end(); ++it) {
        if (crc == (*it)->mCrc) {
            return *it;
        }
    }
    return 0;
}

void VarManager::SetVariableFloatCrc(unsigned int crc, float value) {
    for (VarFloat** it = mFloats.begin(); it != mFloats.end(); ++it) {
        if (crc == (*it)->mCrc) {
            (*it)->mKeys[0].SetKeyValue(0, value, 1);
            return;
        }
    }
}

void VarManager::SetVariablePosCrc(unsigned int crc, float value, int index) {
    for (VarPos** it = mPositions.begin(); it != mPositions.end(); ++it) {
        if (crc == (*it)->mCrc) {
            (*it)->mKeys[index].SetKeyValue(0, value, 1);
            return;
        }
    }
}

void VarManager::SetVariableUvCrc(unsigned int crc, float value, int index) {
    for (VarUv** it = mUvs.begin(); it != mUvs.end(); ++it) {
        if (crc == (*it)->mCrc) {
            (*it)->mKeys[index].SetKeyValue(0, value, 1);
            return;
        }
    }
}

void VarManager::SetVariableColorCrc(unsigned int crc, float value, int index) {
    for (VarColor** it = mColors.begin(); it != mColors.end(); ++it) {
        if (crc == (*it)->mCrc) {
            (*it)->mKeys[index].SetKeyValue(0, value, 1);
            return;
        }
    }
}

void VarManager::SetVariableStringCrc(unsigned int crc, const wchar_t* text) {
    for (VarString** it = mStrings.begin(); it != mStrings.end(); ++it) {
        if (crc == (*it)->mCrc) {
            (*it)->SetKeyValue(0, text, 0, 1);
            return;
        }
    }
}

void VarManager::SetVariableIntCrc(unsigned int crc, int value) {
    for (VarInt** it = mInts.begin(); it != mInts.end(); ++it) {
        if (crc == (*it)->mCrc) {
            (*it)->mKeys[0].SetKeyValue(0, value, 1);
            return;
        }
    }
}

void VarManager::Update(int frame) {
    for (unsigned int i = 0; i < mFloats.size(); i++) {
        mFloats[i]->Update(frame);
    }
    for (unsigned int i = 0; i < mPositions.size(); i++) {
        mPositions[i]->Update(frame);
    }
    for (unsigned int i = 0; i < mUvs.size(); i++) {
        mUvs[i]->Update(frame);
    }
    for (unsigned int i = 0; i < mColors.size(); i++) {
        mColors[i]->Update(frame);
    }
    for (unsigned int i = 0; i < mStrings.size(); i++) {
        mStrings[i]->Update(frame);
    }
    for (unsigned int i = 0; i < mInts.size(); i++) {
        mInts[i]->Update(frame);
    }
}

}  // namespace d2a

}  // namespace atn
