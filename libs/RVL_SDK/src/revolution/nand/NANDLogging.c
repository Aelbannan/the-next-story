#include <revolution/FS.h>
#include <revolution/NAND.h>
#include <revolution/OS.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAND_LOG_FD_NONE -255
#define NAND_LOG_FD_RESERVED -254

// The log is a ring of lines; the first line has the number of the last one
#define NAND_LOG_LINE_SIZE 256
#define NAND_LOG_LINE_MAX 63

static char s_message[NAND_LOG_LINE_SIZE] ALIGN(64);
static s32 s_fd = NAND_LOG_FD_NONE;
static s32 s_err = -117;
static NANDLoggingCallback s_callback = NULL;
static s32 s_stage = 0;

static void asyncRoutine(s32 result, void* arg);

static BOOL reserveFileDescriptor(void) {
    BOOL enabled;
    BOOL busy;

    enabled = OSDisableInterrupts();

    if (s_fd == NAND_LOG_FD_NONE) {
        s_fd = NAND_LOG_FD_RESERVED;
        busy = FALSE;
    } else {
        busy = TRUE;
    }

    OSRestoreInterrupts(enabled);
    return !busy;
}

BOOL NANDLoggingAddMessageAsync(NANDLoggingCallback callback, s32 error,
                                const char* fmt, ...) {
    va_list args;

    if (!reserveFileDescriptor()) {
        return FALSE;
    }

    va_start(args, fmt);
    vsnprintf(s_message, sizeof(s_message), fmt, args);
    va_end(args);

    s_callback = callback;
    s_stage = 1;

    if (error == -117 || error == -9) {
        s_err = error;
    }

    if (ISFS_OpenAsync("/shared2/test2/nanderr.log", IPC_OPEN_RW, asyncRoutine,
                       NULL) == IPC_RESULT_OK) {
        return TRUE;
    }

    return FALSE;
}

static void asyncRoutine(s32 result, void* arg) {
    static char s_rBuf[NAND_LOG_LINE_SIZE] ALIGN(64);
    static char s_wBuf[NAND_LOG_LINE_SIZE] ALIGN(64);

    s_stage++;

    if (s_stage == 2) {
        if (result >= 0) {
            s_fd = result;
            if (ISFS_SeekAsync(s_fd, 0, IPC_SEEK_BEG, asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 3) {
        if (result == 0) {
            if (ISFS_ReadAsync(s_fd, s_rBuf, sizeof(s_rBuf), asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 4) {
        if (result == NAND_LOG_LINE_SIZE) {
            if (ISFS_SeekAsync(s_fd, 0, IPC_SEEK_BEG, asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 5) {
        if (result == 0) {
            s32 length = 0;
            OSCalendarTime cal;
            char titleId[64];

            s_rBuf[sizeof(s_rBuf) - 1] = '\0';
            result = atoi(s_rBuf);

            memset(s_wBuf, ' ', sizeof(s_wBuf) - 2);
            OSTicksToCalendarTime(OSGetTime(), &cal);

            // /title/00010000/xxxxxxxx/data
            strncpy(titleId, nandGetHomeDir() + 7, 17);
            titleId[8] = '-';
            titleId[17] = '\0';

            length = snprintf(s_wBuf, sizeof(s_wBuf),
                              "%d %04d/%02d/%02d %02d:%02d:%02d %s %s",
                              result % NAND_LOG_LINE_MAX + 1, cal.year,
                              cal.mon + 1, cal.mday, cal.hour, cal.min,
                              cal.sec, titleId, s_message);
            if (length < NAND_LOG_LINE_SIZE) {
                s_wBuf[length] = ' ';
            }
            s_wBuf[254] = '\r';
            s_wBuf[255] = '\n';

            if (ISFS_WriteAsync(s_fd, s_wBuf, sizeof(s_wBuf), asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 6) {
        if (result == NAND_LOG_LINE_SIZE) {
            s32 line = atoi(s_rBuf);

            if (ISFS_SeekAsync(s_fd, line * NAND_LOG_LINE_SIZE, IPC_SEEK_BEG, asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 7) {
        if (result == atoi(s_rBuf) * NAND_LOG_LINE_SIZE) {
            if (ISFS_WriteAsync(s_fd, s_wBuf, sizeof(s_wBuf), asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 8) {
        if (result == NAND_LOG_LINE_SIZE) {
            if (ISFS_CloseAsync(s_fd, asyncRoutine, NULL) != IPC_RESULT_OK) {
                if (s_callback != NULL) {
                    s_callback(FALSE, s_err);
                }
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    } else if (s_stage == 9) {
        if (result == IPC_RESULT_OK) {
            s_fd = NAND_LOG_FD_NONE;
            if (s_callback != NULL) {
                s_callback(TRUE, s_err);
            }
        } else if (s_callback != NULL) {
            s_callback(FALSE, s_err);
        }
    }
}
