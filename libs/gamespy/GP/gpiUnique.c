/*
gpiUnique.c
GameSpy Presence SDK
Dan "Mr. Pants" Schoenblum

Copyright 1999-2007 GameSpy Industries, Inc

devsupport@gamespy.com

***********************************************************************
Please see the GameSpy Presence SDK documentation for more information
**********************************************************************/

// INCLUDES
//////////
#include "gpi.h"
#include <string.h>

// FUNCTIONS
///////////
// Removed by the linker. Reconstructed from the texts at 0x807C41C0-0x807C4208; the name is that
// of the published SDK, the body is modelled on it and not proven.
GPResult gpiRegisterUniqueNick(GPConnection* connection,
                               const char uniquenick[GP_UNIQUENICK_LEN],
                               const char cdkey[GP_CDKEY_LEN], GPEnum blocking,
                               GPCallback callback, void* param) {
  GPIConnection* iconnection = (GPIConnection*)*connection;
  GPIOperation* operation;

  // Add the operation.
  /////////////////////
  CHECK_RESULT(gpiAddOperation(connection, GPI_REGISTER_UNIQUENICK, NULL,
                               &operation, blocking, callback, param));

  // Send a request.
  //////////////////
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\registernick\\\\sesskey\\");
  gpiAppendIntToBuffer(connection, &iconnection->outputBuffer,
                       iconnection->sessKey);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\uniquenick\\");
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          uniquenick);
  if (cdkey) {
    gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                            "\\cdkey\\");
    gpiAppendStringToBuffer(connection, &iconnection->outputBuffer, cdkey);
  }
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\partnerid\\");
  gpiAppendIntToBuffer(connection, &iconnection->outputBuffer,
                       iconnection->partnerID);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\id\\");
  gpiAppendIntToBuffer(connection, &iconnection->outputBuffer,
                       operation->id);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\final\\");

  // Process it if blocking.
  //////////////////////////
  if (blocking)
    CHECK_RESULT(gpiProcess(connection, operation->id));

  return GP_NO_ERROR;
}

GPResult gpiProcessRegisterUniqueNick(GPConnection* connection,
                     GPIOperation* operation, const char* input) {
  GPICallback callback;

  // Check for an error.
  //////////////////////
  if (gpiCheckForError(connection, input, GPITrue))
    return GP_SERVER_ERROR;

  // This should be \rn\.
  ////////////////////////
  if (strncmp(input, "\\rn\\", 4) != 0)
    CallbackFatalError(connection, GP_NETWORK_ERROR, GP_PARSE,
                       "Unexpected data was received from the server.");

  // Call the callback.
  /////////////////////
  callback = operation->callback;
  if (callback.callback != NULL) {
    GPRegisterUniqueNickResponseArg* arg;
    arg = (GPRegisterUniqueNickResponseArg*)gsimalloc(
        sizeof(GPRegisterUniqueNickResponseArg));
    if (arg == NULL)
      Error(connection, GP_MEMORY_ERROR, "Out of memory.");

    arg->result = GP_NO_ERROR;

    CHECK_RESULT(gpiAddCallback(connection, callback, arg, operation, 0));
  }

  // Remove the operation.
  ////////////////////////
  gpiRemoveOperation(connection, operation);

  return GP_NO_ERROR;
}

// Removed by the linker. Reconstructed from the texts at 0x807C4258, 0x807C4274 and 0x807C4280;
// the name is that of the published SDK, the body is modelled on it and not
// proven. The key is encoded as in gpiConnect.c.
GPResult gpiRegisterCdKey(GPConnection* connection,
                          const char cdkey[GP_CDKEY_LEN], GPEnum blocking,
                          GPCallback callback, void* param) {
  GPIConnection* iconnection = (GPIConnection*)*connection;
  GPIOperation* operation;
  char cdkeyxor[GP_CDKEY_LEN];
  char cdkeyenc[GP_CDKEYENC_LEN];
  size_t cdkeylen = strlen(cdkey);
  size_t i;

  // Encrypt the cdkey (xor with random values).
  //////////////////////////////////////////////
  Util_RandSeed((unsigned long)GP_XOR_SEED);
  for (i = 0; i < cdkeylen; i++) {
    // XOR each character with the next rand
    char aRand = (char)Util_RandInt(0, 0xFF);
    cdkeyxor[i] = (char)(cdkey[i] ^ aRand);
  }
  cdkeyxor[i] = '\0';

  // Base 64 it (printable chars only)
  B64Encode(cdkeyxor, cdkeyenc, (int)cdkeylen, 1);

  // Add the operation.
  /////////////////////
  CHECK_RESULT(gpiAddOperation(connection, GPI_REGISTER_CDKEY, NULL, &operation,
                               blocking, callback, param));

  // Send a request.
  //////////////////
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\registercdkey\\\\sesskey\\");
  gpiAppendIntToBuffer(connection, &iconnection->outputBuffer,
                       iconnection->sessKey);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\cdkeyenc\\");
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          cdkeyenc);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\gameid\\");
  gpiAppendIntToBuffer(connection, &iconnection->outputBuffer,
                       iconnection->productID);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\id\\");
  gpiAppendIntToBuffer(connection, &iconnection->outputBuffer,
                       operation->id);
  gpiAppendStringToBuffer(connection, &iconnection->outputBuffer,
                          "\\final\\");

  // Process it if blocking.
  //////////////////////////
  if (blocking)
    CHECK_RESULT(gpiProcess(connection, operation->id));

  return GP_NO_ERROR;
}

GPResult gpiProcessRegisterCdKey(GPConnection* connection,
                     GPIOperation* operation, const char* input) {
  GPICallback callback;

  // Check for an error.
  //////////////////////
  if (gpiCheckForError(connection, input, GPITrue))
    return GP_SERVER_ERROR;

  // This should be \rc\.
  ////////////////////////
  if (strncmp(input, "\\rc\\", 4) != 0)
    CallbackFatalError(connection, GP_NETWORK_ERROR, GP_PARSE,
                       "Unexpected data was received from the server.");

  // Call the callback.
  /////////////////////
  callback = operation->callback;
  if (callback.callback != NULL) {
    GPRegisterCdKeyResponseArg* arg;
    arg = (GPRegisterCdKeyResponseArg*)gsimalloc(
        sizeof(GPRegisterCdKeyResponseArg));
    if (arg == NULL)
      Error(connection, GP_MEMORY_ERROR, "Out of memory.");

    arg->result = GP_NO_ERROR;

    CHECK_RESULT(gpiAddCallback(connection, callback, arg, operation, 0));
  }

  // Remove the operation.
  ////////////////////////
  gpiRemoveOperation(connection, operation);

  return GP_NO_ERROR;
}
