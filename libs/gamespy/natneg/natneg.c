/******
GameSpy NAT Negotiation SDK

Copyright 2002 GameSpy Industries, Inc

devsupport@gamespy.com

******

 Please see the GameSpy NAT Negotiation SDK documentation for more
 information

******/

#include "../common/gsAvailable.h"
#include "../darray.h"
#include "nninternal.h"
#include <stddef.h>

#define MATCHUP1_HOSTNAME "natneg1.gs.nintendowifi.net"
#define MATCHUP2_HOSTNAME "natneg2.gs.nintendowifi.net"
#define MATCHUP3_HOSTNAME "natneg3.gs.nintendowifi.net"
#define MATCHUP_PORT 27901

#define NNINBUF_LEN 512

// times are in milliseconds
#define INIT_RETRY_TIME 500
#define INIT_RETRY_COUNT 10
#define PREINIT_RETRY_TIME 500
#define PREINIT_RETRY_COUNT 10
#define PREINIT_WAIT_TIME 10000
#define PREINIT_WAIT_COUNT 12
#define PING_RETRY_TIME 700
#define PING_RETRY_COUNT 7
#define PARTNER_WAIT_TIME (60 * 1000)
#define REPORT_RETRY_TIME 500
#define REPORT_RETRY_COUNT 4
#define FINISHED_IDLE_TIME 0

typedef struct _NATNegotiator {
  SOCKET gamesocket;
  int cookie;
  int clientindex;
  NegotiateProgressFunc progresscallback;
  NegotiateCompletedFunc completedcallback;
  void* userdata;
  SOCKET negotiateSocket;
  NegotiateState state;
  int initAckRecv[4];
  int retryCount;
  int maxRetryCount;
  unsigned long retryTime;
  unsigned int guessedIP;
  unsigned short guessedPort;
  unsigned char gotRemoteData;
  unsigned char sendGotRemoteData;
  NegotiateResult result;
  SOCKET resultSocket;
  struct sockaddr_in resultAddress;
}* NATNegotiator;

unsigned char NNMagicData[] = {NN_MAGIC_0, NN_MAGIC_1, NN_MAGIC_2,
                               NN_MAGIC_3, NN_MAGIC_4, NN_MAGIC_5};

static DArray negotiateList = NULL;

static unsigned int matchup1ip = 0;
static unsigned int matchup2ip = 0;
static unsigned int matchup3ip = 0;

// NAT detection
static gsi_bool detectionInProgress = gsi_false;
static SOCKET mappingSocket = INVALID_SOCKET;
static SOCKET ertSocket = INVALID_SOCKET;
static NatType natType = unknown;
static NatMappingScheme natMappingScheme = unrecognized;
static int clientID = 0;
static NAT detectedNat;
static gsi_time detectionStartTime;
static NatDetectionResultsFunc detectionResultsCallback;

// overrides for the default hostnames
char* Matchup1Hostname;
char* Matchup2Hostname;
char* Matchup3Hostname;

static NATNegotiator FindNegotiatorForCookie(int cookie) {
  int i;

  if (negotiateList == NULL)
    return NULL;
  for (i = 0; i < ArrayLength(negotiateList); i++) {
    // we do a linear search - perf shouldn't be an issue
    NATNegotiator neg = (NATNegotiator)ArrayNth(negotiateList, i);
    if (neg->cookie == cookie)
      return neg;
  }
  return NULL;
}

static NATNegotiator AddNegotiator(void) {
  struct _NATNegotiator _neg;

  memset(&_neg, 0, sizeof(_neg));

  if (negotiateList == NULL)
    negotiateList = ArrayNew(sizeof(_neg), 4, NULL);
  ArrayAppend(negotiateList, &_neg);
  return (NATNegotiator)ArrayNth(negotiateList, ArrayLength(negotiateList) - 1);
}

static void RemoveNegotiator(NATNegotiator neg) {
  int i;

  for (i = 0; i < ArrayLength(negotiateList); i++) {
    if (neg == (NATNegotiator)ArrayNth(negotiateList, i)) {
      ArrayRemoveAt(negotiateList, i);
      return;
    }
  }
}

void NNFreeNegotiateList() {
  if (negotiateList != NULL) {
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Memory, GSIDebugLevel_Notice,
                  "Freeing negotiate list, contained %d items\n",
                  ArrayLength(negotiateList));
    ArrayFree(negotiateList);
    negotiateList = NULL;
  }
}

