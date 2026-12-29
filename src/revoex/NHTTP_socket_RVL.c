// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

#include <revolution/SSL.h>

// 0x8069BEB4: 0 if the socket is still connected
int NHTTPi_SocCheckKeepAlive(int socket) {
    int result = 0;
    char c;

    if (socket == -1) {
        result = -1;
    } else if (SORecv(socket, &c, sizeof(c), 4) != SO_EAGAIN) {
        result = -1;
    }
    return result;
}

// 0x8069BF0C: makes a socket
int NHTTPi_SocOpen(NHTTPRequestInfo* request) {
    int socket = SOSocket2(SO_PF_INET, SO_SOCK_STREAM, 0);
    int receiveSize = 0;
    int sendSize = 0;

    if (request != NULL) {
        receiveSize = request->recvBufferSize;
    }
    if (socket >= 0 && receiveSize != 0) {
        SOSetSockOpt(socket, SO_SOL_SOCKET, SO_SO_RCVBUF, &receiveSize, sizeof(receiveSize));
    }
    if (request != NULL) {
        sendSize = request->sendBufferSize;
    }
    if (socket >= 0 && sendSize != 0) {
        SOSetSockOpt(socket, SO_SOL_SOCKET, SO_SO_SNDBUF, &sendSize, sizeof(sendSize));
    }
    return socket;
}

// 0x8069BFE0
int NHTTPi_SocClose(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket) {
    NHTTPi_lockReqList(mutexInfo);
    if (request->sslId > 0) {
        SSLShutdown(request->sslId);
        request->sslId = -1;
    }
    NHTTPi_unlockReqList(mutexInfo);
    return SOClose(socket);
}

// 0x8069C04C
int NHTTPi_SocConnect(NHTTPBgnEndInfo* info, NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket,
                      u32 address,
                int port) {
    SOSockAddrIn socketAddress;

    socketAddress.len = sizeof(socketAddress);
    socketAddress.family = SO_PF_INET;
    socketAddress.port = SOHtoNs(port);
    socketAddress.addr.addr = address;
    if (SOConnect(socket, &socketAddress) < 0) {
        int result = -1001;

        if (request->cancel) {
            result = -1002;
        }
        return result;
    }
    if (request->secure && !request->proxyEnabled) {
        return NHTTPi_SocSSLConnect(info, mutexInfo, request, socket);
    }
    return 0;
}

// 0x8069C10C: starts the SSL connection
int NHTTPi_SocSSLConnect(NHTTPBgnEndInfo* info, NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket) {
    BOOL isDone = FALSE;

    request->sslId = SSLNew(request->verifyOption, request->host);
    if (info->sslCallback != NULL && request->sslCallbackParam != 0) {
        info->sslCallback(request->sslId, request->sslCallbackParam);
    }
    if (request->clientCertDefault == TRUE) {
        if (SSLSetBuiltinClientCert(request->sslId, request->builtinClientCert) != 0) {
            return -1005;
        }
    } else if (request->clientCertData != NULL && request->privateKeyData != NULL) {
        if (SSLSetClientCert(request->sslId, request->clientCertData, request->clientCertSize, request->privateKeyData,
                        request->privateKeySize) != 0) {
            return -1005;
        }
    }
    if (request->rootCAData != NULL) {
        if (SSLSetRootCA(request->sslId, request->rootCAData, request->rootCASize) != 0) {
            return -1004;
        }
    } else {
        if (SSLSetBuiltinRootCA(request->sslId, request->builtinRootCA) != 0) {
            return -1004;
        }
    }
    if (SSLConnect(request->sslId, socket) < -1) {
        return -1001;
    }
    while (!isDone) {
        NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);
        int result = SSLDoHandshake(request->sslId);

        NHTTPi_SetSSLError(info, result);
        if (connection != NULL) {
            connection->sslError = result;
        }
        switch (result) {
            case 0:
                isDone = TRUE;
                break;
            case -2:
            case -3:
            case -7:
                break;
            default:
                return -1001;
        }
    }
    return 0;
}

