// See secure_random.hpp.

#include "secure_random.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// After windows.h
#include <bcrypt.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <cerrno>
#include <fcntl.h>
#include <sys/random.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace tns {
namespace net {
namespace {

#ifdef _WIN32
bool fill(void* buffer, size_t size) {
    return BCryptGenRandom(nullptr, static_cast<PUCHAR>(buffer), static_cast<ULONG>(size),
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}
#elif defined(__linux__) && !defined(__ANDROID__)
// For kernels without getrandom()
bool fillFromFile(unsigned char* buffer, size_t size) {
    const int file = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (file < 0) {
        return false;
    }
    while (size > 0) {
        const ssize_t count = read(file, buffer, size);
        if (count > 0) {
            buffer += count;
            size -= static_cast<size_t>(count);
        } else if (count == 0 || errno != EINTR) {
            break;
        }
    }
    close(file);
    return size == 0;
}

bool fill(void* buffer, size_t size) {
    unsigned char* bytes = static_cast<unsigned char*>(buffer);
    while (size > 0) {
        const ssize_t count = getrandom(bytes, size, 0);
        if (count > 0) {
            bytes += count;
            size -= static_cast<size_t>(count);
        } else if (count == 0 || errno != EINTR) {
            return fillFromFile(bytes, size);
        }
    }
    return true;
}
#else
// macOS, the BSDs and Android
bool fill(void* buffer, size_t size) {
    arc4random_buf(buffer, size);
    return true;
}
#endif

} // namespace

uint64_t makeRandom() {
    uint64_t value = 0;
    while (value == 0) {
        if (!fill(&value, sizeof(value))) {
            // Numbers that can be guessed would let strangers into connections
            std::fprintf(stderr, "multiplayer: the system has no random numbers\n");
            std::abort();
        }
    }
    return value;
}

} // namespace net
} // namespace tns