static int CheckMagic(char* data) {
  return (memcmp(data, NNMagicData, NATNEG_MAGIC_LEN) == 0);
}

static void SendPacket(SOCKET sock, unsigned int toaddr, unsigned short toport,
                       void* data, int len) {
  struct sockaddr_in saddr;

  saddr.sin_family = AF_INET;
  saddr.sin_port = htons(toport);
  saddr.sin_addr.s_addr = toaddr;
  sendto(sock, (char*)data, len, 0, (struct sockaddr*)&saddr, sizeof(saddr));
}

static unsigned int GetLocalIP(void) {
  int num_local_ips;
  struct hostent* phost;
  struct in_addr* addr;
  unsigned int localip = 0;

  // get the local IP
  phost = getlocalhost();
  if (phost == NULL)
    return 0;
  for (num_local_ips = 0;; num_local_ips++) {
    if (phost->h_addr_list[num_local_ips] == 0)
      break;
    addr = (struct in_addr*)phost->h_addr_list[num_local_ips];
    if (addr->s_addr == htonl(0x7F000001))
      continue;
    localip = addr->s_addr;

    // prefer a private address
    if (IsPrivateIP(addr))
      return localip;
  }
  return localip;
}

static unsigned short GetLocalPort(SOCKET sock) {
  int ret;
  struct sockaddr_in saddr;
  int saddrlen = sizeof(saddr);

  ret = getsockname(sock, (struct sockaddr*)&saddr, &saddrlen);
  if (gsiSocketIsError(ret))
    return 0;
  return saddr.sin_port;
}

static void SendReportPacket(NATNegotiator neg) {
  NatNegPacket p;

  memcpy(p.magic, NNMagicData, NATNEG_MAGIC_LEN);
  p.version = NN_PROTVER;
  p.packettype = NN_REPORT;
  p.cookie = htonl(neg->cookie);
  p.Packet.Report.clientindex = (unsigned char)neg->clientindex;
  p.Packet.Report.negResult =
      (unsigned char)((neg->result == nr_success) ? 1 : 0);
  p.Packet.Report.natType = natType;
  p.Packet.Report.natMappingScheme = natMappingScheme;
  if (strlen(__GSIACGamename) > 0)
    memcpy(p.Packet.Report.gamename, __GSIACGamename,
           sizeof(p.Packet.Report.gamename));

  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Sending report to %s:%d\n",
                inet_ntoa(*(struct in_addr*)&matchup1ip), MATCHUP_PORT);
  SendPacket(neg->negotiateSocket, matchup1ip, MATCHUP_PORT, &p,
             REPORTPACKET_SIZE);
}

static void NegotiateDone(NATNegotiator neg, NegotiateResult result,
                          SOCKET socket, struct sockaddr_in* remoteaddr) {
  // keep the results
  neg->result = result;
  neg->resultSocket = socket;
  if (remoteaddr != NULL)
    memcpy(&neg->resultAddress, remoteaddr, sizeof(neg->resultAddress));

  if ((result == nr_deadbeatpartner) || (result == nr_inittimeout)) {
    // there is nothing to report
    neg->state = ns_finished;
    neg->completedcallback(neg->result, neg->resultSocket, &neg->resultAddress,
                           neg->userdata);
    NNCancel(neg->cookie);
  } else {
    // let the server know
    SendReportPacket(neg);

    neg->state = ns_reportsent;
    neg->retryTime = current_time() + REPORT_RETRY_TIME;
    neg->retryCount = 0;
    neg->maxRetryCount = REPORT_RETRY_COUNT;
    neg->completedcallback(neg->result, neg->resultSocket, &neg->resultAddress,
                           neg->userdata);
  }
}

static int GetClientID(void) {
  if (clientID == 0) {
    Util_RandSeed(current_time());
    clientID = Util_RandInt(1, 0x7FFFFFFF);
  }
  return clientID;
}

