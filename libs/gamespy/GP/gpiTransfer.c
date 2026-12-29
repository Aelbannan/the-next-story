/*
gpiTransfer.c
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
#include <stdio.h>
#include <string.h>

// DEFINES
/////////
#define GPI_TRANSFER_VERSION 1

// FUNCTIONS
///////////
GPResult gpiSendTransferReply(GPConnection* connection,
                              const GPITransferID* transferID, GPIPeer* peer,
                              int result, const char* message) {
  char buffer[32];

  if (!message)
    message = "";

  CHECK_RESULT(gpiPeerStartTransferMessage(connection, peer,
                                           GPI_BM_FILE_SEND_REPLY, transferID));
  sprintf(buffer, "\\version\\%d\\result\\%d", GPI_TRANSFER_VERSION, result);
  CHECK_RESULT(gpiSendOrBufferString(connection, peer, buffer));
  CHECK_RESULT(gpiPeerFinishTransferMessage(connection, peer, message, -1));

  return GP_NO_ERROR;
}

void gpiHandleTransferMessage(GPConnection* connection, GPIPeer* peer, int type,
                              const char* headers, const char* buffer,
                              int len) {
  char value[64];
  GPITransferID transferID;

  // Get the transfer ID.
  ///////////////////////
  if (!gpiValueForKey(headers, "\\xfer\\", value, sizeof(value)))
    return;
  if (sscanf(value, "%d %u %u", &transferID.profileid, &transferID.count,
             &transferID.time) != 3)
    return;

  // Transfers are not supported without files, turn this one down.
  /////////////////////////////////////////////////////////////////
  gpiSendTransferReply(connection, &transferID, peer, GPI_NOT_ACCEPTING, NULL);
}
