// The name of the file is descriptive.

// Byte order of the processor: the two bytes are the number 1 on a little endian one.
static const unsigned char sEndianTest[] = {1, 0};  // 0x808809E8, name descriptive

// 0x8006969C: is it big endian
int IsBigEndian() {
    return *(const unsigned short*)sEndianTest != 1;
}

// 0x800696B4: is it little endian
int IsLittleEndian() {
    return *(const unsigned short*)sEndianTest == 1;
}