static void SendPreinitPacket(NATNegotiator neg) {
  NatNegPacket p;

  memcpy(p.magic, NNMagicData, NATNEG_MAGIC_LEN);
  p.version = NN_PROTVER;
  p.packettype = NN_PREINIT;
  p.cookie = htonl(neg->cookie);
  p.Packet.Preinit.clientindex = (unsigned char)neg->clientindex;
  p.Packet.Preinit.clientID = GetClientID();

  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Sending preinit to %s:%d\n",
                inet_ntoa(*(struct in_addr*)&matchup1ip), MATCHUP_PORT);
  SendPacket(neg->negotiateSocket, matchup1ip, MATCHUP_PORT, &p,
             PREINITPACKET_SIZE);

  if (neg->state == ns_preinitack) {
    // the server knows us, so wait for the other client
    neg->retryTime = current_time() + PREINIT_WAIT_TIME;
    neg->maxRetryCount = PREINIT_WAIT_COUNT;
  } else {
    neg->retryTime = current_time() + PREINIT_RETRY_TIME;
    neg->maxRetryCount = PREINIT_RETRY_COUNT;
    neg->state = ns_preinitsent;
  }
}

static void SendInitPackets(NATNegotiator neg) {
  char buffer[INITPACKET_SIZE + sizeof(__GSIACGamename)];
  NatNegPacket* p = (NatNegPacket*)buffer;
  int packetlen;
  unsigned int localip;
  unsigned short localport;

  memcpy(p->magic, NNMagicData, NATNEG_MAGIC_LEN);
  p->version = NN_PROTVER;
  p->packettype = NN_INIT;
  p->cookie = htonl(neg->cookie);
  p->Packet.Init.clientindex = (unsigned char)neg->clientindex;
  p->Packet.Init.usegameport =
      (unsigned char)((neg->gamesocket == INVALID_SOCKET) ? 0 : 1);

  // ip
  localip = ntohl(GetLocalIP());
  buffer[INITPACKET_ADDRESS_OFFSET] = (char)((localip >> 24) & 0xFF);
  buffer[INITPACKET_ADDRESS_OFFSET + 1] = (char)((localip >> 16) & 0xFF);
  buffer[INITPACKET_ADDRESS_OFFSET + 2] = (char)((localip >> 8) & 0xFF);
  buffer[INITPACKET_ADDRESS_OFFSET + 3] = (char)(localip & 0xFF);

  // port (not known until something was sent)
  buffer[INITPACKET_ADDRESS_OFFSET + 4] = 0;
  buffer[INITPACKET_ADDRESS_OFFSET + 5] = 0;

  // add the gamename to all requests
  strcpy(buffer + INITPACKET_SIZE, __GSIACGamename);
  packetlen = INITPACKET_SIZE + (int)strlen(__GSIACGamename) + 1;

  if (p->Packet.Init.usegameport && !neg->initAckRecv[NN_PT_GP]) {
    p->Packet.Init.porttype = NN_PT_GP;
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                  GSIDebugLevel_Notice, "Sending INIT to %s:%d\n",
                  inet_ntoa(*(struct in_addr*)&matchup1ip), MATCHUP_PORT);
    SendPacket(neg->gamesocket, matchup1ip, MATCHUP_PORT, p, packetlen);
  }

  if (!neg->initAckRecv[NN_PT_NN1]) {
    p->Packet.Init.porttype = NN_PT_NN1;
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                  GSIDebugLevel_Notice, "Sending INIT to %s:%d\n",
                  inet_ntoa(*(struct in_addr*)&matchup1ip), MATCHUP_PORT);
    SendPacket(neg->negotiateSocket, matchup1ip, MATCHUP_PORT, p, packetlen);
  }

  // the socket has a port by now
  localport = ntohs(GetLocalPort(p->Packet.Init.usegameport
                                     ? neg->gamesocket
                                     : neg->negotiateSocket));
  buffer[INITPACKET_ADDRESS_OFFSET + 4] = (char)((localport >> 8) & 0xFF);
  buffer[INITPACKET_ADDRESS_OFFSET + 5] = (char)(localport & 0xFF);

  if (!neg->initAckRecv[NN_PT_NN2]) {
    p->Packet.Init.porttype = NN_PT_NN2;
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                  GSIDebugLevel_Notice, "Sending INIT to %s:%d\n",
                  inet_ntoa(*(struct in_addr*)&matchup2ip), MATCHUP_PORT);
    SendPacket(neg->negotiateSocket, matchup2ip, MATCHUP_PORT, p, packetlen);
  }

  if (!neg->initAckRecv[NN_PT_NN3]) {
    p->Packet.Init.porttype = NN_PT_NN3;
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                  GSIDebugLevel_Notice, "Sending INIT to %s:%d\n",
                  inet_ntoa(*(struct in_addr*)&matchup3ip), MATCHUP_PORT);
    SendPacket(neg->negotiateSocket, matchup3ip, MATCHUP_PORT, p, packetlen);
  }

  neg->state = ns_initsent;
  neg->retryTime = current_time() + INIT_RETRY_TIME;
  neg->maxRetryCount = INIT_RETRY_COUNT;
}

