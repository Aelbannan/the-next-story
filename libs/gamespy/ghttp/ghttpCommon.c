/*
GameSpy GHTTP SDK
Dan "Mr. Pants" Schoenblum
dan@gamespy.com

Copyright 1999-2007 GameSpy Industries, Inc

devsupport@gamespy.com
*/

#include "ghttpCommon.h"

// Disable compiler warnings for issues that are unavoidable.
/////////////////////////////////////////////////////////////
#if defined(_MSC_VER) // DevStudio
// Level4, "conditional expression is constant".
// Occurs with use of the MS provided macro FD_SET
#pragma warning(disable : 4127)
#endif // _MSC_VER

// Proxy server.
////////////////
unsigned short ghiProxyPort;
char* ghiProxyAddress;

// Throttle settings.
/////////////////////
int ghiThrottleBufferSize = 125;
gsi_time ghiThrottleTimeDelay = 250;

// Number of connections
/////////////////////
extern int ghiNumConnections;

// Creates the ghttp lock.
//////////////////////////
void ghiCreateLock(void) {}

// Frees the ghttp lock.
////////////////////////
void ghiFreeLock(void) {}

// Locks the ghttp lock.
////////////////////////
void ghiLock(void) {}

// Unlocks the ghttp lock.
//////////////////////////
void ghiUnlock(void) {}

// Reads encrypted data from decodeBuffer
// Appends decrypted data to recvBuffer
// Returns GHTTPFalse if there was a fatal error
////////////////////////////////////////////////
GHTTPBool ghiDecryptReceivedData(struct GHIConnection* connection) {
  // Decrypt data from decodeBuffer to recvBuffer
  GHIEncryptionResult aResult = GHIEncryptionResult_None;

  // data to be decrypted
  char* aReadPos = NULL;
  char* aWritePos = NULL;
  int aReadLen = 0;
  int aWriteLen = 0;

  do {
    // Call the decryption func
    do {
      aReadPos = connection->decodeBuffer.data + connection->decodeBuffer.pos;
      aReadLen = connection->decodeBuffer.len - connection->decodeBuffer.pos;
      aWritePos = connection->recvBuffer.data + connection->recvBuffer.len;
      aWriteLen =
          connection->recvBuffer.size -
          connection->recvBuffer.len; // the amount of room in recvbuffer

      aResult = (connection->encryptor.mDecryptFunc)(
          connection, &connection->encryptor, aReadPos, &aReadLen, aWritePos,
          &aWriteLen);
      if (aResult == GHIEncryptionResult_BufferTooSmall) {
        // Make some more room
        if (GHTTPFalse == ghiResizeBuffer(&connection->recvBuffer,
                                          connection->recvBuffer.sizeIncrement))
          return GHTTPFalse; // error
      } else if (aResult == GHIEncryptionResult_Error) {
        return GHTTPFalse;
      }
    } while (aResult == GHIEncryptionResult_BufferTooSmall && aWriteLen == 0);

    // Adjust GHIBuffer sizes so they account for transfered data
    if (aReadLen > connection->decodeBuffer.len) {
      gsDebugFormat(GSIDebugCat_HTTP, GSIDebugType_Misc, GSIDebugLevel_HotError,
                    "ghiDecryptReceivedData read past the end of "
                    "connection->decodeBuffer! (%d\\%d bytes)\r\n",
                    aReadLen, connection->decodeBuffer.len);
      return GHTTPFalse;
    }

    connection->decodeBuffer.pos += aReadLen;
    connection->recvBuffer.len += aWriteLen;

  } while (aWriteLen > 0);

  // Discard data from the decodedBuffer in chunks
  if (connection->decodeBuffer.pos > 0xFF) {
    int bytesToKeep =
        connection->decodeBuffer.len - connection->decodeBuffer.pos;
    if (bytesToKeep == 0)
      ghiResetBuffer(&connection->decodeBuffer);
    else {
      memmove(connection->decodeBuffer.data,
              connection->decodeBuffer.data + connection->decodeBuffer.pos,
              (size_t)bytesToKeep);
      connection->decodeBuffer.pos = 0;
      connection->decodeBuffer.len = bytesToKeep;
    }
  }

  return GHTTPTrue;
}