// 0x8069C2BC: receives through the buffer of the connection
int NHTTPi_SocRecv_sub(NHTTPConnectionInfo* connection, int socket, char* dst, int size, int flags) {
    char* buffer = connection->recvBuffer;
    int result = 0;

    if (size > 0) {
        if (connection->recvBufferRemaining == 0) {
            int received = SORecv(socket, buffer, sizeof(connection->recvBuffer), flags);

            if (received > 0) {
                connection->recvBufferRemaining = received;
                connection->recvBufferOffset = 0;
            } else {
                return received;
            }
        }
        if (connection->recvBufferRemaining != 0) {
            size = size > connection->recvBufferRemaining ? connection->recvBufferRemaining : size;
            NHTTPi_memcpy(dst, buffer + connection->recvBufferOffset, size);
            connection->recvBufferRemaining -= size;
            if (connection->recvBufferRemaining == 0) {
                NHTTPi_memclr(buffer, sizeof(connection->recvBuffer));
                connection->recvBufferOffset = 0;
            } else {
                connection->recvBufferOffset += size;
            }
            result = size;
        }
    }
    return result;
}

// 0x8069C3C8: receives
int NHTTPi_SocRecv(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket, char* buffer, int size,
                   int flags) {
    int result;

    if (request->sslId > 0) {
        result = SSLRead(request->sslId, buffer, size);
    } else {
        NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);

        if (connection != NULL) {
            result = NHTTPi_SocRecv_sub(connection, socket, buffer, size, flags);
        } else {
            return -1001;
        }
    }
    if (result < 0) {
        if (request->cancel) {
            return -1002;
        }
        if (request->sslId > 0) {
            if (result == -7 || result == -6) {
                return 0;
            }
        } else if (result == SO_ENOTCONN) {
            return 0;
        }
        return -1001;
    }
    return result;
}

// 0x8069C4A4: sends, the data of each call is aligned to 32 bytes
int NHTTPi_SocSend_sub(int socket, const char* data, u32 size, int flags) {
    ALIGN(32) char block[32];
    u32 offset = (u32)((uintptr_t)data % 32);
    u32 length = offset != 0 ? 32 - offset : 0;
    int sent = 0;
    int result;

    NHTTPi_memclr(block, sizeof(block));
    if (length != 0) {
        if (length > size) {
            length = size;
        }
        NHTTPi_memcpy(block, data, length);
        result = SOSend(socket, block, length, flags);
        if (result > 0) {
            sent = result;
            if (result < length) {
                return result;
            }
            data += result;
            size -= result;
        } else {
            return result;
        }
    }
    if ((int)size > 0) {
        length = size & ~31;
        if (length != 0) {
            result = SOSend(socket, data, length, flags);
            if (result > 0) {
                sent += result;
                if (result < length) {
                    return sent;
                }
                data += result;
                size -= result;
            } else if (sent > 0) {
                return sent;
            } else {
                return result;
            }
        }
    }
    if ((int)size > 0) {
        length = size & 31;
        if (length != 0) {
            NHTTPi_memclr(block, sizeof(block));
            NHTTPi_memcpy(block, data, length);
            result = SOSend(socket, block, length, flags);
            if (result > 0) {
                sent += result;
            } else if (sent > 0) {
                return sent;
            } else {
                return result;
            }
        }
    }
    return sent;
}

// 0x8069C63C: sends
int NHTTPi_SocSend(const NHTTPRequestInfo* request, int socket, const char* data, int size, int flags) {
    int result;

    if (request->sslId > 0) {
        result = SSLWrite(request->sslId, data, size);
    } else {
        result = NHTTPi_SocSend_sub(socket, data, size, flags);
    }
    if (result < 0) {
        if (request->cancel) {
            return -1002;
        }
        if (request->sslId > 0) {
            if (result == -7 || result == -6) {
                return 0;
            }
        } else if (result == SO_ENOTCONN) {
            return 0;
        }
        return -1001;
    }
    return result;
}

// 0x8069C6E8: ends the traffic of a socket
void NHTTPi_SocCancel(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket) {
    NHTTPi_lockReqList(mutexInfo);
    if (socket >= 0) {
        SOShutdown(socket, 2);
    }
    NHTTPi_unlockReqList(mutexInfo);
}

// 0x8069C73C: address of a host, 0 if it is not found
u32 NHTTPi_resolveHostname(NHTTPRequestInfo* request, const char* host) {
    u32 address = 0;
    SOAddrInfo* info;

    if (SOGetAddrInfo(host, NULL, NULL, &info) == 0) {
        NHTTPi_memcpy((char*)&address, (char*)&((SOSockAddrIn*)info->addr)->addr, sizeof(address));
        SOFreeAddrInfo(info);
    } else {
        address = 0;
    }
    return address;
}
