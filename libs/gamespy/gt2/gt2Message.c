/*
GameSpy GT2 SDK
Dan "Mr. Pants" Schoenblum
dan@gamespy.com

Copyright 2002 GameSpy Industries, Inc

devsupport@gamespy.com
*/

#include "gt2Message.h"
#include "gt2Auth.h"
#include "gt2Buffer.h"
#include "gt2Callback.h"
#include "gt2Connection.h"
#include "gt2Socket.h"
#include "gt2Utility.h"

// a reliable message starts with
// <magic-string> <type> <serial-number> <expected-serial-number>
#define GTI2_RELIABLE_HEADER_LEN (GTI2_MAGIC_STRING_LEN + 1 + 2 + 2)
// an unreliable message starts with
// <magic-string> <type>
#define GTI2_UNRELIABLE_HEADER_LEN (GTI2_MAGIC_STRING_LEN + 1)

// identifies pings sent by GT2
#define GTI2_PING_STRING "time"
#define GTI2_PING_STRING_LEN 4

static unsigned short gti2UShortFromBuffer(const GT2Byte* buffer, int pos) {
  return (unsigned short)((buffer[pos] << 8) | buffer[pos + 1]);
}

static void gti2UShortToBuffer(GT2Byte* buffer, int pos, unsigned short s) {
  buffer[pos++] = (GT2Byte)((s >> 8) & 0xFF);
  buffer[pos] = (GT2Byte)(s & 0xFF);
}

static int gti2SNDiff(unsigned short SN1, unsigned short SN2) {
  return (short)(SN1 - SN2);
}

static GT2Bool gti2ConnectionError(GT2Connection connection, GT2Result result,
                                   GT2CloseReason reason) {
  // check if we're still negotiating
  if (connection->state < GTI2Connected) {
    // check if we're the initiator
    if (connection->initiated) {
      // mark the connection as closed
      gti2ConnectionClosed(connection);

      // call the connected callback
      if (!gti2ConnectedCallback(connection, result, NULL, 0))
        return GT2False;
    } else {
      // don't free it while the app still has to accept or reject it
      if (connection->state == GTI2AwaitingAcceptReject)
        connection->freeAtAcceptReject = GT2True;

      // mark the connection as closed
      gti2ConnectionClosed(connection);
    }
  } else if (connection->state != GTI2Closed) {
    // mark the connection as closed
    gti2ConnectionClosed(connection);

    // call the closed callback
    if (!gti2ClosedCallback(connection, reason))
      return GT2False;
  }

  return GT2True;
}

static GT2Bool gti2ConnectionCommunicationError(GT2Connection connection) {
  return gti2ConnectionError(connection, GT2NegotiationError,
                             GT2CommunicationError);
}

static GT2Bool gti2ConnectionMemoryError(GT2Connection connection) {
  // let the other side know
  if (!gti2SendClosed(connection))
    return GT2False;

  return gti2ConnectionError(connection, GT2OutOfMemory, GT2NotEnoughMemory);
}

static GT2Bool gti2HandleESN(GT2Connection connection, unsigned short ESN) {
  GTI2OutgoingBufferMessage* message;
  int len;
  int i;
  int shortenBy;

  // get the number of messages waiting to be confirmed
  len = ArrayLength(connection->outgoingBufferMessages);
  if (!len)
    return GT2True;

  // find the first message that has not been confirmed yet
  for (i = 0; i < len; i++) {
    message = (GTI2OutgoingBufferMessage*)ArrayNth(
        connection->outgoingBufferMessages, i);
    if (gti2SNDiff(message->serialNumber, ESN) >= 0)
      break;
  }

  // check if nothing was confirmed
  if (i == 0)
    return GT2True;

  // remove the confirmed messages
  while (i--)
    ArrayDeleteAt(connection->outgoingBufferMessages, i);

  // check if all the messages were confirmed
  len = ArrayLength(connection->outgoingBufferMessages);
  if (!len) {
    connection->outgoingBuffer.len = 0;
    return GT2True;
  }

  // the first message left has to move to the start of the buffer
  message =
      (GTI2OutgoingBufferMessage*)ArrayNth(connection->outgoingBufferMessages, 0);
  shortenBy = message->start;

  // fix the start positions
  for (i = 0; i < len; i++) {
    message = (GTI2OutgoingBufferMessage*)ArrayNth(
        connection->outgoingBufferMessages, i);
    message->start -= shortenBy;
  }

  // move the data
  gti2BufferShorten(&connection->outgoingBuffer, 0, shortenBy);

  return GT2True;
}

static GT2Bool gti2HandleAppReliable(GT2Connection connection, GT2Byte* message,
                                     int len) {
  // check the state
  if ((connection->state != GTI2Connected) &&
      (connection->state != GTI2Closing)) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
  } else {
    // if there are filters, they decide what happens with the message
    if (ArrayLength(connection->receiveFilters)) {
      if (!gti2ReceiveFilterCallback(connection, 0, message, len, GT2True))
        return GT2False;
      return GT2True;
    }

    // give it to the app
    if (!gti2ReceivedCallback(connection, message, len, GT2True))
      return GT2False;
  }

  return GT2True;
}

