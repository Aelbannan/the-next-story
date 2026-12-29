/*
GameSpy GHTTP SDK
Dan "Mr. Pants" Schoenblum
dan@gamespy.com

Copyright 1999-2001 GameSpy Industries, Inc

18002 Skypark Circle
Irvine, California 92614
949.798.4200 (Tel)
949.798.4299 (Fax)
devsupport@gamespy.com
*/

// clang-format off
#include "ghttpMain.h"
#include "ghttpASCII.h"
#include "ghttpConnection.h"
#include "ghttpCallbacks.h"
#include "ghttpProcess.h"
#include "ghttpPost.h"
#include "ghttpCommon.h"
// clang-format on

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
// Ascii versions which must be available even in the unicode build
GHTTPRequest ghttpGetExA(const char* URL, const char* headers, char* buffer,
                         int bufferSize, GHTTPPost post, GHTTPBool throttle,
                         GHTTPBool blocking,
                         ghttpProgressCallback progressCallback,
                         ghttpCompletedCallback completedCallback, void* param);

// Reference count.
///////////////////
static int ghiReferenceCount;

// Called right before callback is called.
// Sets result based on response status code.
/////////////////////////////////////////////
static void ghiHandleStatus(GHIConnection* connection) {
  // Check the status code.
  /////////////////////////
  switch (connection->statusCode / 100) {
  case 1: // Informational.
    return;
  case 2: // Successful.
    return;
  case 3: // Redirection.
    return;
  case 4: // Client Error.
    switch (connection->statusCode) {
    case 401:
      connection->result = GHTTPUnauthorized;
      break;
    case 403:
      connection->result = GHTTPForbidden;
      break;
    case 404:
    case 410:
      connection->result = GHTTPFileNotFound;
      break;
    default:
      connection->result = GHTTPRequestRejected;
      break;
    }
    return;
  case 5: // Internal Server Error.
    connection->result = GHTTPServerError;
    return;
  }
}

// Processes a single connection based on its state.
// Returns true if the connection is finished.
////////////////////////////////////////////////////
static GHTTPBool ghiProcessConnection(GHIConnection* connection) {
  GHTTPBool completed;

  // assert(connection);
  // assert(ghiRequestToConnection(connection->request) == connection);

  // Don't process if already processing this connection.
  // Happens if, for example, ghttpThink is called from a callback.
  /////////////////////////////////////////////////////////////////
  if (connection->processing)
    return GHTTPFalse;

  // We're now processing.
  ////////////////////////
  connection->processing = GHTTPTrue;

  // Process based on state.
  // else-if is not used so that if one ghiDo*()
  // finishes the one after it can start.
  //////////////////////////////////////////////

  if (connection->state == GHTTPSocketInit)
    ghiDoSocketInit(connection);
  if (connection->state == GHTTPHostLookup)
    ghiDoHostLookup(connection);
  if (connection->state == GHTTPLookupPending)
    ghiDoLookupPending(connection);
  if (connection->state == GHTTPConnecting)
    ghiDoConnecting(connection);
  if (connection->state == GHTTPSecuringSession)
    ghiDoSecuringSession(connection);
  if (connection->state == GHTTPSendingRequest)
    ghiDoSendingRequest(connection);
  if (connection->state == GHTTPPosting)
    ghiDoPosting(connection);
  if (connection->state == GHTTPWaiting)
    ghiDoWaiting(connection);
  if (connection->state == GHTTPReceivingStatus)
    ghiDoReceivingStatus(connection);
  if (connection->state == GHTTPReceivingHeaders)
    ghiDoReceivingHeaders(connection);
  if (connection->state == GHTTPReceivingFile)
    ghiDoReceivingFile(connection);

  // Check for a redirect.
  ////////////////////////
  if (connection->redirectURL)
    ghiRedirectConnection(connection);

  // Grab completed before we possibly free it.
  /////////////////////////////////////////////
  completed = connection->completed;

  // Graceful shutdown support.
  // Close connection when there is no more data
  if (connection->result == GHTTPRequestCancelled && !connection->completed &&
      !CanReceiveOnSocket(connection->socket)) {
    connection->completed = GHTTPTrue;
  }

  // Is it finished?
  //////////////////
  if (connection->completed) {
    // Set result based on status code.
    ///////////////////////////////////
    ghiHandleStatus(connection);

    // Close the socket.
    ////////////////////
    if (!ghiCloseConnection(connection)) {
      connection->processing = GHTTPFalse;
      connection->state = GHTTPUnk11;
      return GHTTPFalse;
    }

    // Log buffer data
    ghiLogResponse(connection->getFileBuffer.data,
                   connection->getFileBuffer.len);

    // Call the callback.
    /////////////////////
    ghiCallCompletedCallback(connection);

    // Free it.
    ///////////
    if (!ghiFreeConnectionData(connection)) {
      connection->processing = GHTTPFalse;
      return GHTTPFalse;
    }
  } else {
    // Done processing. This is in the else,
    // because we don't want to set it if the
    // connection has already been freed.
    /////////////////////////////////////////
    connection->processing = GHTTPFalse;
  }

  return completed;
}

