#pragma once
#ifndef ATN_STRINGUTIL_H
#define ATN_STRINGUTIL_H

#include <stddef.h>
#include <string.h>

#include "std/basic_string.h"

// String, file and number helpers of namespace atn. The function names are in LastWorld_tools.rso; the name of the
// header is descriptive.
namespace atn {

int atoi(const char* str);                                      // 0x800DC12C
int atoi(const wchar_t* str);                                   // 0x800DC1DC
float atof(const char* str);                                    // 0x800DC288
float atof(const wchar_t* str);                                 // 0x800DC3CC
// Wrappers of the functions of the C library, named after them like atoi and atof; the names are descriptive.
wchar_t* wcstok(wchar_t* str, const wchar_t* separators, wchar_t** next);  // 0x800DC3C8
char* strupr(char* str);                                        // 0x800DC978, changes the text to upper case
char* itoa(int value, char* text, int base);                    // 0x800DC97C
int swprintf(wchar_t* buffer, const wchar_t* format, ...);      // 0x800DD3FC, no size argument, returns the length
// The same for strings only, which the format selects by their number: %s0 to %s9.
int FormatStrings(wchar_t* buffer, const wchar_t* format, int count, ...);  // 0x800DD8A8, name descriptive
std::string Format(const char* format, ...);                    // 0x800DC980

// Inlined in Bgm::Load and GameBgm::ChangeBgm. The name is descriptive.
inline bool IsNotEmpty(const char* str) { return str != 0 && strlen(str) != 0; }

}  // namespace atn

// First token of text: skips the characters in delimiters, returns the start and stores the length, null at the end
// of the text. The name is descriptive.
extern "C" const char* FindToken(const char* text, const char* delimiters, int* length);  // 0x8007A994

#endif  // ATN_STRINGUTIL_H
