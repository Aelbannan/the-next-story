/******
GameSpy NAT Negotiation SDK

Copyright 2002 GameSpy Industries, Inc

devsupport@gamespy.com

******/

#pragma once

#include "natneg.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NN_PROTVER 4

// the kinds of ports an init packet is sent from and to
#define NN_PT_GP 0
#define NN_PT_NN1 1
#define NN_PT_NN2 2
#define NN_PT_NN3 3

// packet types
#define NN_INIT 0
#define NN_INITACK 1
#define NN_ERTTEST 2
#define NN_ERTACK 3
#define NN_STATEUPDATE 4
#define NN_CONNECT 5
#define NN_CONNECT_ACK 6
#define NN_CONNECT_PING 7
#define NN_BACKUP_TEST 8
#define NN_BACKUP_ACK 9
#define NN_ADDRESS_CHECK 10
#define NN_ADDRESS_REPLY 11
#define NN_NATIFY_REQUEST 12
#define NN_REPORT 13
#define NN_REPORT_ACK 14
#define NN_PREINIT 15
#define NN_PREINIT_ACK 16

// states of a preinit packet
#define NN_PREINIT_WAITING_FOR_CLIENT 0
#define NN_PREINIT_WAITING_FOR_MATCHUP 1
#define NN_PREINIT_READY 2

// values of ConnectPacket::finished sent by the server
#define FINISHED_NOERROR 0
#define FINISHED_ERROR_DEADBEAT_PARTNER 1
#define FINISHED_ERROR_INIT_PACKETS_TIMEDOUT 2

// the packets are sent as they are, without padding
#pragma pack(1)

typedef struct _InitPacket {
  unsigned char porttype;
  unsigned char clientindex;
  unsigned char usegameport;
  unsigned int localip;
  unsigned short localport;
} InitPacket;

typedef struct _ReportPacket {
  unsigned char porttype;
  unsigned char clientindex;
  unsigned char negResult;
  NatType natType;
  NatMappingScheme natMappingScheme;
  char gamename[50];
} ReportPacket;

typedef struct _ConnectPacket {
  unsigned int remoteIP;
  unsigned short remotePort;
  unsigned char gotyourdata;
  unsigned char finished;
} ConnectPacket;

typedef struct _PreinitPacket {
  unsigned char clientindex;
  unsigned char state;
  int clientID;
} PreinitPacket;

typedef struct _NatNegPacket {
  unsigned char magic[NATNEG_MAGIC_LEN];
  unsigned char version;
  unsigned char packettype;
  int cookie;

  union {
    InitPacket Init;
    ConnectPacket Connect;
    ReportPacket Report;
    PreinitPacket Preinit;
  } Packet;
} NatNegPacket;

#pragma pack()

#define BASEPACKET_SIZE 12
#define INITPACKET_SIZE (BASEPACKET_SIZE + 9)
#define CONNECTPACKET_SIZE (BASEPACKET_SIZE + 8)
#define REPORTPACKET_SIZE (BASEPACKET_SIZE + 61)
#define PREINITPACKET_SIZE (BASEPACKET_SIZE + 6)
#define INITPACKET_ADDRESS_OFFSET (BASEPACKET_SIZE + 3)

#ifdef __cplusplus
}
#endif