void ghttpStartup(void) {
  // This will just return if we haven't created the lock yet.
  ////////////////////////////////////////////////////////////
  ghiLock();

  // One more startup.
  ////////////////////
  ghiReferenceCount++;

  // Check if we are the first.
  /////////////////////////////
  if (ghiReferenceCount == 1) {
    // Create the lock.
    ///////////////////
    ghiCreateLock();

    // Set some defaults.
    /////////////////////
    ghiThrottleBufferSize = GHI_DEFAULT_THROTTLE_BUFFER_SIZE;
    ghiThrottleTimeDelay = GHI_DEFAULT_THROTTLE_TIME_DELAY;
  } else {
    // Unlock the lock.
    ///////////////////
    ghiUnlock();
  }
}

void ghttpCleanup(void) {
  // Lockdown for cleanup.
  ////////////////////////
  ghiLock();

  // One less.
  ////////////
  ghiReferenceCount--;

  // Should we cleanup?
  /////////////////////
  if (!ghiReferenceCount) {
    // Cleanup the connections.
    ///////////////////////////
    ghiCleanupConnections();

    // Cleanup proxy.
    /////////////////
    if (ghiProxyAddress) {
      gsifree(ghiProxyAddress);
      ghiProxyAddress = NULL;
    }

    // Unlock the lock before freeing it.
    /////////////////////////////////////
    ghiUnlock();

    // Free the lock.
    /////////////////
    ghiFreeLock();
  } else {
    // Unlock our lock.
    ///////////////////
    ghiUnlock();
  }
}

GHTTPRequest ghttpGetExA(const char* URL, const char* headers, char* buffer,
                         int bufferSize, GHTTPPost post, GHTTPBool throttle,
                         GHTTPBool blocking,
                         ghttpProgressCallback progressCallback,
                         ghttpCompletedCallback completedCallback,
                         void* param) {
  GHTTPBool bResult;
  GHIConnection* connection;

  // assert(URL && URL[0]);
  // assert(bufferSize >= 0);
  // assert(!buffer || bufferSize);

  // Check args.
  //////////////
  if (!URL || !URL[0])
    return GHTTPInvalidURL;
  if (bufferSize < 0)
    return GHTTPInvalidBufferSize;
  if (buffer && !bufferSize)
    return GHTTPInvalidBufferSize;

  // Startup if it hasn't been done.
  //////////////////////////////////
  if (!ghiReferenceCount)
    ghttpStartup();

  // Get a new connection object.
  ///////////////////////////////
  connection = ghiNewConnection();
  if (!connection)
    return GHTTPInsufficientMemory;

  // Fill in the necessary info.
  //////////////////////////////
  connection->type = GHIGET;
  connection->URL = goastrdup(URL);
  if (!connection->URL) {
    ghiFreeConnection(connection);
    return GHTTPInsufficientMemory;
  }
  if (headers && *headers) {
    connection->sendHeaders = goastrdup(headers);
    if (!connection->sendHeaders) {
      ghiFreeConnection(connection);
      return GHTTPInsufficientMemory;
    }
  }
  connection->post = post;
  connection->blocking = blocking;
  connection->progressCallback = progressCallback;
  connection->completedCallback = completedCallback;
  connection->callbackParam = param;
  connection->throttle = throttle;
  connection->userBufferSupplied = (buffer != NULL) ? GHTTPTrue : GHTTPFalse;
  if (connection->userBufferSupplied)
    bResult = ghiInitFixedBuffer(connection, &connection->getFileBuffer, buffer,
                                 bufferSize);
  else
    bResult = ghiInitBuffer(connection, &connection->getFileBuffer,
                            GET_FILE_BUFFER_INITIAL_SIZE,
                            GET_FILE_BUFFER_INCREMENT_SIZE);
  if (!bResult) {
    ghiFreeConnection(connection);
    return GHTTPUnspecifiedError;
  }

  // Setup the post state if needed.
  //////////////////////////////////
  if (post && !ghiPostInitState(connection)) {
    ghiFreeConnection(connection);
    return GHTTPInvalidPost;
  }

  // Check blocking.
  //////////////////
  if (blocking) {
    // Loop until completed.
    ////////////////////////
    while (!ghiProcessConnection(connection))
      msleep(10);

    // Done.
    ////////
    return 0;
  }

  return connection->request;
}

void ghttpThink(void) {
  // Process all the connections.
  ///////////////////////////////
  ghiEnumConnections(ghiProcessConnection);
}

void ghttpCancelRequest(GHTTPRequest request) {
  GHIConnection* connection;

  // Get the connection object for this request.
  //////////////////////////////////////////////
  connection = ghiRequestToConnection(request);
  if (!connection)
    return;

  // The connection is freed the next time it is processed.
  /////////////////////////////////////////////////////////
  connection->result = GHTTPRequestCancelled;
  connection->state = GHTTPUnk11;
  connection->completed = GHTTPTrue;

  // Close the socket.
  ////////////////////
  ghiCloseConnection(connection);
}

void ghttpSetMaxRecvTime(GHTTPRequest request, gsi_time maxRecvTime) {
  GHIConnection* connection = ghiRequestToConnection(request);
  if (connection == NULL)
    return;

  connection->maxRecvTime = maxRecvTime;
}
