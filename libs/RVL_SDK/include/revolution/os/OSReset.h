#ifndef RVL_SDK_OS_RESET_H
#define RVL_SDK_OS_RESET_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

#define OS_SETTING_CALENDAR 1u
#define OS_SETTING_DISPLAY 2u
#define OS_SETTING_SOUND 3u
#define OS_SETTING_PARENTAL 4u
#define OS_SETTING_INTERNET 5u
#define OS_SETTING_WC24 6u
#define OS_SETTING_UPDATE 7u

#define OS_SYSLAUNCH_URL_CALENDAR "Calendar/Calendar_index.html"
#define OS_SYSLAUNCH_URL_DISPLAY "Display/Display_index.html"
#define OS_SYSLAUNCH_URL_SOUND "Sound/Sound_index.html"
#define OS_SYSLAUNCH_URL_PARENTAL "Parental_Control/Parental_Control_index.html"
#define OS_SYSLAUNCH_URL_INTERNET "Internet/Internet_index.html"
#define OS_SYSLAUNCH_URL_WC24 "WiiConnect24/Wiiconnect24_index.html"
#define OS_SYSLAUNCH_URL_UPDATE "Update/Update_index.html"

typedef BOOL (*OSShutdownFunction)(BOOL final, u32 event);

typedef enum {
    OS_SD_EVENT_FATAL,
    OS_SD_EVENT_1,
    OS_SD_EVENT_SHUTDOWN,
    OS_SD_EVENT_3,
    OS_SD_EVENT_RESTART,
    OS_SD_EVENT_RETURN_TO_MENU,
    OS_SD_EVENT_LAUNCH_APP,
} OSShutdownEvent;

typedef struct OSShutdownFunctionInfo {
    OSShutdownFunction func;             // at 0x0
    u32 prio;                            // at 0x4
    struct OSShutdownFunctionInfo* next; // at 0x8
    struct OSShutdownFunctionInfo* prev; // at 0xC
} OSShutdownFunctionInfo;

typedef struct OSShutdownFunctionQueue {
    OSShutdownFunctionInfo* head; // at 0x0
    OSShutdownFunctionInfo* tail; // at 0x4
} OSShutdownFunctionQueue;

void OSRegisterShutdownFunction(OSShutdownFunctionInfo* info);
BOOL __OSCallShutdownFunctions(u32 pass, u32 event);
void __OSShutdownDevices(u32 event);
void OSShutdownSystem(void);
void OSRestart(u32 resetCode);
void __OSReturnToMenu(u8 menuMode);
void OSReturnToMenu(void);
void OSReturnToDataManager(void);
void __OSReturnToMenul(u32 launchCode, const char* arg0, ...);
void OSReturnToSetting(u8 setting);
u32 OSSetBootDol(u32 dolOffset);
void __OSReturnToMenuForError(void);
void __OSHotResetForError(void);
u32 OSGetResetCode(void);
void OSResetSystem(BOOL reset, u32 resetCode, BOOL forceMenu);
extern volatile BOOL __OSIsReturnToIdle;

#ifdef __cplusplus
}
#endif
#endif
