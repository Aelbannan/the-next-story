#include "nninternal.h"
#include <stddef.h>

#define NNINBUF_LEN 512

static char packetBuffer[NNINBUF_LEN] = {0};

// the replies that have been received so far
static gsi_bool gotERT1 = gsi_false;
static gsi_bool gotERT2 = gsi_false;
static gsi_bool gotERT3 = gsi_false;
static gsi_bool gotMap1a = gsi_false;
static gsi_bool gotMap1b = gsi_false;
static gsi_bool gotMap2 = gsi_false;
static gsi_bool gotMap3 = gsi_false;

static const char* AddressToString(unsigned int ip, unsigned short port,
                                   char string[22]) {
  static char strAddressArray[2][22];
  static int nIndex;
  char* strAddress;

  if (string)
    strAddress = string;
  else {
    nIndex ^= 1;
    strAddress = strAddressArray[nIndex];
  }

  if (ip) {
    IN_ADDR inAddr;

    inAddr.s_addr = ip;

    if (port)
      sprintf(strAddress, "%s:%d", inet_ntoa(inAddr), port);
    else
      sprintf(strAddress, "%s", inet_ntoa(inAddr));
  } else if (port)
    sprintf(strAddress, ":%d", port);
  else
    strAddress[0] = '\0';

  return strAddress;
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

void OutputMapping(const AddressMapping* theMap) {
  if (theMap) {
    gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Misc, GSIDebugLevel_Notice,
                  "privateIp: %s publicIp: %s\n",
                  AddressToString(theMap->privateIp, theMap->privatePort, NULL),
                  AddressToString(theMap->publicIp, theMap->publicPort, NULL));
  }
}

static int ReadReplies(SOCKET sock, NAT* nat) {
  struct sockaddr_in saddr;
  int saddrlen = sizeof(saddr);
  int len;
  unsigned char packettype;
  NatNegPacket p;

  // nothing left to do once every reply is here
  if (gotERT1 && gotERT2 && gotERT3 && gotMap1a && gotMap1b && gotMap2 &&
      gotMap3)
    return 0;

  if (sock != INVALID_SOCKET) {
    while (CanReceiveOnSocket(sock)) {
      len = recvfrom(sock, packetBuffer, NNINBUF_LEN, 0, (struct sockaddr*)&saddr,
                     &saddrlen);
      if (gsiSocketIsError(len)) {
        gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                      GSIDebugLevel_Warning, "recvfrom error: %d\n",
                      GOAGetLastError(sock));
        break;
      }

      // check that it's a NAT Negotiation packet
      if (memcmp(packetBuffer, NNMagicData, NATNEG_MAGIC_LEN) != 0)
        return 1;
      packettype =
          *(unsigned char*)(packetBuffer + offsetof(NatNegPacket, packettype));
      if (len < INITPACKET_SIZE)
        return 1;

      if (packettype == NN_ERTTEST) {
        memcpy(&p, packetBuffer, INITPACKET_SIZE);

        switch (p.Packet.Init.porttype) {
        case NN_PT_NN1:
          gotERT1 = gsi_true;
          gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                        GSIDebugLevel_Notice, "got ERT 1 from %s\n",
                        AddressToString(saddr.sin_addr.s_addr,
                                        ntohs(saddr.sin_port), NULL));
          break;

        case NN_PT_NN2:
          // it came from another address
          nat->ipRestricted = gsi_false;
          gotERT2 = gsi_true;
          gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                        GSIDebugLevel_Notice, "got ERT 2 from %s\n",
                        AddressToString(saddr.sin_addr.s_addr,
                                        ntohs(saddr.sin_port), NULL));
          break;

        case NN_PT_NN3:
          // it came from another port
          nat->portRestricted = gsi_false;
          gotERT3 = gsi_true;
          gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                        GSIDebugLevel_Notice, "got ERT 3 from %s\n",
                        AddressToString(saddr.sin_addr.s_addr,
                                        ntohs(saddr.sin_port), NULL));
          break;
        }
      } else if (packettype == NN_ADDRESS_REPLY) {
        memcpy(&p, packetBuffer, INITPACKET_SIZE);

        // the cookie tells which request was answered
        p.cookie = ntohl(p.cookie);
        switch (p.cookie) {
        case packet_map1a:
          gotMap1a = gsi_true;
          break;
        case packet_map1b:
          gotMap1b = gsi_true;
          break;
        case packet_map2:
          gotMap2 = gsi_true;
          break;
        case packet_map3:
          gotMap3 = gsi_true;
          break;
        }

        nat->mappings[p.cookie].privateIp = GetLocalIP();
        nat->mappings[p.cookie].privatePort = ntohs(GetLocalPort(sock));
        nat->mappings[p.cookie].publicIp = p.Packet.Init.localip;
        nat->mappings[p.cookie].publicPort = ntohs(p.Packet.Init.localport);

        gsDebugFormat(GSIDebugCat_NatNeg, GSIDebugType_Network,
                      GSIDebugLevel_Notice, "got a mapping from %s\n",
                      AddressToString(saddr.sin_addr.s_addr,
                                      ntohs(saddr.sin_port), NULL));
        OutputMapping(&nat->mappings[p.cookie]);
      }

      if (sock == INVALID_SOCKET)
        break;
    }
  }

  return 1;
}

