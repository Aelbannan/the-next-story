/*
GameSpy GT2 SDK: message filters.

The game never adds a filter, so the linker of the console left these functions
out. They are written after the descriptions in gt2.h.
*/

#include "gt2Filter.h"
#include "gt2Callback.h"
#include "gt2Connection.h"
#include "gt2Message.h"
#include "gt2Utility.h"

// Compares two elements of an array of callbacks
static int GS_STATIC_CALLBACK gti2SendFiltersCompare(const void* elem1,
                                                     const void* elem2) {
  return *(const gt2SendFilterCallback*)elem1 !=
         *(const gt2SendFilterCallback*)elem2;
}

static int GS_STATIC_CALLBACK gti2ReceiveFiltersCompare(const void* elem1,
                                                        const void* elem2) {
  return *(const gt2ReceiveFilterCallback*)elem1 !=
         *(const gt2ReceiveFilterCallback*)elem2;
}

// Adds a callback and tells whether there was memory for it
static GT2Bool gti2AddFilter(DArray filters, const void* callback) {
  int len = ArrayLength(filters);

  ArrayAppend(filters, callback);
  return ArrayLength(filters) == len + 1 ? GT2True : GT2False;
}

// Removes a callback, or all of them if there is none given
static void gti2RemoveFilter(DArray filters, const void* callback,
                             ArrayCompareFn compare) {
  int index;

  if (!callback) {
    ArrayClear(filters);
    return;
  }

  index = ArraySearch(filters, callback, compare, 0, 0);
  if (index != NOT_FOUND)
    ArrayDeleteAt(filters, index);
}

GT2Bool gti2AddSendFilter(GT2Connection connection,
                          gt2SendFilterCallback callback) {
  if (!callback)
    return GT2False;

  return gti2AddFilter(connection->sendFilters, &callback);
}

void gti2RemoveSendFilter(GT2Connection connection,
                          gt2SendFilterCallback callback) {
  gti2RemoveFilter(connection->sendFilters, callback ? &callback : NULL,
                   gti2SendFiltersCompare);
}

GT2Bool gti2FilteredSend(GT2Connection connection, int filterID,
                         const GT2Byte* message, int len, GT2Bool reliable) {
  // a filter may answer after the connection has ended
  if (connection->state != GTI2Connected)
    return GT2True;

  // the filter may leave the length to us
  gti2MessageCheck(&message, &len);

  // the next filter, or the message is through
  if (++filterID < ArrayLength(connection->sendFilters))
    return gti2SendFilterCallback(connection, filterID, message, len, reliable);

  return gti2Send(connection, message, len, reliable);
}

GT2Bool gti2AddReceiveFilter(GT2Connection connection,
                             gt2ReceiveFilterCallback callback) {
  if (!callback)
    return GT2False;

  return gti2AddFilter(connection->receiveFilters, &callback);
}

void gti2RemoveReceiveFilter(GT2Connection connection,
                             gt2ReceiveFilterCallback callback) {
  gti2RemoveFilter(connection->receiveFilters, callback ? &callback : NULL,
                   gti2ReceiveFiltersCompare);
}

GT2Bool gti2FilteredReceive(GT2Connection connection, int filterID,
                            GT2Byte* message, int len, GT2Bool reliable) {
  // a filter may answer after the connection has ended
  if ((connection->state != GTI2Connected) &&
      (connection->state != GTI2Closing))
    return GT2True;

  // the next filter, or the message is through
  if (++filterID < ArrayLength(connection->receiveFilters))
    return gti2ReceiveFilterCallback(connection, filterID, message, len,
                                     reliable);

  return gti2ReceivedCallback(connection, message, len, reliable);
}