static void SendPingPacket(NATNegotiator neg) {
  NatNegPacket p;

  memcpy(p.magic, NNMagicData, NATNEG_MAGIC_LEN);
  p.version = NN_PROTVER;
  p.packettype = NN_CONNECT_PING;
  p.cookie = htonl(neg->cookie);
  p.Packet.Connect.remoteIP = neg->guessedIP;
  p.Packet.Connect.remotePort = htons(neg->guessedPort);
  p.Packet.Connect.gotyourdata = neg->gotRemoteData;
  p.Packet.Connect.finished =
      (unsigned char)((neg->gotRemoteData && neg->sendGotRemoteData) ? 1 : 0);

  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Sending ping to %s:%d\n",
                inet_ntoa(*(struct in_addr*)&neg->guessedIP),
                neg->guessedPort);
  SendPacket((neg->gamesocket != INVALID_SOCKET) ? neg->gamesocket
                                                 : neg->negotiateSocket,
             neg->guessedIP, neg->guessedPort, &p, CONNECTPACKET_SIZE);

  neg->retryTime = current_time() + PING_RETRY_TIME;
  neg->maxRetryCount = PING_RETRY_COUNT;
}

static gsi_bool NatDetectionThink(SOCKET sock) {
  gsi_bool inProgress = gsi_true;
  gsi_bool success;

  if (sock != INVALID_SOCKET) {
    // give the servers some time to answer
    if ((current_time() - detectionStartTime) < NATIFY_TIMEOUT)
      inProgress = NatifyThink(sock, &detectedNat);
    else
      inProgress = gsi_false;

    if (!inProgress) {
      // let the app know what was found
      success = DetermineNatType(&detectedNat);
      detectionResultsCallback(success, detectedNat);

      // the next reports will have the results
      natType = detectedNat.natType;
      natMappingScheme = detectedNat.mappingScheme;

      if (mappingSocket != INVALID_SOCKET) {
        closesocket(mappingSocket);
        mappingSocket = INVALID_SOCKET;
      }
      if (ertSocket != INVALID_SOCKET) {
        closesocket(ertSocket);
        ertSocket = INVALID_SOCKET;
      }
    }
  }

  return inProgress;
}

static unsigned int NameToIp(const char* name) {
  unsigned int ret;
  struct hostent* hent;

  ret = inet_addr(name);

  if (ret == INADDR_NONE) {
    hent = gethostbyname(name);
    if (!hent)
      return 0;
    ret = *(unsigned int*)hent->h_addr_list[0];
  }

  return ret;
}

static unsigned int ResolveServer(const char* overrideHostname,
                                  const char* defaultHostname) {
  const char* hostname;
  char hostnameBuffer[64];

  if (overrideHostname == NULL) {
    snprintf(hostnameBuffer, sizeof(hostnameBuffer), "%s.%s", __GSIACGamename,
             defaultHostname);
    hostname = hostnameBuffer;
  } else {
    hostname = overrideHostname;
  }

  return NameToIp(hostname);
}

static gsi_bool ResolveServers(void) {
  if (matchup1ip == 0)
    matchup1ip = ResolveServer(Matchup1Hostname, MATCHUP1_HOSTNAME);

  if (matchup2ip == 0)
    matchup2ip = ResolveServer(Matchup2Hostname, MATCHUP2_HOSTNAME);

  if (matchup3ip == 0)
    matchup3ip = ResolveServer(Matchup3Hostname, MATCHUP3_HOSTNAME);

  if ((matchup1ip == 0) || (matchup2ip == 0) || (matchup3ip == 0))
    return gsi_false;

  return gsi_true;
}

