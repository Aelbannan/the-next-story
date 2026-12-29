///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
#include "gsPlatformUtil.h"
#include "gsCommon.h"
#include "gsMemory.h"
#include "gsPlatformSocket.h"
#include "gsPlatformThread.h"

// Include platform separated functions
#include "revolution/gsUtilRevolution.c"

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
// ********** ASYNC DNS ********** //

typedef struct GSIResolveHostnameInfo {
  char* hostname;
  unsigned int ip;
  int finishedResolving;
  GSIThreadID threadID;
} GSIResolveHostnameInfo;

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
static void* gsiResolveHostnameThread(void* arg) {
  static GSICriticalSection aHostnameCrit;
  static int aInitialized = 0;
  HOSTENT* aHostAddr;
  GSIResolveHostnameHandle handle = (GSIResolveHostnameHandle)arg;

  if (!aInitialized) {
    gsiInitializeCriticalSection(&aHostnameCrit);
    aInitialized = 1;
  }
  gsiEnterCriticalSection(&aHostnameCrit);

  aHostAddr = gethostbyname(handle->hostname);
  if (aHostAddr != 0) {
    char* ip;
    ip = inet_ntoa(*(in_addr*)aHostAddr->h_addr_list[0]);
    handle->ip = inet_addr(ip);
  } else {
    handle->ip = GSI_ERROR_RESOLVING_HOSTNAME;
  }

  // finished resolving
  handle->finishedResolving = 1;

  gsiLeaveCriticalSection(&aHostnameCrit);

  return NULL;
}

int gsiStartResolvingHostname(const char* hostname,
                              GSIResolveHostnameHandle* handle) {
  GSIResolveHostnameInfo* info;

  // allocate a handle
  info = (GSIResolveHostnameInfo*)gsimalloc(sizeof(GSIResolveHostnameInfo));
  if (!info)
    return -1;

  // make a copy of the hostname so the thread has access to it
  info->hostname = goastrdup(hostname);
  if (!info->hostname) {
    gsifree(info);
    return -1;
  }

  // not resolved yet
  info->finishedResolving = 0;

  // start the thread
  if (gsiStartThread(gsiResolveHostnameThread, (0x1000), info,
                     &info->threadID) == -1) {
    gsifree(info->hostname);
    info->hostname = NULL;
    gsifree(info);
    info = NULL;
    return -1;
  }

  // set the handle to the info
  *handle = info;

  return 0;
}

void gsiCancelResolvingHostname(GSIResolveHostnameHandle handle) {
  // cancel the thread
  gsiCancelThread(handle->threadID);

  if (handle->hostname) {
    gsifree(handle->hostname);
    handle->hostname = NULL;
  }
  gsifree(handle);
  handle = NULL;
}

