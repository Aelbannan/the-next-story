#ifndef RVL_SDK_SO_INTERNAL_H
#define RVL_SDK_SO_INTERNAL_H
#include <types.h>

#include <revolution/SO.h>
#ifdef __cplusplus
extern "C" {
#endif

// Device of the IP stack
#define SOi_IP_DEVICE "/dev/net/ip/top"

// Buffers for the IOS are whole cache lines.
#define SOi_ROUND_UP_32B(x) (((u32)(x) + 32 - 1) & ~(32 - 1))

// Size of the buffer that takes the answer of SOGetHostByName
#define SOi_HOST_BUFFER_SIZE 0x460

// Kinds of memory blocks, first argument of the functions in SOLibraryConfig
enum {
  SO_MEM_ADDR_INFO = 10,
  SO_MEM_HOST = 11,
  SO_MEM_COMMAND = 12,
  SO_MEM_RECV = 13,
  SO_MEM_SEND = 14
};

enum {
  SO_INTERNAL_STATE_TERMINATED = 0,
  SO_INTERNAL_STATE_READY = 1,
  SO_INTERNAL_STATE_ACTIVE = 2
};

enum {
  SO_INTERNAL_RM_STATE_OPENED = 0,
  SO_INTERNAL_RM_STATE_WORKING = -1,
  SO_INTERNAL_RM_STATE_CLOSED = -2
};

typedef struct SOSysWork {
  SO_AllocFunc allocFunc; // 0x00
  SO_FreeFunc freeFunc;   // 0x04
  s32 rmState;            // 0x08
  s32 rmFd;               // 0x0C
  void* hostBuffer;       // 0x10
  s32 allocCount;         // 0x14
} SOSysWork;

SOSysWork* SOiGetSysWork(void);
int SOiIsBufferAddrCheck(void);
int SOiIsInitialized(void);
void* SOiAlloc(u32 name, s32 size);
void SOiFree(u32 name, void* ptr, s32 size);

// Each command runs between these. They give the descriptor of the device and set the error of the thread. The "TempRm"
// pair opens the device for one command if the library was not started.
int SOiPrepare(const char* funcName, s32* rmFd);
int SOiConclude(const char* funcName, int result);
int SOiPrepareTempRm(const char* funcName, s32* rmFd, int* isTempRm);
int SOiConcludeTempRm(const char* funcName, int result, int isTempRm);
int SOiWaitForDHCPEx(int timeout);

// Only the MEM2 can be given to the IOS.
#define SOi_PHYSICAL_ADDR(ptr) ((u32)(ptr) & 0x1FFFFFFF)
#define SOi_IS_MEM2(addr) ((addr) >= 0x10000000 && (addr) < 0x18000000)

#ifdef __cplusplus
}
#endif
#endif
