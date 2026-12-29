// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// 0x8069BCB4
void NHTTP_DestroyResponse(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* response) {
    NHTTPConnectionInfo* connection;

    while (response->hdrBufBlock_p != NULL) {
        NHTTPi_HDRBUFLIST* next = response->hdrBufBlock_p->next_p;

        NHTTPi_free(response->hdrBufBlock_p);
        response->hdrBufBlock_p = next;
    }
    if (response->allHeader_p != NULL) {
        NHTTPi_free(response->allHeader_p);
    }
    if (response->foundHeader_p != NULL) {
        NHTTPi_free(response->foundHeader_p);
    }
    if (response->freeBuf != NULL) {
        response->freeBuf(response->recvBuf_p, NHTTPi_free, response->param_p);
        response->recvBuf_p = NULL;
        response->recvBufLen = 0;
    }
    connection = NHTTPi_Response2Connection(mutexInfo, response);
    if (connection != NULL) {
        connection->response = NULL;
    }
    NHTTPi_free(response);
}

// 0x8069BD80: finds the value of a header field, returns its length or -1
int NHTTPi_getHeaderValue(const NHTTPResponseInfo* response, const char* name, int* start) {
    int colon;
    int newlineLength = 0;
    int pos = NHTTPi_findNextLineHdrRecvBuf(response, 12, response->headerLen, &colon, &newlineLength);

    while (pos > 0) {
        int next = NHTTPi_findNextLineHdrRecvBuf(response, pos, response->headerLen, &colon, &newlineLength);

        if (colon > 0 && NHTTPi_compareTokenN_HdrRecvBuf(response, pos, colon, name, 0) == 0) {
            if (colon + 1 < response->headerLen) {
                int end = NHTTPi_findNextLineHdrRecvBuf(response, colon + 1, response->headerLen, NULL, &newlineLength);
                int first;

                if (end <= 0) {
                    end = response->headerLen;
                } else if (end < newlineLength) {
                    return -1;
                } else {
                    end -= newlineLength;
                }
                first = NHTTPi_skipSpaceHdrRecvBuf(response, colon + 1, end);
                if (first < 0) {
                    first = end;
                }
                *start = first;
                return end - first;
            }
            return 0;
        }
        pos = next;
    }
    return -1;
}