unsigned int gsiGetResolvedIP(GSIResolveHostnameHandle handle) {
  unsigned int ip;

  // check if we haven't finished
  if (!handle->finishedResolving)
    return GSI_STILL_RESOLVING_HOSTNAME;

  // save the ip
  ip = handle->ip;

  // free resources
  gsiCleanupThread(handle->threadID);
  gsifree(handle->hostname);
  gsifree(handle);
  handle = NULL;

  return ip;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
char* goastrdup(const char* src) {
  char* res;
  size_t len;
  if (src == NULL)
    return NULL;
  len = strlen(src) + 1;
  res = (char*)gsimalloc(len);
  if (res != NULL)
    memcpy(res, src, len);
  return res;
}

#ifndef _WIN32 // whose C library has it
char* _strlwr(char* string) {
  char* hold = string;
  while (*string) {
    *string = (char)tolower(*string);
    string++;
  }

  return hold;
}
#endif

// For the assertions of debug builds. They only report, as release builds go on.
void gsDebugAssert(const char* format, const char* szError, const char* szFile,
                   int line) {
  OSReport(format, szError, szFile, line);
}

int UCS2ToAsciiString(const UCS2String theUCS2String, char* theAsciiString) {
  int length = 0;

  if (theUCS2String != NULL) {
    for (; theUCS2String[length] != 0; length++)
      theAsciiString[length] =
          theUCS2String[length] <= 0xFF ? (char)theUCS2String[length] : '?';
  }
  theAsciiString[length] = '\0';
  return length;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void SocketStartUp() {}
void SocketShutDown() {}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
// returns current time in milliseconds
gsi_time current_time() {
  OSTime aTickNow = OSGetTime();
  gsi_time aMilliseconds = (gsi_time)OSTicksToMilliseconds(aTickNow);
  return aMilliseconds;
}

void msleep(gsi_time msec) { OSSleepMilliseconds(msec); }

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
const char _dnames[] = {"SunMonTueWedThuFriSat"};
/*  Month names must be Three character abbreviations strung together */
const char _mnames[] = {"JanFebMarAprMayJunJulAugSepOctNovDec"};

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
// Cross platform random number generator
#define RANa 16807               // multiplier
#define LONGRAND_MAX 2147483647L // 2**31 - 1

static long randomnum = 1;

static long nextlongrand(long seed) {
  unsigned long lo, hi;
  lo = RANa * (unsigned long)(seed & 0xFFFF);
  hi = RANa * ((unsigned long)seed >> 16);
  lo += (hi & 0x7FFF) << 16;

  if (lo > LONGRAND_MAX) {
    lo &= LONGRAND_MAX;
    ++lo;
  }
  lo += hi >> 15;

  if (lo > LONGRAND_MAX) {
    lo &= LONGRAND_MAX;
    ++lo;
  }

  return (long)lo;
}

// return next random long
static long longrand(void) {
  randomnum = nextlongrand(randomnum);
  return randomnum;
}

// to seed it
void Util_RandSeed(unsigned long seed) {
  // nonzero seed
  randomnum = seed ? (long)(seed & LONGRAND_MAX) : 1;
}

int Util_RandInt(int low, int high) {
  unsigned int range = (unsigned int)high - low;
  int num;

  if (range == 0)
    return (low); // Prevent divide by zero

  num = (int)(longrand() % range);

  return (num + low);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

static void QuartToTrip(char* quart, char* trip, int inlen) {
  if (inlen >= 2)
    trip[0] = (char)(quart[0] << 2 | quart[1] >> 4);
  if (inlen >= 3)
    trip[1] = (char)((quart[1] & 0x0F) << 4 | quart[2] >> 2);
  if (inlen >= 4)
    trip[2] = (char)((quart[2] & 0x3) << 6 | quart[3]);
}

static void TripToQuart(const char* trip, char* quart, int inlen) {
  unsigned char triptemp[3];
  int i;
  for (i = 0; i < inlen; i++) {
    triptemp[i] = (unsigned char)trip[i];
  }
  while (i < 3) // fill the rest with 0
  {
    triptemp[i] = 0;
    i++;
  }
  quart[0] = (char)(triptemp[0] >> 2);
  quart[1] = (char)(((triptemp[0] & 3) << 4) | (triptemp[1] >> 4));
  quart[2] = (char)((triptemp[1] & 0x0F) << 2 | (triptemp[2] >> 6));
  quart[3] = (char)(triptemp[2] & 0x3F);
}

const char defaultEncoding[] = {'+', '/', '='};
const char alternateEncoding[] = {'[', ']', '_'};
const char urlSafeEncodeing[] = {'-', '_', '='};

void B64Decode(const char* input, char* output, int inlen, int* outlen,
               int encodingType) {
  const char* encoding = NULL;
  const char* holdin = input;
  int readpos = 0;
  int writepos = 0;
  char block[4];

  // 10-31-2004 : Added by Saad Nader
  // now supports URL safe encoding
  ////////////////////////////////////////////////
  switch (encodingType) {
  case 1:
    encoding = alternateEncoding;
    break;
  case 2:
    encoding = urlSafeEncodeing;
    break;
  default:
    encoding = defaultEncoding;
  }

  if (inlen <= 0) {
    if (outlen)
      *outlen = 0;
    output[0] = '\0';
    return;
  }

  // Break at end of string or padding character
  while (readpos < inlen && input[readpos] != encoding[2]) {
    //    'A'-'Z' maps to 0-25
    //    'a'-'z' maps to 26-51
    //    '0'-'9' maps to 52-61
    //    62 maps to encoding[0]
    //    63 maps to encoding[1]
    if (input[readpos] >= '0' && input[readpos] <= '9')
      block[readpos % 4] = (char)(input[readpos] - 48 + 52);
    else if (input[readpos] >= 'a' && input[readpos] <= 'z')
      block[readpos % 4] = (char)(input[readpos] - 71);
    else if (input[readpos] >= 'A' && input[readpos] <= 'Z')
      block[readpos % 4] = (char)(input[readpos] - 65);
    else if (input[readpos] == encoding[0])
      block[readpos % 4] = 62;
    else if (input[readpos] == encoding[1])
      block[readpos % 4] = 63;

    // padding or '\0' characters also mark end of input
    else if (input[readpos] == encoding[2])
      break;
    else if (input[readpos] == '\0')
      break;
    else {
      //	(assert(0)); //bad input data
      if (outlen)
        *outlen = 0;
      output[0] = '\0';
      return; // invaid data
    }

    // every 4 bytes, convert QuartToTrip into destination
    if (readpos % 4 == 3) // zero based, so (3%4) means four bytes, 0-1-2-3
    {
      QuartToTrip(block, &output[writepos], 4);
      writepos += 3;
    }
    readpos++;
  }

  // Convert any leftover characters in block
  if ((readpos != 0) && (readpos % 4 != 0)) {
    // fill block with pad (required for QuartToTrip)
    memset(&block[readpos % 4], encoding[2], (unsigned int)4 - (readpos % 4));
    QuartToTrip(block, &output[writepos], readpos % 4);

    // output bytes depend on the number of non-pad input bytes
    if (readpos % 4 == 3)
      writepos += 2;
    else
      writepos += 1;
  }

  if (outlen)
    *outlen = writepos;

  GSI_UNUSED(holdin);
}

void B64Encode(const char* input, char* output, int inlen, int encodingType) {
  const char* encoding;
  char* holdout = output;
  char* lastchar;
  int todo = inlen;

  // 10-31-2004 : Added by Saad Nader
  // now supports URL safe encoding
  ////////////////////////////////////////////////
  switch (encodingType) {
  case 1:
    encoding = alternateEncoding;
    break;
  case 2:
    encoding = urlSafeEncodeing;
    break;
  default:
    encoding = defaultEncoding;
  }

  // assume interval of 3
  while (todo > 0) {
    TripToQuart(input, output, min(todo, 3));
    output += 4;
    input += 3;
    todo -= 3;
  }
  lastchar = output;
  if (inlen % 3 == 1)
    lastchar -= 2;
  else if (inlen % 3 == 2)
    lastchar -= 1;
  *output = 0; // null terminate!
  while (output > holdout) {
    output--;
    if (output >= lastchar) // pad the end
      *output = encoding[2];
    else if (*output <= 25)
      *output = (char)(*output + 65);
    else if (*output <= 51)
      *output = (char)(*output + 71);
    else if (*output <= 61)
      *output = (char)(*output + 48 - 52);
    else if (*output == 62)
      *output = encoding[0];
    else if (*output == 63)
      *output = encoding[1];
  }
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
// Copies a string with a limit. The name is that of the public decompilation of the European version, not proven.
int gsiSafeStrcpyA(char* dest, const char* src, int size) {
  gsi_u32 len = strlen(src);

  if (len > size - 1)
    len = size - 1;

  memcpy(dest, src, len);
  dest[len] = '\0';

  return len;
}
