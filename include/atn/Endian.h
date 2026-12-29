#pragma once
#ifndef ATN_ENDIAN_H
#define ATN_ENDIAN_H


// Byte order of the processor. The name of the header is descriptive.
int IsBigEndian();  // 0x8006969C, name descriptive
int IsLittleEndian();  // 0x800696B4, name descriptive

#endif  // ATN_ENDIAN_H