NegotiateError
NNBeginNegotiationWithSocket(SOCKET gamesocket, int cookie, int clientindex,
                             NegotiateProgressFunc progresscallback,
                             NegotiateCompletedFunc completedcallback,
                             void* userdata) {
  NATNegotiator neg;

  // check if the backend is available
  if (__GSIACResult != GSIACAvailable)
    return ne_socketerror;

  if (!ResolveServers())
    return ne_dnserror;

  neg = AddNegotiator();
  if (neg == NULL)
    return ne_allocerror;

  neg->negotiateSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (neg->negotiateSocket == INVALID_SOCKET) {
    RemoveNegotiator(neg);
    return ne_socketerror;
  }

  neg->gamesocket = gamesocket;
  neg->clientindex = clientindex;
  neg->cookie = cookie;
  neg->progresscallback = progresscallback;
  neg->completedcallback = completedcallback;
  neg->userdata = userdata;
  neg->gotRemoteData = 0;
  neg->sendGotRemoteData = 0;
  neg->guessedIP = 0;
  neg->guessedPort = 0;
  neg->result = nr_noresult;
  neg->retryCount = 0;
  neg->maxRetryCount = 0;

  SendPreinitPacket(neg);

  return ne_noerror;
}

void NNCancel(int cookie) {
  NATNegotiator neg = FindNegotiatorForCookie(cookie);

  if (neg == NULL)
    return;
  if (neg->negotiateSocket != INVALID_SOCKET) {
    closesocket(neg->negotiateSocket);
    neg->negotiateSocket = INVALID_SOCKET;
  }
  neg->state = ns_canceled;
}

static void CloseNegotiator(NATNegotiator neg) {
  // without a game socket the app keeps using ours, so don't close it
  if (neg->gamesocket == INVALID_SOCKET)
    neg->negotiateSocket = INVALID_SOCKET;
  NNCancel(neg->cookie);
}

static void NegotiateThink(NATNegotiator neg) {
  // see if we have any data
  static char indata[NNINBUF_LEN];
  struct sockaddr_in saddr;
  int saddrlen = sizeof(struct sockaddr_in);
  int len;

  if (neg == NULL)
    return;

  // check if this neg needs to be cleaned up
  if (neg->state == ns_canceled) {
    RemoveNegotiator(neg);
    return;
  }

  // read any incoming data
  while (neg->negotiateSocket != INVALID_SOCKET) {
    if (!CanReceiveOnSocket(neg->negotiateSocket))
      break;

    len = recvfrom(neg->negotiateSocket, indata, NNINBUF_LEN, 0,
                   (struct sockaddr*)&saddr, &saddrlen);
    if (gsiSocketIsError(len)) {
      gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                    GSIDebugLevel_Warning, "recvfrom error: %d\n",
                    GOAGetLastError(neg->negotiateSocket));
      break;
    }
    NNProcessData(indata, len, &saddr);

    // the callbacks may have canceled it
    if (neg->state == ns_canceled)
      break;
  }

  // check for resends
  if ((neg->state == ns_preinitsent) || (neg->state == ns_preinitack) ||
      (neg->state == ns_initsent) || (neg->state == ns_connectping)) {
    if (current_time() > neg->retryTime) {
      if (neg->retryCount > neg->maxRetryCount) {
        if ((neg->state == ns_preinitsent) || (neg->state == ns_preinitack) ||
            (neg->state == ns_initsent))
          NegotiateDone(neg, nr_inittimeout, INVALID_SOCKET, NULL);
        else
          NegotiateDone(neg, nr_pingtimeout, INVALID_SOCKET, NULL);
      } else {
        neg->retryCount++;
        if ((neg->state == ns_preinitsent) || (neg->state == ns_preinitack))
          SendPreinitPacket(neg);
        else if (neg->state == ns_initsent)
          SendInitPackets(neg);
        else
          SendPingPacket(neg);
      }
    }
  }

  // check if the partner never showed up
  if ((neg->state == ns_initack) && (current_time() > neg->retryTime))
    NegotiateDone(neg, nr_deadbeatpartner, INVALID_SOCKET, NULL);

  // keep pinging the partner
  if ((neg->state == ns_connectping) && (current_time() > neg->retryTime)) {
    if (neg->retryCount > neg->maxRetryCount)
      NegotiateDone(neg, nr_pingtimeout, INVALID_SOCKET, NULL);
    else {
      neg->retryCount++;
      SendPingPacket(neg);
      neg->retryTime = current_time() + PING_RETRY_TIME;
    }
  }

  // resend the report until the server has it
  if ((neg->state == ns_reportsent) && (current_time() > neg->retryTime)) {
    if (neg->retryCount > neg->maxRetryCount)
      neg->state = ns_finished;
    else {
      SendReportPacket(neg);
      neg->retryCount++;
      neg->retryTime = current_time() + REPORT_RETRY_TIME;
    }
  }

  // check if we're done with it
  if ((neg->state == ns_finished) || (neg->state == ns_reportack)) {
    if (neg->sendGotRemoteData ||
        ((current_time() - neg->retryTime) >= FINISHED_IDLE_TIME))
      CloseNegotiator(neg);
  }

  if (neg->state == ns_canceled)
    RemoveNegotiator(neg);
}

