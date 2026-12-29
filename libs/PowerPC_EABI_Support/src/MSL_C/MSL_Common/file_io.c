#include "PowerPC_EABI_Support/MSL_C/MSL_Common/buffer_io.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ansi_files.h"
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>

//not present in the retail binary; kept commented out for reference
//void remove(){
//}

//void rename(){
//}

//void tmpnam(){
//}

//void tmpnam_s(){
//}

//void tmpfile(){
//}

//void tmpfile_s(){
//}

int fclose(FILE* file) {
    int flush_result, close_result;

    if(file == nullptr) return (-1);
    if(file->mode.file_kind == __closed_file) return (0);

    flush_result = fflush(file);

    close_result = (*file->close_proc)(file->handle);

    file->mode.file_kind = __closed_file;
    file->handle = 0;

    if(file->state.free_buffer) free(file->buffer);
    return ((flush_result || close_result) ? -1 : 0);
}

int fflush(FILE* file) {
    int pos;

    if(file == nullptr) {
        return __flush_all();
    }

    if(file->state.error != 0 || file->mode.file_kind == __closed_file) {
        return -1;
    }

    if(file->mode.io_mode == 1) {
        return 0;
    }

    if(file->state.io_state >= 3) {
        file->state.io_state = 2;
    }

    if(file->state.io_state == 2) {
        file->buffer_len = 0;
    }

    if(file->state.io_state != 1) {
        file->state.io_state = 0;
        return 0;
    }

    if(file->mode.file_kind != __disk_file) {
        pos = 0;
    } else {
        pos = ftell(file);
    }

    if(__flush_buffer(file, 0) != 0) {
        file->state.error = 1;
        file->buffer_len = 0;
        return -1;
    }

    file->state.io_state = 0;
    file->position = pos;
    file->buffer_len = 0;
    return 0;
}

int __msl_strnicmp(const char* str1, const char* str2, int n) {
    int i;
    char c1, c2;

    for(i = 0; i < n; i++) {
        c1 = tolower(*str1++);
        c2 = tolower(*str2++);

        if(c1 < c2) return -1;
        if(c1 > c2) return 1;
        if(c1 == '\0') return 0;
    }

    return 0;
}

char* __msl_itoa(int value, char* buffer, int base) {
    int i;
    int neg = 0;
    int len = 0;
    int digit;
    unsigned int num;
    char tmp;
    int j;

    if(value < 0) {
        value = -value;
        neg = 1;
    }

    num = (unsigned int)value;
    do {
        digit = num % base;
        if(digit > 9) {
            buffer[len++] = (char)(digit + 'A' - 10);
        } else {
            buffer[len++] = (char)(digit + '0');
        }
        num /= base;
    } while(num != 0);

    if(neg) {
        buffer[len] = '-';
        len++;
    }
    buffer[len] = '\0';

    i = 0;
    j = strlen(buffer) - 1;
    while(i < j) {
        tmp = buffer[i];
        buffer[i] = buffer[j];
        buffer[j] = tmp;
        i++;
        j--;
    }

    return buffer;
}

//not present in the retail binary; kept commented out for reference
//void fopen(){
//}

//void fopen_s(){
//}

//void freopen(){
//}

//void freopen_s(){
//}

//void __reopen(){
//}

//void __handle_open(){
//}

//void __handle_reopen(){
//}

//void __get_file_modes(){
//}

//void __set_ref_con(){
//}

//void __set_idle_proc(){
//}

//void __msl_strnicmp(){
//}

//void __msl_strrev(){
//}

//void __msl_itoa(){
//}

//void __msl_strdup(){
//}
