#ifndef MSL_FILE_IO_H
#define MSL_FILE_IO_H

#include <types.h>
#include <stdio.h>

FILE* fopen(const char* name, const char* mode);
int fclose(FILE* file);
int fflush(FILE* file);

#endif
