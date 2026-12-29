#include "atn/LH_Motion.h"

#include "atn/ChunkFile.h"
#include "atn/Crc.h"
#include "atn/LoadMotion.h"
#include "atn/Loader.h"
#include "atn/AnimationChunk.h"
#include "std/basic_string.h"

#include <string.h>

namespace atn {

// Descriptive name.
static inline const char* GetFileName(const char* path) {
    const char* separator = strrchr(path, '\\');
    if (separator == 0) {
        separator = strrchr(path, '/');
        if (separator == 0) {
            return path;
        } else {
            return separator + 1;
        }
    } else {
        return separator + 1;
    }
}

LoadMotion::LoadMotion(const char* name) : LoadCore(name), mMotionCrc(0), mMotionSet(0) {
    std::string path = name;
    std::string::size_type pos = path.rfind('/');
    if (pos != std::string::npos) {
        path = path.substr(pos + 1);
    }
    pos = path.rfind('.');
    if (pos != std::string::npos) {
        path.erase(pos);
    }
    mMotionCrc = CalcCrc32Data(path.c_str(), path.size());

    const char* fileName = GetFileName(name);
    if (strlen(fileName) > 3 && fileName[0] == 'f' && fileName[1] == 'c' && fileName[2] == '_') {
        mMotionSet = 4;
    } else {
        mMotionSet = -1;
    }
}

LoadMotion::~LoadMotion() {}

void LoadMotion::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        SetState(LoadHandle::STATE_READY);
        ChunkFile file;
        file.Fix(mBuffer, mBufferSize, ChunkFile::Callback(), 0);
    }
}

void LH_Motion::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadMotion>(name, 1);
}

AnimationChunk* LH_Motion::GetChunk() const {
    if (mCore != 0) {
        return mCore->mBuffer != 0 ? GetFirstChunk<AnimationChunk>(mCore->mBuffer) : 0;
    }
    return 0;
}

unsigned int LH_Motion::GetNameCrc() const {
    return mCore != 0 ? ((LoadMotion*)mCore)->mMotionCrc : 0;
}

int LH_Motion::GetMotionSet() const {
    return mCore != 0 ? ((LoadMotion*)mCore)->mMotionSet : 0;
}

} // namespace atn