static GT2Bool gti2HandleClientChallenge(GT2Connection connection,
                                         GT2Byte* message, int len) {
  char response[GTI2_RESPONSE_LEN];
  char challenge[GTI2_CHALLENGE_LEN];

  // check the state
  if (connection->state != GTI2AwaitingClientChallenge) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // check the length
  if (len < GTI2_CHALLENGE_LEN) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // generate the response to the client's challenge
  gti2GetResponse((GT2Byte*)response, message);

  // generate our own challenge
  gti2GetChallenge((GT2Byte*)challenge);

  // generate and store the expected response
  gti2GetResponse((GT2Byte*)connection->response, (GT2Byte*)challenge);

  // send the server challenge
  if (!gti2SendServerChallenge(connection, response, challenge))
    return GT2False;

  // update our state
  connection->state = GTI2AwaitingClientResponse;

  return GT2True;
}

static GT2Bool gti2HandleServerChallenge(GT2Connection connection,
                                         GT2Byte* message, int len) {
  char response[GTI2_RESPONSE_LEN];

  // check the state
  if (connection->state != GTI2AwaitingServerChallenge) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // check the length
  if (len < (GTI2_RESPONSE_LEN + GTI2_CHALLENGE_LEN)) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // check the response to our challenge
  if (!gti2CheckResponse(message, (GT2Byte*)connection->response)) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // generate the response to the server's challenge
  gti2GetResponse((GT2Byte*)response, message + GTI2_RESPONSE_LEN);

  // send the client response, together with the initial message
  if (!gti2SendClientResponse(connection, response, connection->initialMessage,
                              connection->initialMessageLen))
    return GT2False;

  // the initial message is no longer needed
  if (connection->initialMessage) {
    gsifree(connection->initialMessage);
    connection->initialMessage = NULL;
  }

  // update our state
  connection->state = GTI2AwaitingAcceptance;

  return GT2True;
}

