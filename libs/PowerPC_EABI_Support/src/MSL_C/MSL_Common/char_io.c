#include <types.h>

#ifndef _MSL_WIDE_CHAR
#define _MSL_WIDE_CHAR
#endif

#include <wchar.h>
#include <stdio.h>
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/buffer_io.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/stdio_api.h"

int fgetc(FILE* file) {
    int readCode;
    int state;

    file->buffer_len = 0;

    if(file->state.error || file->mode.file_kind == __closed_file) return -1;

    state = file->state.io_state;
    if(state == __writing || !(file->mode.io_mode & __read)) {
        file->state.error = 1;
        file->buffer_len = 0;
        return -1;
    }

    if(state >= __rereading) {
        file->state.io_state = state - 1;
        if(state == __rereading) {
            file->buffer_len = file->saved_buffer_len;
        }
        return file->ungetc_buffer[state - __rereading];
    }

    file->state.io_state = __reading;
    readCode = __load_buffer(file, 0, 0);

    if(readCode != 0 || file->buffer_len == 0) {
        if(readCode == 1) {
            file->state.error = 1;
            file->buffer_len = 0;
        } else {
            file->state.io_state = __neutral;
            file->state.eof = 1;
            file->buffer_len = 0;
        }
        return -1;
    }

    file->buffer_len--;
    return *file->buffer_ptr++;
}

int __ungetc(int c, FILE* file);
int ungetc(int c, FILE* file) {
    return __ungetc(c, file);
}

int __ungetc(int c, FILE* file) {
    int state;
    int new_state;

    state = file->state.io_state;

    if(fwide(file, -1) >= 0) return -1;
    if(state == __writing || state == 4 || c == -1) return -1;

    if(state < __rereading) {
        file->saved_buffer_len = file->buffer_len;
        file->buffer_len = 0;
        new_state = (file->state.io_state = __rereading);
    } else {
        file->state.io_state++;
        new_state = file->state.io_state;
    }

    file->ungetc_buffer[new_state - __rereading] = (u8)c;
    file->state.eof = 0;
    return (u8)c;
}
