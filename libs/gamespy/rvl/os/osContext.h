#pragma once

#include <rk_types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OSContext {
  u32 gprs[32];  // 0x000
  u32 cr;        // 0x080
  u32 lr;        // 0x084
  u32 ctr;       // 0x088
  u32 xer;       // 0x08C
  f64 fprs[32];  // 0x090
  u32 fpscr_pad; // 0x190
  u32 fpscr;     // 0x194
  u32 srr0;      // 0x198
  u32 srr1;      // 0x19C
  u16 mode;      // 0x1A0
  u16 state;     // 0x1A2
  u32 gqrs[8];   // 0x1A4
  u32 psf_pad;   // 0x1C4
  f64 psfs[32];  // 0x1C8
} OSContext;

#ifdef __cplusplus
}
#endif