static GT2Bool gti2HandleClientResponse(GT2Connection connection,
                                        GT2Byte* message, int len) {
  // check the state
  if (connection->state != GTI2AwaitingClientResponse) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // check the length
  if (len < GTI2_RESPONSE_LEN) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // check the response to our challenge
  if (!gti2CheckResponse(message, (GT2Byte*)connection->response)) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // check if we're still listening
  if (!connection->socket->connectAttemptCallback) {
    // let the other side know
    if (!gti2SendClosed(connection))
      return GT2False;

    // mark the connection as closed
    gti2ConnectionClosed(connection);

    return GT2True;
  }

  // update our state
  connection->state = GTI2AwaitingAcceptReject;

  // call the callback
  if (!gti2ConnectAttemptCallback(
          connection->socket, connection, connection->ip, connection->port,
          (int)(current_time() - connection->challengeTime),
          message + GTI2_RESPONSE_LEN, len - GTI2_RESPONSE_LEN))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleAccept(GT2Connection connection) {
  // check the state
  if (connection->state != GTI2AwaitingAcceptance) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // update our state
  connection->state = GTI2Connected;

  // call the callback
  if (!gti2ConnectedCallback(connection, GT2Success, NULL, 0))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleReject(GT2Connection connection, GT2Byte* message,
                                int len) {
  // check the state
  if (connection->state != GTI2AwaitingAcceptance) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // mark the connection as closed
  gti2ConnectionClosed(connection);

  // let the other side know
  if (!gti2SendClosed(connection))
    return GT2False;

  // call the callback
  if (!gti2ConnectedCallback(connection, GT2Rejected, message, len))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleClose(GT2Connection connection) {
  GT2Bool closing;

  // let the other side know
  if (!gti2SendClosed(connection))
    return GT2False;

  // check if we were the ones who wanted to close it
  closing = (connection->state == GTI2Closing);

  if (!gti2ConnectionError(connection, GT2Rejected,
                           closing ? GT2LocalClose : GT2RemoteClose))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2DeliverReliableMessage(GT2Connection connection,
                                          GTI2MessageType type,
                                          GT2Byte* message, int len) {
  // the next message is now the expected one
  connection->expectedSerialNumber++;

  // check the type
  if (type == GTI2MsgAppReliable) {
    if (!gti2HandleAppReliable(connection, message, len))
      return GT2False;
  } else if (type == GTI2MsgClientChallenge) {
    if (!gti2HandleClientChallenge(connection, message, len))
      return GT2False;
  } else if (type == GTI2MsgServerChallenge) {
    if (!gti2HandleServerChallenge(connection, message, len))
      return GT2False;
  } else if (type == GTI2MsgClientResponse) {
    if (!gti2HandleClientResponse(connection, message, len))
      return GT2False;
  } else if (type == GTI2MsgAccept) {
    if (!gti2HandleAccept(connection))
      return GT2False;
  } else if (type == GTI2MsgReject) {
    if (!gti2HandleReject(connection, message, len))
      return GT2False;
  } else if (type == GTI2MsgClose) {
    if (!gti2HandleClose(connection))
      return GT2False;
  }

  return GT2True;
}

static int GS_STATIC_CALLBACK
gti2IncomingBufferMessageCompare(const void* elem1, const void* elem2) {
  const GTI2IncomingBufferMessage* message1 =
      (const GTI2IncomingBufferMessage*)elem1;
  const GTI2IncomingBufferMessage* message2 =
      (const GTI2IncomingBufferMessage*)elem2;

  return gti2SNDiff(message1->serialNumber, message2->serialNumber);
}

static GT2Bool gti2BufferIncomingMessage(GT2Connection connection,
                                         GTI2MessageType type,
                                         unsigned short SN,
                                         const GT2Byte* message, int len,
                                         GT2Bool* overflow) {
  GTI2IncomingBufferMessage bufferMessage;
  GTI2IncomingBufferMessage* messagePtr;
  int num;
  int i;

  // check if this message is already buffered
  num = ArrayLength(connection->incomingBufferMessages);
  for (i = 0; i < num; i++) {
    messagePtr = (GTI2IncomingBufferMessage*)ArrayNth(
        connection->incomingBufferMessages, i);

    if (messagePtr->serialNumber == SN) {
      *overflow = GT2False;
      return GT2True;
    }

    // the messages are sorted by serial number
    if (gti2SNDiff(messagePtr->serialNumber, SN) > 0)
      break;
  }

  // check if there's enough space
  if (gti2GetBufferFreeSpace(&connection->incomingBuffer) < len) {
    *overflow = GT2True;
    return GT2True;
  }

  // add the message info
  bufferMessage.start = connection->incomingBuffer.len;
  bufferMessage.len = len;
  bufferMessage.type = type;
  bufferMessage.serialNumber = SN;
  ArrayInsertSorted(connection->incomingBufferMessages, &bufferMessage,
                    gti2IncomingBufferMessageCompare);

  // check that it was added
  if ((num + 1) != ArrayLength(connection->incomingBufferMessages)) {
    *overflow = GT2True;
    return GT2True;
  }

  // copy the data
  gti2BufferWriteData(&connection->incomingBuffer, message, len);

  // check if there are messages missing before this one
  if (num == 0) {
    if (!gti2SendNack(connection, connection->expectedSerialNumber,
                      (unsigned short)(SN - 1)))
      return GT2False;
  } else {
    // only if this is now the last message
    messagePtr = (GTI2IncomingBufferMessage*)ArrayNth(
        connection->incomingBufferMessages, num);
    if (messagePtr->serialNumber == SN) {
      unsigned short previousSN;

      messagePtr = (GTI2IncomingBufferMessage*)ArrayNth(
          connection->incomingBufferMessages, num - 1);
      previousSN = messagePtr->serialNumber;
      if ((unsigned short)(SN - previousSN) > 1) {
        if (!gti2SendNack(connection, (unsigned short)(previousSN + 1),
                          (unsigned short)(SN - 1)))
          return GT2False;
      }
    }
  }

  *overflow = GT2False;

  return GT2True;
}

static void gti2RemoveIncomingMessage(GT2Connection connection,
                                      GTI2IncomingBufferMessage* message,
                                      int index) {
  int start = message->start;
  int len = message->len;
  int end = 0;
  int num;
  int i;

  // remove the message info
  ArrayDeleteAt(connection->incomingBufferMessages, index);

  // fix the start positions of the messages behind it
  num = ArrayLength(connection->incomingBufferMessages);
  for (i = 0; i < num; i++) {
    message = (GTI2IncomingBufferMessage*)ArrayNth(
        connection->incomingBufferMessages, i);
    if (message->start > start) {
      message->start -= len;
      end = max(end, message->start + message->len);
    }
  }

  // move the data
  gti2BufferShorten(&connection->incomingBuffer, start, len);
}

static GT2Bool gti2DeliverBufferedMessages(GT2Connection connection) {
  GTI2IncomingBufferMessage* message;
  int i;

  // start over after each delivered message
restart:
  for (i = ArrayLength(connection->incomingBufferMessages) - 1; i >= 0; i--) {
    message = (GTI2IncomingBufferMessage*)ArrayNth(
        connection->incomingBufferMessages, i);

    if (message->serialNumber == connection->expectedSerialNumber) {
      if (!gti2DeliverReliableMessage(
              connection, message->type,
              connection->incomingBuffer.buffer + message->start, message->len))
        return GT2False;

      gti2RemoveIncomingMessage(connection, message, i);

      goto restart;
    }
  }

  return GT2True;
}

static void gti2SetPendingAck(GT2Connection connection) {
  // don't reset the time if there already is a pending ack
  if (connection->pendingAck)
    return;

  connection->pendingAck = GT2True;
  connection->pendingAckTime = current_time();
}

static GT2Bool gti2HandleReliableMessage(GT2Connection connection,
                                         GTI2MessageType type, GT2Byte* message,
                                         int len) {
  unsigned short SN;
  unsigned short ESN;
  GT2Bool overflow;
  int actualLen;
  GT2Byte* actualMessage;
  int headerLen =
      connection->socket->protocolOffset + GTI2_RELIABLE_HEADER_LEN;

  // check the length
  if (len < headerLen) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // get the serial numbers
  SN = gti2UShortFromBuffer(message + connection->socket->protocolOffset,
                            GTI2_MAGIC_STRING_LEN + 1);
  ESN = gti2UShortFromBuffer(message + connection->socket->protocolOffset,
                             GTI2_MAGIC_STRING_LEN + 1 + 2);

  // the app gets the VDP data length in front of its message
  if ((connection->socket->protocolType == GTI2VdpProtocol) &&
      (type == GTI2MsgAppReliable)) {
    message[connection->socket->protocolOffset + 5] = message[0];
    message[connection->socket->protocolOffset + 6] = message[1];
    actualMessage =
        message + (headerLen - connection->socket->protocolOffset);
    actualLen = len - (headerLen - connection->socket->protocolOffset);
  } else {
    actualMessage = message + headerLen;
    actualLen = len - headerLen;
  }

  // handle the messages confirmed by the other side
  if (!gti2HandleESN(connection, ESN))
    return GT2False;

  // check if this is the message we're waiting for
  if (SN == connection->expectedSerialNumber) {
    gti2SetPendingAck(connection);

    if (!gti2DeliverReliableMessage(connection, type, actualMessage, actualLen))
      return GT2False;

    // buffered messages may be ready now
    if (!gti2DeliverBufferedMessages(connection))
      return GT2False;

    return GT2True;
  }

  // check for a message we already got
  if (gti2SNDiff(SN, connection->expectedSerialNumber) < 0) {
    gti2SetPendingAck(connection);
    return GT2True;
  }

  // the message is early
  if (!gti2BufferIncomingMessage(connection, type, SN, actualMessage, actualLen,
                                 &overflow))
    return GT2False;
  if (overflow) {
    if (!gti2ConnectionMemoryError(connection))
      return GT2False;
  }

  return GT2True;
}

static GT2Bool gti2HandleAck(GT2Connection connection, GT2Byte* message,
                             int len) {
  // check the length
  if (len != 2) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  if (!gti2HandleESN(connection, gti2UShortFromBuffer(message, 0)))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleNack(GT2Connection connection, GT2Byte* message,
                              int len) {
  unsigned short SNMin;
  unsigned short SNMax;
  GTI2OutgoingBufferMessage* messagePtr;
  int num;
  int i;

  // check the length
  if (len < 2) {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // get the range of missing messages
  SNMin = gti2UShortFromBuffer(message, 0);
  if (len == 2)
    SNMax = SNMin;
  else if (len == 4)
    SNMax = gti2UShortFromBuffer(message, 2);
  else {
    if (!gti2ConnectionCommunicationError(connection))
      return GT2False;
    return GT2True;
  }

  // resend the messages in the range
  num = ArrayLength(connection->outgoingBufferMessages);
  for (i = 0; i < num; i++) {
    messagePtr = (GTI2OutgoingBufferMessage*)ArrayNth(
        connection->outgoingBufferMessages, i);

    if ((gti2SNDiff(messagePtr->serialNumber, SNMin) >= 0) &&
        (gti2SNDiff(messagePtr->serialNumber, SNMax) <= 0)) {
      if (!gti2ResendMessage(connection, messagePtr))
        return GT2False;
    }
  }

  return GT2True;
}

static GT2Bool gti2HandlePong(GT2Connection connection, GT2Byte* message,
                              int len) {
  gsi_time startTime;

  // we don't care about pongs without a callback
  if (!connection->callbacks.ping)
    return GT2True;

  // check that it's one of ours
  if (len != (GTI2_PING_STRING_LEN + sizeof(gsi_time)))
    return GT2True;
  if (memcmp(message, GTI2_PING_STRING, GTI2_PING_STRING_LEN) != 0)
    return GT2True;

  // get the time the ping was sent
  memcpy(&startTime, message + GTI2_PING_STRING_LEN, sizeof(gsi_time));

  // call the callback
  if (!gti2PingCallback(connection, (int)(current_time() - startTime)))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleClosed(GT2Connection connection) {
  GT2Bool closing;

  // check if we already know
  if (connection->state == GTI2Closed)
    return GT2True;

  // check if we were the ones who wanted to close it
  closing = (connection->state == GTI2Closing);

  if (!gti2ConnectionError(connection, GT2Rejected,
                           closing ? GT2LocalClose : GT2RemoteClose))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleUnreliableMessage(GT2Connection connection,
                                           GTI2MessageType type,
                                           GT2Byte* message, int len) {
  int headerLen =
      connection->socket->protocolOffset + GTI2_UNRELIABLE_HEADER_LEN;
  GT2Byte* actualMessage = message + headerLen;
  int actualLen = len - headerLen;

  // check the type
  if (type == GTI2MsgAck) {
    if (!gti2HandleAck(connection, actualMessage, actualLen))
      return GT2False;
  } else if (type == GTI2MsgNack) {
    if (!gti2HandleNack(connection, actualMessage, actualLen))
      return GT2False;
  } else if (type == GTI2MsgPing) {
    // send it back as a pong
    if (!gti2SendPong(connection, message, len))
      return GT2False;
  } else if (type == GTI2MsgPong) {
    if (!gti2HandlePong(connection, actualMessage, actualLen))
      return GT2False;
  } else if (type == GTI2MsgClosed) {
    if (!gti2HandleClosed(connection))
      return GT2False;
  }

  return GT2True;
}

static GT2Bool gti2HandleAppUnreliable(GT2Connection connection,
                                       GT2Byte* message, int len) {
  // check the state
  if ((connection->state != GTI2Connected) &&
      (connection->state != GTI2Closing))
    return GT2True;

  // if there are filters, they decide what happens with the message
  if (ArrayLength(connection->receiveFilters)) {
    if (!gti2ReceiveFilterCallback(connection, 0, message, len, GT2False))
      return GT2False;
    return GT2True;
  }

  // give it to the app
  if (!gti2ReceivedCallback(connection, message, len, GT2False))
    return GT2False;

  return GT2True;
}

static GT2Bool gti2HandleMessage(GT2Socket socket, GT2Byte* message, int len,
                                 unsigned int ip, unsigned short port) {
  GT2Connection connection;
  GT2Result result;
  GTI2MessageType type;
  GT2Bool isMagic;
  GT2Bool handled;
  int actualLen;
  GT2Byte* actualMessage;

  // the VDP data length is not part of the message
  actualMessage = message + socket->protocolOffset;
  actualLen = len - socket->protocolOffset;

  // find the connection for this address
  connection = gti2SocketFindConnection(socket, ip, port);

  // let the dump handle this
  if (socket->receiveDumpCallback) {
    if (!gti2DumpCallback(socket, connection, ip, port, GT2False, message, len,
                          GT2False))
      return GT2False;
  }

  // check for the magic string
  isMagic = GT2False;
  if ((actualLen > GTI2_MAGIC_STRING_LEN) &&
      (memcmp(actualMessage, GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN) == 0))
    isMagic = GT2True;

  // check if there is no connection
  if (!connection) {
    // let the app have a look at it
    if (!gti2UnrecognizedMessageCallback(socket, ip, port, message, len,
                                         &handled))
      return GT2False;
    if (handled)
      return GT2True;

    // only a client challenge can start a new connection
    if (!isMagic ||
        (actualMessage[GTI2_MAGIC_STRING_LEN] != GTI2MsgClientChallenge)) {
      // don't answer a closed message with another one
      if (!isMagic || (actualMessage[GTI2_MAGIC_STRING_LEN] != GTI2MsgClosed)) {
        if (!gti2SendClosedOnSocket(socket, ip, port))
          return GT2False;
      }
      return GT2True;
    }

    // check if we're listening
    if (!socket->connectAttemptCallback)
      return GT2True;

    // create a new connection
    result = gti2NewIncomingConnection(socket, &connection, ip, port);
    if (result != GT2Success) {
      if (result != GT2DuplicateAddress) {
        if (!gti2SendClosedOnSocket(socket, ip, port))
          return GT2False;
      }
      return GT2True;
    }
  }

  // check if the connection is closed
  if (connection->state == GTI2Closed) {
    // don't answer a closed message with another one
    if (!isMagic || (actualMessage[GTI2_MAGIC_STRING_LEN] != GTI2MsgClosed)) {
      if (!gti2SendClosed(connection))
        return GT2False;
    }
    return GT2True;
  }

  // a repeated magic string marks an unreliable application message
  if (isMagic && (actualLen >= (GTI2_MAGIC_STRING_LEN * 2)) &&
      (memcmp(actualMessage + GTI2_MAGIC_STRING_LEN, GTI2_MAGIC_STRING,
              GTI2_MAGIC_STRING_LEN) == 0)) {
    isMagic = GT2False;

    // skip the first magic string, but keep the start of the message
    message[3] = message[1];
    message[2] = message[0];
    actualMessage += GTI2_MAGIC_STRING_LEN;
    message += GTI2_MAGIC_STRING_LEN;
    len -= GTI2_MAGIC_STRING_LEN;
  }

  // check for an unreliable application message
  if (!isMagic) {
    // check if we're still negotiating
    if (connection->state < GTI2Connected) {
      if (!gti2UnrecognizedMessageCallback(socket, ip, port, message, len,
                                           &handled))
        return GT2False;
    } else {
      if (!gti2HandleAppUnreliable(connection, message, len))
        return GT2False;
    }
    return GT2True;
  }

  // check for a reliable message
  type = (GTI2MessageType)actualMessage[GTI2_MAGIC_STRING_LEN];
  if (type < GTI2NumReliableMessages) {
    if (!gti2HandleReliableMessage(connection, type, message, len))
      return GT2False;
    return GT2True;
  }

  if (!gti2HandleUnreliableMessage(connection, type, message, len))
    return GT2False;

  return GT2True;
}

GT2Bool gti2HandleConnectionReset(GT2Socket socket, unsigned int ip,
                                  unsigned short port) {
  GT2Connection connection;

  // find the connection for this address
  connection = gti2SocketFindConnection(socket, ip, port);

  // let the dump handle this
  if (socket->receiveDumpCallback) {
    if (!gti2DumpCallback(socket, connection, ip, port, GT2True, NULL, 0,
                          GT2False))
      return GT2False;
  }

  // check if there is no connection
  if (!connection)
    return GT2True;

  // while we're still trying to reach the server, keep trying until the timeout
  if (connection->state == GTI2AwaitingServerChallenge) {
    if (!connection->timeout ||
        ((current_time() - connection->startTime) < connection->timeout))
      return GT2True;

    if (!gti2ConnectionError(connection, GT2TimedOut, GT2RemoteClose))
      return GT2False;
  } else {
    if (!gti2ConnectionError(connection, GT2Rejected, GT2RemoteClose))
      return GT2False;
  }

  return GT2True;
}

GT2Bool gti2HandleHostUnreachable(GT2Socket socket, unsigned int ip,
                                  unsigned short port, GT2Bool send) {
  GT2Connection connection;

  // find the connection for this address
  connection = gti2SocketFindConnection(socket, ip, port);

  // let the dump handle this
  if (socket->receiveDumpCallback) {
    if (!gti2DumpCallback(socket, connection, ip, port, GT2True, NULL, 0, send))
      return GT2False;
  }

  // check if there is no connection
  if (!connection)
    return GT2True;

  if (!gti2ConnectionError(connection, GT2TimedOut, GT2RemoteClose))
    return GT2False;

  return GT2True;
}

GT2Bool gti2ReceiveMessages(GT2Socket socket) {
  int rcode;
  SOCKADDR_IN address;
  int addressLen;
  // too large for the stack
  static char buffer[GTI2_STACK_RECV_BUFFER_SIZE];

  // check for messages
  while (CanReceiveOnSocket(socket->socket)) {
    // get the message
    addressLen = sizeof(SOCKADDR_IN);
    rcode = recvfrom(socket->socket, buffer, GTI2_STACK_RECV_BUFFER_SIZE, 0,
                     (SOCKADDR*)&address, &addressLen);

    if (gsiSocketIsError(rcode)) {
      rcode = GOAGetLastError(socket->socket);
      if (rcode == WSAECONNRESET) {
        // handle the reset
        if (!gti2HandleConnectionReset(socket, address.sin_addr.s_addr,
                                       ntohs(address.sin_port)))
          return GT2False;
      } else if (rcode == WSAEHOSTUNREACH) {
        if (!gti2HandleHostUnreachable(socket, address.sin_addr.s_addr,
                                       ntohs(address.sin_port), GT2False))
          return GT2False;
      } else if (rcode != WSAEMSGSIZE) {
        // fatal socket error
        gti2SocketError(socket);
        return GT2False;
      }
    } else {
      // handle the message
      if (!gti2HandleMessage(socket, (GT2Byte*)buffer, rcode,
                             address.sin_addr.s_addr, ntohs(address.sin_port)))
        return GT2False;
    }
  }

  return GT2True;
}

static GT2Bool gti2StoreOutgoingMessageInfo(GT2Connection connection,
                                            unsigned short SN, int len) {
  GTI2OutgoingBufferMessage message;
  int num;

  // fill in the info
  memset(&message, 0, sizeof(GTI2OutgoingBufferMessage));
  message.start = connection->outgoingBuffer.len;
  message.len = len;
  message.serialNumber = SN;
  message.lastSend = current_time();

  // add it to the list
  num = ArrayLength(connection->outgoingBufferMessages);
  ArrayAppend(connection->outgoingBufferMessages, &message);

  // check that it was added
  return (ArrayLength(connection->outgoingBufferMessages) == (num + 1));
}

static GT2Bool gti2BeginReliableMessage(GT2Connection connection,
                                        GTI2MessageType type, int len,
                                        GT2Bool* overflow) {
  // the VDP data length does not include itself
  unsigned short vdpDataLength =
      (unsigned short)(len - connection->socket->protocolOffset);

  // check if there's enough space
  if (gti2GetBufferFreeSpace(&connection->outgoingBuffer) < len) {
    if (!gti2ConnectionMemoryError(connection))
      return GT2False;

    *overflow = GT2True;
    return GT2True;
  }

  // store the info needed to resend the message
  if (!gti2StoreOutgoingMessageInfo(connection, connection->serialNumber,
                                    len)) {
    if (!gti2ConnectionMemoryError(connection))
      return GT2False;

    *overflow = GT2True;
    return GT2True;
  }

  // write the header
  if (connection->socket->protocolType == GTI2VdpProtocol)
    gti2BufferWriteData(&connection->outgoingBuffer,
                        (const GT2Byte*)&vdpDataLength,
                        connection->socket->protocolOffset);
  gti2BufferWriteData(&connection->outgoingBuffer,
                      (const GT2Byte*)GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN);
  gti2BufferWriteByte(&connection->outgoingBuffer, (GT2Byte)type);
  gti2BufferWriteUShort(&connection->outgoingBuffer,
                        connection->serialNumber++);
  gti2BufferWriteUShort(&connection->outgoingBuffer,
                        connection->expectedSerialNumber);

  *overflow = GT2False;

  return GT2True;
}

static GT2Bool gti2EndReliableMessage(GT2Connection connection) {
  GTI2OutgoingBufferMessage* message;

  // the message is the last one in the list
  message = (GTI2OutgoingBufferMessage*)ArrayNth(
      connection->outgoingBufferMessages,
      ArrayLength(connection->outgoingBufferMessages) - 1);

  // send it
  if (!gti2ConnectionSendData(connection,
                              connection->outgoingBuffer.buffer +
                                  message->start,
                              message->len))
    return GT2False;

  // the expected serial number in the header works as an ack
  connection->pendingAck = GT2False;

  return GT2True;
}

GT2Bool gti2SendAppReliable(GT2Connection connection, const GT2Byte* message,
                            int len) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgAppReliable,
                                GTI2_RELIABLE_HEADER_LEN + len, &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // fill in the data
  gti2BufferWriteData(&connection->outgoingBuffer, message, len);

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendClientChallenge(GT2Connection connection,
                                const char challenge[GTI2_CHALLENGE_LEN]) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgClientChallenge,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN +
                                    GTI2_CHALLENGE_LEN,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // fill in the data
  gti2BufferWriteData(&connection->outgoingBuffer, (const GT2Byte*)challenge,
                      GTI2_CHALLENGE_LEN);

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendServerChallenge(GT2Connection connection,
                                const char response[GTI2_RESPONSE_LEN],
                                const char challenge[GTI2_CHALLENGE_LEN]) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgServerChallenge,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN +
                                    GTI2_RESPONSE_LEN + GTI2_CHALLENGE_LEN,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // fill in the data
  gti2BufferWriteData(&connection->outgoingBuffer, (const GT2Byte*)response,
                      GTI2_RESPONSE_LEN);
  gti2BufferWriteData(&connection->outgoingBuffer, (const GT2Byte*)challenge,
                      GTI2_CHALLENGE_LEN);

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  // the latency is measured from here
  connection->challengeTime = connection->lastSend;

  return GT2True;
}

GT2Bool gti2SendClientResponse(GT2Connection connection,
                               const char response[GTI2_RESPONSE_LEN],
                               const char* message, int len) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgClientResponse,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN +
                                    GTI2_RESPONSE_LEN + len,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // fill in the data
  gti2BufferWriteData(&connection->outgoingBuffer, (const GT2Byte*)response,
                      GTI2_RESPONSE_LEN);
  gti2BufferWriteData(&connection->outgoingBuffer, (const GT2Byte*)message,
                      len);

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendAccept(GT2Connection connection) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgAccept,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendReject(GT2Connection connection, const GT2Byte* message,
                       int len) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgReject,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN + len,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // fill in the data
  gti2BufferWriteData(&connection->outgoingBuffer, message, len);

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendClose(GT2Connection connection) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgClose,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendKeepAlive(GT2Connection connection) {
  GT2Bool overflow;

  // start the message
  if (!gti2BeginReliableMessage(connection, GTI2MsgKeepAlive,
                                connection->socket->protocolOffset +
                                    GTI2_RELIABLE_HEADER_LEN,
                                &overflow))
    return GT2False;
  if (overflow)
    return GT2True;

  // send it
  if (!gti2EndReliableMessage(connection))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendAppUnreliable(GT2Connection connection, const GT2Byte* message,
                              int len) {
  int totalLen;
  GT2Byte* start;

  // check if the message starts with the magic string
  if ((len < GTI2_MAGIC_STRING_LEN) ||
      (memcmp(message + connection->socket->protocolOffset, GTI2_MAGIC_STRING,
              GTI2_MAGIC_STRING_LEN) != 0)) {
    // it doesn't, so send it as it is
    if (!gti2ConnectionSendData(connection, message, len))
      return GT2False;
    return GT2True;
  }

  // the magic string has to be repeated
  totalLen = GTI2_MAGIC_STRING_LEN + len;

  // check if there's enough space
  if (gti2GetBufferFreeSpace(&connection->outgoingBuffer) < totalLen)
    return GT2True;

  // put the message together at the end of the outgoing buffer
  start = connection->outgoingBuffer.buffer + connection->outgoingBuffer.len;
  if (connection->socket->protocolType == GTI2VdpProtocol)
    gti2BufferWriteData(&connection->outgoingBuffer, message, 2);
  gti2BufferWriteData(&connection->outgoingBuffer,
                      (const GT2Byte*)GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN);
  gti2BufferWriteData(&connection->outgoingBuffer,
                      message + connection->socket->protocolOffset,
                      len - connection->socket->protocolOffset);

  // send it
  if (!gti2ConnectionSendData(connection, start, totalLen))
    return GT2False;

  // it doesn't have to stay in the buffer
  gti2BufferShorten(&connection->outgoingBuffer, -1, totalLen);

  return GT2True;
}

GT2Bool gti2SendAck(GT2Connection connection) {
  GT2Byte buffer[MAX_PROTOCOL_OFFSET + GTI2_UNRELIABLE_HEADER_LEN + 2];
  int pos = 0;

  // add the VDP data length
  if (connection->socket->protocolType == GTI2VdpProtocol) {
    unsigned short vdpDataLength = GTI2_UNRELIABLE_HEADER_LEN + 2;
    memcpy(buffer, &vdpDataLength, sizeof(vdpDataLength));
    pos += 2;
  }

  // fill in the message
  memcpy(buffer + pos, GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN);
  pos += GTI2_MAGIC_STRING_LEN;
  buffer[pos++] = GTI2MsgAck;
  gti2UShortToBuffer(buffer, pos, connection->expectedSerialNumber);
  pos += 2;

  // send it
  if (!gti2ConnectionSendData(connection, buffer, pos))
    return GT2False;

  // nothing is pending anymore
  connection->pendingAck = GT2False;

  return GT2True;
}

GT2Bool gti2SendNack(GT2Connection connection, unsigned short SNMin,
                     unsigned short SNMax) {
  GT2Byte buffer[MAX_PROTOCOL_OFFSET + GTI2_UNRELIABLE_HEADER_LEN + 2 + 2];
  int pos = 0;

  // add the VDP data length
  if (connection->socket->protocolType == GTI2VdpProtocol) {
    unsigned short vdpDataLength = GTI2_UNRELIABLE_HEADER_LEN + 2 + 2;
    memcpy(buffer, &vdpDataLength, sizeof(vdpDataLength));
    pos += 2;
  }

  // fill in the message
  memcpy(buffer + pos, GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN);
  pos += GTI2_MAGIC_STRING_LEN;
  buffer[pos++] = GTI2MsgNack;
  gti2UShortToBuffer(buffer, pos, SNMin);
  pos += 2;

  // a single missing message is sent as one number
  if (SNMin != SNMax) {
    gti2UShortToBuffer(buffer, pos, SNMax);
    pos += 2;
  }

  // send it
  if (!gti2ConnectionSendData(connection, buffer, pos))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendPing(GT2Connection connection) {
  GT2Byte buffer[MAX_PROTOCOL_OFFSET + GTI2_UNRELIABLE_HEADER_LEN +
                 GTI2_PING_STRING_LEN + sizeof(gsi_time)];
  int pos = 0;
  gsi_time now;

  // add the VDP data length
  if (connection->socket->protocolType == GTI2VdpProtocol) {
    unsigned short vdpDataLength = GTI2_UNRELIABLE_HEADER_LEN +
                                   GTI2_PING_STRING_LEN + sizeof(gsi_time);
    memcpy(buffer, &vdpDataLength, sizeof(vdpDataLength));
    pos += 2;
  }

  // fill in the message
  memcpy(buffer + pos, GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN);
  pos += GTI2_MAGIC_STRING_LEN;
  buffer[pos++] = GTI2MsgPing;
  memcpy(buffer + pos, GTI2_PING_STRING, GTI2_PING_STRING_LEN);
  pos += GTI2_PING_STRING_LEN;
  now = current_time();
  memcpy(buffer + pos, &now, sizeof(gsi_time));
  pos += sizeof(gsi_time);

  // send it
  if (!gti2ConnectionSendData(connection, buffer, pos))
    return GT2False;

  return GT2True;
}

GT2Bool gti2SendPong(GT2Connection connection, GT2Byte* message, int len) {
  // only the type is different
  message[GTI2_MAGIC_STRING_LEN] = GTI2MsgPong;

  // send it
  return gti2ConnectionSendData(connection, message, len);
}

GT2Bool gti2SendClosed(GT2Connection connection) {
  return gti2SendClosedOnSocket(connection->socket, connection->ip,
                                connection->port);
}

GT2Bool gti2SendClosedOnSocket(GT2Socket socket, unsigned int ip,
                               unsigned short port) {
  GT2Byte buffer[MAX_PROTOCOL_OFFSET + GTI2_UNRELIABLE_HEADER_LEN];
  int pos = 0;

  // add the VDP data length
  if (socket->protocolType == GTI2VdpProtocol) {
    unsigned short vdpDataLength = GTI2_UNRELIABLE_HEADER_LEN;
    memcpy(buffer, &vdpDataLength, sizeof(vdpDataLength));
    pos += 2;
  }

  // fill in the message
  memcpy(buffer + pos, GTI2_MAGIC_STRING, GTI2_MAGIC_STRING_LEN);
  pos += GTI2_MAGIC_STRING_LEN;
  buffer[pos++] = GTI2MsgClosed;

  // send it
  if (!gti2SocketSend(socket, ip, port, buffer, pos))
    return GT2False;

  return GT2True;
}

GT2Bool gti2ResendMessage(GT2Connection connection,
                          GTI2OutgoingBufferMessage* message) {
  GTI2MessageType type;
  int pos;

  // update the expected serial number in the header
  pos = message->start + connection->socket->protocolOffset +
        GTI2_MAGIC_STRING_LEN + 1 + 2;
  gti2UShortToBuffer(connection->outgoingBuffer.buffer, pos,
                     connection->expectedSerialNumber);

  // send it again
  if (!gti2ConnectionSendData(connection,
                              connection->outgoingBuffer.buffer +
                                  message->start,
                              message->len))
    return GT2False;

  // remember when it was sent
  message->lastSend = connection->lastSend;

  // the latency is measured from the last server challenge
  type = (GTI2MessageType)connection->outgoingBuffer.buffer
             [message->start + connection->socket->protocolOffset +
              GTI2_MAGIC_STRING_LEN];
  if (type == GTI2MsgServerChallenge)
    connection->challengeTime = connection->lastSend;

  return GT2True;
}

GT2Bool gti2Send(GT2Connection connection, const GT2Byte* message, int len,
                 GT2Bool reliable) {
  if (reliable)
    return gti2SendAppReliable(connection, message, len);

  return gti2SendAppUnreliable(connection, message, len);
}

GT2Bool gti2WasMessageIDConfirmed(const GT2Connection connection,
                                  GT2MessageID messageID) {
  GTI2OutgoingBufferMessage* message;

  // the messages that are not confirmed yet are kept, the oldest one first
  if (!ArrayLength(connection->outgoingBufferMessages))
    return GT2True;

  message = (GTI2OutgoingBufferMessage*)ArrayNth(
      connection->outgoingBufferMessages, 0);
  return gti2SNDiff(message->serialNumber, messageID) > 0 ? GT2True : GT2False;
}