void NNThink() {
  int i;

  // first do any NAT detection
  if (detectionInProgress)
    detectionInProgress =
        NatDetectionThink(mappingSocket) && NatDetectionThink(ertSocket);

  if (negotiateList == NULL)
    return;

  // go backwards because negotiators can be removed
  for (i = ArrayLength(negotiateList) - 1; i >= 0; i--)
    NegotiateThink((NATNegotiator)ArrayNth(negotiateList, i));
}

static void SendConnectAck(NATNegotiator neg, struct sockaddr_in* toaddr) {
  NatNegPacket p;

  memcpy(p.magic, NNMagicData, NATNEG_MAGIC_LEN);
  p.version = NN_PROTVER;
  p.packettype = NN_CONNECT_ACK;
  p.cookie = htonl(neg->cookie);
  p.Packet.Init.clientindex = (unsigned char)neg->clientindex;

  SendPacket(neg->negotiateSocket, toaddr->sin_addr.s_addr,
             ntohs(toaddr->sin_port), &p, INITPACKET_SIZE);
}

static void ProcessConnectPacket(NATNegotiator neg, NatNegPacket* p,
                                 struct sockaddr_in* fromaddr) {
  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Got connect packet for %s:%d (%d)\n",
                inet_ntoa(*(struct in_addr*)&p->Packet.Connect.remoteIP),
                ntohs(p->Packet.Connect.remotePort),
                p->Packet.Connect.finished);

  if (p->Packet.Connect.finished == FINISHED_NOERROR)
    SendConnectAck(neg, fromaddr);

  // only use it if we're still waiting for it
  if (neg->state >= ns_connectping)
    return;

  // check if the server gave up
  if (p->Packet.Connect.finished != FINISHED_NOERROR) {
    NegotiateResult errcode = nr_unknownerror;

    if (p->Packet.Connect.finished == FINISHED_ERROR_DEADBEAT_PARTNER)
      errcode = nr_deadbeatpartner;
    else if (p->Packet.Connect.finished == FINISHED_ERROR_INIT_PACKETS_TIMEDOUT)
      errcode = nr_inittimeout;

    NegotiateDone(neg, errcode, INVALID_SOCKET, NULL);
    return;
  }

  // start pinging the partner
  neg->guessedIP = p->Packet.Connect.remoteIP;
  neg->guessedPort = ntohs(p->Packet.Connect.remotePort);
  neg->retryCount = 0;
  neg->state = ns_connectping;
  neg->progresscallback(neg->state, neg->userdata);
  SendPingPacket(neg);
}

static void ProcessPingPacket(NATNegotiator neg, NatNegPacket* p,
                              struct sockaddr_in* fromaddr) {
  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Got ping from %s:%d (%d)\n", inet_ntoa(fromaddr->sin_addr),
                ntohs(fromaddr->sin_port), p->Packet.Connect.gotyourdata);

  // we have to know that there is a partner first
  if (neg->state < ns_connectping)
    return;

  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Using %s:%d\n", inet_ntoa(fromaddr->sin_addr),
                ntohs(fromaddr->sin_port));

  // update our guessed address
  neg->guessedIP = fromaddr->sin_addr.s_addr;
  neg->guessedPort = ntohs(fromaddr->sin_port);
  neg->gotRemoteData = 1;
  neg->sendGotRemoteData =
      (unsigned char)(p->Packet.Connect.gotyourdata ? 1 : 0);

  // answer it
  SendPingPacket(neg);

  // finished when both sides got something
  if ((neg->state == ns_connectping) && neg->sendGotRemoteData)
    NegotiateDone(neg, nr_success,
                  (neg->gamesocket != INVALID_SOCKET) ? neg->gamesocket
                                                      : neg->negotiateSocket,
                  fromaddr);
}

