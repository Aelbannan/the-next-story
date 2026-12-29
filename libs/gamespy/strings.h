#ifndef __MWERKS__
// Found before the header of the host, because this directory is on the include path
#include "../../include/tns_platform/strings.h"
#else
#ifndef GAMESPY_STRINGS_H
#define GAMESPY_STRINGS_H
int strcasecmp(const char* s1, const char* s2);
int strncasecmp(const char* s1, const char* s2, unsigned int n);
#endif
#endif  // __MWERKS__