int NatifyThink(SOCKET sock, NAT* nat) { return ReadReplies(sock, nat); }

gsi_bool DetermineNatType(NAT* nat) {
  // initialize the results
  nat->natType = unknown;
  nat->promiscuity = promiscuity_not_applicable;
  nat->qr2Compatible = gsi_true;

  // the three mappings are needed
  if (!nat->mappings[packet_map1a].publicIp ||
      !nat->mappings[packet_map2].publicIp ||
      !nat->mappings[packet_map3].publicIp)
    return gsi_false;

  // find the type of the NAT
  if (!nat->portRestricted && !nat->ipRestricted &&
      (nat->mappings[packet_map1a].publicIp ==
       nat->mappings[packet_map1a].privateIp))
    nat->natType = no_nat;
  else if (nat->mappings[packet_map1a].publicIp ==
           nat->mappings[packet_map1a].privateIp)
    nat->natType = firewall_only;
  else {
    // a symmetric NAT uses another public port for each address
    if (!nat->ipRestricted && !nat->portRestricted &&
        (abs(nat->mappings[packet_map3].publicPort -
             nat->mappings[packet_map2].publicPort) >= 1)) {
      nat->natType = symmetric;
      nat->promiscuity = promiscuous;
    } else if (nat->ipRestricted && !nat->portRestricted &&
               (abs(nat->mappings[packet_map3].publicPort -
                    nat->mappings[packet_map2].publicPort) >= 1)) {
      nat->natType = symmetric;
      nat->promiscuity = port_promiscuous;
    } else if (!nat->ipRestricted && nat->portRestricted &&
               (abs(nat->mappings[packet_map3].publicPort -
                    nat->mappings[packet_map2].publicPort) >= 1)) {
      nat->natType = symmetric;
      nat->promiscuity = ip_promiscuous;
    } else if (nat->ipRestricted && nat->portRestricted &&
               (abs(nat->mappings[packet_map3].publicPort -
                    nat->mappings[packet_map2].publicPort) >= 1)) {
      nat->natType = symmetric;
      nat->promiscuity = not_promiscuous;
    } else if (nat->portRestricted)
      nat->natType = port_restricted_cone;
    else if (nat->ipRestricted && !nat->portRestricted)
      nat->natType = restricted_cone;
    else if (!nat->ipRestricted && !nat->portRestricted)
      nat->natType = full_cone;
    else
      nat->natType = unknown;
  }

  // find the port allocation scheme
  if ((nat->mappings[packet_map1a].publicPort ==
       nat->mappings[packet_map1a].privatePort) &&
      (nat->mappings[packet_map2].publicPort ==
       nat->mappings[packet_map2].privatePort) &&
      (nat->mappings[packet_map3].publicPort ==
       nat->mappings[packet_map3].privatePort))
    nat->mappingScheme = private_as_public;
  else if ((nat->mappings[packet_map1a].publicPort ==
            nat->mappings[packet_map2].publicPort) &&
           (nat->mappings[packet_map2].publicPort ==
            nat->mappings[packet_map3].publicPort))
    nat->mappingScheme = consistent_port;
  else if ((nat->mappings[packet_map1a].publicPort ==
            nat->mappings[packet_map1a].privatePort) &&
           (nat->mappings[packet_map3].publicPort -
                nat->mappings[packet_map2].publicPort ==
            1))
    nat->mappingScheme = mixed;
  else if (nat->mappings[packet_map3].publicPort -
               nat->mappings[packet_map2].publicPort ==
           1)
    nat->mappingScheme = incremental;
  else
    nat->mappingScheme = unrecognized;

  // qr2 needs the same public port on both ports of the first server
  if (nat->mappings[packet_map1b].publicPort &&
      (nat->mappings[packet_map1a].publicPort !=
       nat->mappings[packet_map1b].publicPort))
    nat->qr2Compatible = gsi_false;

  return gsi_true;
}
