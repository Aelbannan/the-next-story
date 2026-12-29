/**
 * Codewarrior tricks for matching decomp
 * (Macros generate prototypes to satisfy -requireprotos)
 */

#ifndef DECOMP_H
#define DECOMP_H

#include <macros.h>

// Compile without matching hacks.
#if defined(NONMATCHING) || defined(COMPAT_ANY)
#define DECOMP_INLINE
#define DECOMP_DONT_INLINE
// Compile with matching hacks.
// (This version of CW does not support pragmas inside macros.)
#else
#define DECOMP_INLINE inline
// GC-family compilers (__MWERKS__ < 0x4300, e.g. GC/3.0a5.2 = 0x4199) reject
// __attribute__((never_inline)) with error 10358; only Wii-era MWCC accepts it.
#if defined(__MWERKS__) && (__MWERKS__ >= 0x4300)
#define DECOMP_DONT_INLINE __attribute__((never_inline))
#else
#define DECOMP_DONT_INLINE
#endif

#endif

#endif
