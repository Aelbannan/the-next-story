#ifndef _MSL_WIDE_CHAR
#define _MSL_WIDE_CHAR
#endif
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/buffer_io.h"

#include <stdio.h>

//not present in the retail binary; kept commented out for reference
//void __convert_from_newlines(){
//}
//
//void __convert_to_newlines(){
//}

void __prep_buffer(FILE* file) {
    file->buffer_ptr = file->buffer;
    file->buffer_len = file->buffer_size;
    file->buffer_len -= file->position & file->buffer_alignment;
    file->buffer_pos = file->position;
}

//not present in the retail binary; kept commented out for reference
int __load_buffer(FILE* file, size_t* length, int mode) {
    int readCode;
    u8* p;
    int n;

    file->buffer_ptr = file->buffer;
    file->buffer_len = file->buffer_size - (file->position & file->buffer_alignment);
    file->buffer_pos = file->position;
    if(mode == 1) {
        file->buffer_len = file->buffer_size;
    }

    readCode = file->read_proc(file->handle, file->buffer, &file->buffer_len, file->ref_con);
    if(readCode == 2) {
        file->buffer_len = 0;
    }
    if(length) {
        *length = file->buffer_len;
    }
    if(readCode != 0) {
        return readCode;
    }
    file->position += file->buffer_len;
    if(!file->mode.binary_io) {
        p = file->buffer;
        n = file->buffer_len;
        while(n--) {
            if(*p++ == '\n') {
                file->position++;
            }
        }
    }
    return 0;
}

int __flush_buffer(FILE* file, size_t* length) {
    size_t bufferLen;
    int writeCode;

    bufferLen = file->buffer_ptr - file->buffer;
    if(bufferLen) {
        file->buffer_len = bufferLen;
        writeCode = file->write_proc(file->handle, file->buffer, &file->buffer_len, file->ref_con);
        if(length) {
            *length = file->buffer_len;
        }
        if(writeCode) {
            return writeCode;
        }
        file->position += file->buffer_len;
    }

    file->buffer_ptr = file->buffer;
    file->buffer_len = file->buffer_size;
    file->buffer_len = file->buffer_len - (file->position & file->buffer_alignment);
    file->buffer_pos = file->position;
    return 0;
}

//not present in the retail binary; kept commented out for reference
//void setvbuf(){
//}
//
//void setbuf(){
//}