// Receive some data.
/////////////////////
GHIRecvResult ghiDoReceive(GHIConnection* connection, char buffer[],
                           int* bufferLen) {
  int rcode;
  int socketError;
  int len;

  // How much to try and receive.
  ///////////////////////////////
  len = (*bufferLen - 1);

  // Are we throttled?
  ////////////////////
  if (connection->throttle) {
    unsigned long now;

    // Don't receive too often.
    ///////////////////////////
    now = current_time();
    if (now < (connection->lastThrottleRecv + ghiThrottleTimeDelay))
      return GHINoData;

    // Update the receive time.
    ///////////////////////////
    connection->lastThrottleRecv = (unsigned int)now;

    // Don't receive too much.
    //////////////////////////
    len = min(len, ghiThrottleBufferSize);
  }

  // Receive some data.
  /////////////////////
  if (connection->encryptor.mEngine != GHTTPEncryptionEngine_None &&
      connection->encryptor.mSessionEstablished == GHTTPTrue &&
      connection->encryptor.mEncryptOnSend == GHTTPTrue) {
    GHIEncryptionResult result;
    int recvLength = len;

    result = ghiEncryptorSslDecryptRecv(connection, &connection->encryptor,
                                        buffer, &recvLength);
    if (result == GHIEncryptionResult_Success) {
      if (recvLength == -1) // nothing could be received now
        return GHINoData;
      else
        rcode = recvLength;
    } else {
      connection->completed = GHTTPTrue;
      connection->result = GHTTPSocketFailed;
      connection->socketError = 0;
      connection->connectionClosed = GHTTPTrue;
      return GHIError;
    }
  } else {
    rcode = recv(connection->socket, buffer, len, 0);

    // There was an error.
    ////////////////////
    if (gsiSocketIsError(rcode)) {
      // Get the error code.
      ////////////////////
      socketError = GOAGetLastError(connection->socket);

      // Check for a closed connection.
      ///////////////////////////////
      if (socketError == WSAENOTCONN) {
        connection->connectionClosed = GHTTPTrue;
        return GHIConnClosed;
      }

      // Check for nothing waiting.
      ///////////////////////////
      if ((socketError == WSAEWOULDBLOCK) || (socketError == WSAEINPROGRESS) ||
          (socketError == WSAETIMEDOUT))
        return GHINoData;

      // There was a real error.
      ////////////////////////
      connection->completed = GHTTPTrue;
      connection->result = GHTTPSocketFailed;
      connection->socketError = socketError;
      connection->connectionClosed = GHTTPTrue;

      return GHIError;
    }
  }

  // The connection was closed.
  /////////////////////////////
  if (rcode == 0) {
    connection->connectionClosed = GHTTPTrue;
    return GHIConnClosed;
  }

  // Cap the buffer.
  //////////////////
  buffer[rcode] = '\0';
  *bufferLen = rcode;

  // gsDebugFormat(GSIDebugCat_HTTP, GSIDebugType_Network,
  // GSIDebugLevel_RawDump,
  //               "Received %d bytes\n", rcode);

  // Notify app.
  //////////////
  return GHIRecvData;
}

int ghiDoSend(struct GHIConnection* connection, const char* buffer, int len) {
  int rcode;

  if (!buffer || !len)
    return 0;

  // Do the send.
  ///////////////
  if (connection->encryptor.mEngine != GHTTPEncryptionEngine_None &&
      connection->encryptor.mSessionEstablished == GHTTPTrue &&
      connection->encryptor.mEncryptOnSend == GHTTPTrue) {
    GHIEncryptionResult result;
    int bytesSent = 0;

    // send through encryption engine
    result = ghiEncryptorSslEncryptSend(connection, &connection->encryptor,
                                        buffer, len, &bytesSent);
    if (result == GHIEncryptionResult_Success) {
      if (bytesSent == -1) // nothing could be sent now
        return -2;
      else
        rcode = bytesSent;
    } else {
      connection->completed = GHTTPTrue;
      connection->result = GHTTPSocketFailed;
      connection->socketError = 0;
      return -1;
    }
  } else {
    // send directly
    rcode = send(connection->socket, buffer, len, 0);

    // Check for an error.
    ////////////////////
    if (gsiSocketIsError(rcode)) {
      int error;

      // Would block just means 0 bytes sent.
      /////////////////////////////////////
      error = GOAGetLastError(connection->socket);
      if ((error == WSAEWOULDBLOCK) || (error == WSAEINPROGRESS) ||
          (error == WSAETIMEDOUT))
        return 0;

      // OK, there was an error.
      ////////////////////////
      connection->completed = GHTTPTrue;
      connection->result = GHTTPSocketFailed;
      connection->socketError = error;

      return -1;
    }
  }

  // Keep track of post data sent.
  ////////////////////////////////
  if (connection->state == GHTTPPosting &&
      !connection->postingState.waitPostContinue)
    connection->postingState.bytesPosted += rcode;

  return rcode;
}

GHITrySendResult ghiTrySendThenBuffer(GHIConnection* connection,
                                      const char* buffer, int len) {
  int rcode = 0;

  if (connection->encryptor.mEngine != GHTTPEncryptionEngine_None &&
      connection->encryptor.mSessionEstablished == GHTTPTrue &&
      connection->encryptor.mEncryptOnBuffer == GHTTPTrue) {
    // Encrypt the data into the send buffer.
    /////////////////////////////////////////
    if (!ghiEncryptDataToBuffer(&connection->sendBuffer, buffer, len))
      return GHITrySendError;

    // Send what we can now.
    ////////////////////////
    if (!ghiSendBufferedData(connection))
      return GHITrySendError;

    // Is there more to send?
    /////////////////////////
    if (connection->sendBuffer.pos >= connection->sendBuffer.len) {
      ghiResetBuffer(&connection->sendBuffer);
      return GHITrySendSent;
    }

    return GHITrySendBuffered;
  }

  // If we already have something buffered, don't send.
  /////////////////////////////////////////////////////
  if (connection->sendBuffer.pos >= connection->sendBuffer.len) {
    // Try and send.
    ////////////////
    rcode = ghiDoSend(connection, buffer, len);
    switch (rcode) {
    case -1: // there was an error
      return GHITrySendError;
    case -2: // nothing could be sent now
      return GHITrySendBuffered;
    }

    // Was it all sent?
    ///////////////////
    if (rcode == len)
      return GHITrySendSent;
  }

  // Buffer whatever wasn't sent.
  ///////////////////////////////
  if (!ghiAppendDataToBuffer(&connection->sendBuffer, buffer + rcode,
                             len - rcode))
    return GHITrySendError;

  return GHITrySendBuffered;
}

// Re-enable previously disabled compiler warnings
///////////////////////////////////////////////////
#if defined(_MSC_VER)
#pragma warning(default : 4127)
#endif // _MSC_VER
