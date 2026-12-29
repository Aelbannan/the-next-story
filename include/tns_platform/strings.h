/**
 * <strings.h> for Windows, which has none. Other hosts get their own.
 */

#ifndef _WIN32
#include_next <strings.h>
#else

#ifndef TNS_PLATFORM_STRINGS_H
#define TNS_PLATFORM_STRINGS_H

#include <string.h>

#define strcasecmp _stricmp
#define strncasecmp _strnicmp

#endif

#endif
