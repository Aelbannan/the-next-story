// The name of the file is that of the class, which is descriptive.
#include "RandomGenerator.h"

#include <revolution/os/OSTime.h>

#include "MemoryTag.h"
#include "std/ios_base/Init.h"

static RandomGenerator* sInstance;  // 0x8087EF60, name descriptive: the only instance

// Made at the first call.
RandomGenerator* GetRandomGenerator() {
    if (sInstance == 0) {
        sInstance = new (MEMORY_TAG_1, "", "", 0) RandomGenerator(OSGetTick(), 0.0, 1.0);
    }
    return sInstance;
}
