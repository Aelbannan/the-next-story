#pragma once

#include <cstdint>

namespace tns {
namespace net {

// From the cryptographic generator of the system: nobody can guess it, not even who knows the ones before. Never 0.
uint64_t makeRandom();

} // namespace net
} // namespace tns