static void ProcessPreinitPacket(NATNegotiator neg, NatNegPacket* p) {
  // the server knows us now
  if (neg->state != ns_preinitack) {
    neg->state = ns_preinitack;
    neg->progresscallback(neg->state, neg->userdata);
    neg->retryTime = current_time() + PREINIT_WAIT_TIME;
    neg->retryCount = 0;
    neg->maxRetryCount = PREINIT_WAIT_COUNT;
  }

  switch (p->Packet.Preinit.state) {
  case NN_PREINIT_WAITING_FOR_CLIENT:
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_State, GSIDebugLevel_Notice,
                  "Waiting for the other client\n");
    break;
  case NN_PREINIT_WAITING_FOR_MATCHUP:
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_State, GSIDebugLevel_Notice,
                  "Waiting for the server\n");
    break;
  case NN_PREINIT_READY:
    // both clients are there
    SendInitPackets(neg);
    break;
  }
}

static void ProcessInitPacket(NATNegotiator neg, NatNegPacket* p,
                              struct sockaddr_in* fromaddr) {
  switch (p->packettype) {
  case NN_INITACK:
    // mark our init as acked
    if (p->Packet.Init.porttype > NN_PT_NN3)
      return; // invalid port
    neg->initAckRecv[p->Packet.Init.porttype] = 1;

    // see if all the needed acks are here
    if ((neg->state == ns_initsent) && neg->initAckRecv[NN_PT_NN1] &&
        neg->initAckRecv[NN_PT_NN2] && neg->initAckRecv[NN_PT_NN3] &&
        ((neg->gamesocket == INVALID_SOCKET) || neg->initAckRecv[NN_PT_GP])) {
      neg->state = ns_initack;
      neg->retryTime = current_time() + PARTNER_WAIT_TIME;
      neg->progresscallback(neg->state, neg->userdata);
    }
    break;

  case NN_ERTTEST:
    // just send the packet back
    p->packettype = NN_ERTACK;
    SendPacket(neg->negotiateSocket, fromaddr->sin_addr.s_addr,
               ntohs(fromaddr->sin_port), p, INITPACKET_SIZE);
    break;

  case NN_REPORT_ACK:
    neg->state = ns_reportack;
    break;
  }
}

void NNProcessData(char* data, int len, struct sockaddr_in* fromaddr) {
  NatNegPacket p;
  NATNegotiator neg;
  unsigned char packettype;

  if (!CheckMagic(data))
    return;

  packettype = *(unsigned char*)(data + offsetof(NatNegPacket, packettype));

  gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network, GSIDebugLevel_Notice,
                "Processing type %d from %s:%d\n", packettype,
                inet_ntoa(fromaddr->sin_addr), ntohs(fromaddr->sin_port));

  if ((packettype == NN_CONNECT) || (packettype == NN_CONNECT_PING)) {
    if (len < CONNECTPACKET_SIZE)
      return;
    memcpy(&p, data, CONNECTPACKET_SIZE);
    neg = FindNegotiatorForCookie(ntohl(p.cookie));
    if (neg == NULL) {
      gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                    GSIDebugLevel_Warning, "No negotiator for cookie %d\n",
                    ntohl(p.cookie));
      return;
    }
    if (packettype == NN_CONNECT)
      ProcessConnectPacket(neg, &p, fromaddr);
    else
      ProcessPingPacket(neg, &p, fromaddr);
  } else if (packettype == NN_PREINIT_ACK) {
    if (len < PREINITPACKET_SIZE)
      return;
    memcpy(&p, data, PREINITPACKET_SIZE);
    neg = FindNegotiatorForCookie(ntohl(p.cookie));
    if (neg == NULL)
      return;
    ProcessPreinitPacket(neg, &p);
  } else {
    if (len < INITPACKET_SIZE)
      return;
    memcpy(&p, data, INITPACKET_SIZE);
    neg = FindNegotiatorForCookie(ntohl(p.cookie));
    if (neg == NULL) {
      gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                    GSIDebugLevel_Warning, "No negotiator for cookie %d\n",
                    ntohl(p.cookie));
      return;
    }
    ProcessInitPacket(neg, &p, fromaddr);
  }
}
