#ifndef NW4R_UT_COMMON_H
#define NW4R_UT_COMMON_H
#include <types.h>
#include <stdarg.h>
#include <decomp.h>
#ifndef DONT_INLINE
#define DONT_INLINE __attribute__((never_inline))
#endif
#ifndef FORCE_INLINE
#define FORCE_INLINE inline
#endif
#ifndef DECOMP_DONT_INLINE
#define DECOMP_DONT_INLINE DONT_INLINE
#endif
#ifndef ALIGN_DECL
#define ALIGN_DECL(ALIGNMENT) __attribute__((aligned(ALIGNMENT)))
#endif
typedef struct __va_list_struct _va_list_struct;
#endif
