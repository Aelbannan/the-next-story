#ifndef ATN_NET_PACKETPACK_H
#define ATN_NET_PACKETPACK_H

#include <string.h>

#include "atn/MemoryManager.h"
#include "atn/net/Crypt.h"
#include "atn/net/FuncMessage.h"
#include "atn/net/PPDATA.h"
#include "std/list.h"

namespace atn {
namespace net {

// Ids of the messages of the library. Names from the classes func_* that MP::PacketPackMP has for them.
enum {
    MESSAGE_CLIENT_UPDATE = 0x6, MESSAGE_GAME_START = 0x8, MESSAGE_GAME_END = 0x9, MESSAGE_CLIENT_TIMEOUT = 0x10,
    MESSAGE_GAME_CLOSE = 0x13, MESSAGE_GAME_OPEN = 0x14
};

// The packets of one console, sizeof 0x920. It lies at +0x20 of the list node because of the alignment (0x8050DEAC,
// 0x8050E098). The names are descriptive.
struct PacketPackEntry {
    bool mValid;                       // +0x00: the console is in the session
    unsigned int mId;                  // +0x04
    unsigned short* mSendSequence;     // +0x08: for each kind of message the number of the next one
    unsigned short* mReceiveSequence;  // +0x0C: and of the newest one that has arrived
    int mMessageNum;                   // +0x10: length of both arrays
    PPDATAU mUnreliable;               // +0x20
    PPDATAR mReliable;                 // +0x4A0

    PacketPackEntry() : mValid(true), mId(-1), mSendSequence(0), mReceiveSequence(0), mMessageNum(0) {}
    ~PacketPackEntry() { Release(); }

    void Release() {
        if (mSendSequence != 0) {
            atn::MemoryManager::Instance()->Free(mSendSequence);
            mSendSequence = 0;
        }
        if (mReceiveSequence != 0) {
            atn::MemoryManager::Instance()->Free(mReceiveSequence);
            mReceiveSequence = 0;
        }
    }

    void Allocate(int messageNum) {
        mSendSequence = (unsigned short*)atn::MemoryManager::Instance()->Alloc(
            messageNum * sizeof(unsigned short), 1, MEMORY_TAG_5, "", "", 0);
        memset(mSendSequence, 0, messageNum * sizeof(unsigned short));
        mReceiveSequence = (unsigned short*)atn::MemoryManager::Instance()->Alloc(
            messageNum * sizeof(unsigned short), 1, MEMORY_TAG_5, "", "", 0);
        memset(mReceiveSequence, 0, messageNum * sizeof(unsigned short));
        mMessageNum = messageNum;
    }

    PPDATA* GetData(int reliable) {
        if (reliable == 0) {
            return &mUnreliable;
        }
        return &mReliable;
    }
};

class PacketPack {
public:
    PacketPack() : mCrypt(0) {}
    int AddUser(unsigned int id);           // 0x8050D7F0, name descriptive: adds a console, returns 1
    // 0x8050DC5C, name descriptive: sends what is due, 0 if there was nothing, 1 if it is sent, 2 if it waits
    int SendMessage(int reliable, int id);
    // 0x8050DDE0, name descriptive: sends everything now, id -1 for all consoles
    void Flush(int id, int reliable);
    void ClearMessages();                   // 0x8050DE38, name descriptive: drops everything that waits
    void Update();                          // 0x8050DE60, name descriptive: update of every frame
    void UpdateUsers();                     // 0x8050DEAC, name descriptive: adds and removes consoles as in the session
    // 0x8050E098, name descriptive: adds a message for one console or, with the id -1, for all. One of the same kind
    // that still waits is replaced if the message allows it. Returns 0 if there is no such message.
    int AddMessage(int id, int messageId, const FuncMessagePayload* payload, int reliable);
    // 0x8050E414, name descriptive: goes behind a message, returns its number. The mode 1 also copies its contents to
    // GetBuffer().
    unsigned char ReadMessage(char** cursor, unsigned int mode);
    int SetCrypt(Crypt* crypt);                                   // 0x8050E514, name descriptive
    // 0x8050E534, name descriptive: decrypts, 0 if it is damaged
    char* Decrypt(const unsigned char* data, int size);
    // 0x8050E59C, name descriptive: whether the message is out of date
    bool IsOldMessage(unsigned int id, const char* data);
    // 0x8050E61C, name descriptive: sets gPPDATAUType, not for -1, and returns it
    static int SetDataUType(int type);
    // 0x8050E630, name descriptive: text for the debugger, empty
    void DebugPrint(int condition, const char* format, ...);
    // Inlined in the functions of MP::Manager2 that read a message (0x804EE838 to 0x804F4FC8).
    unsigned char* GetBuffer() {
        static unsigned char* sBuffer = 0;  // 0x8087F600
        if (sBuffer == 0) {
            sBuffer = atn::MemoryManager::Instance()->Alloc(0x1000, 4, MEMORY_TAG_5, "", "", 0);
        }
        return sBuffer;
    }
    virtual ~PacketPack() {
        for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
            it->Release();
        }
        mEntries.clear();
    }
    virtual unsigned char GetEndId() { return 0; }  // number that ends the data, name descriptive
    virtual unsigned char GetMessageCount() { return 0; }
    virtual unsigned char GetMessageIndex(int messageId) { return 0; }
    virtual FuncMessage* GetMessage(unsigned char index) { return 0; }

protected:
    // Inlined, the names are descriptive.
    void RemoveUser(unsigned int id);
    static int FindMessage(PPDATA* data, int size, FuncMessage* message, const FuncMessagePayload* payload);

    std::list<PacketPackEntry> mEntries;
    Crypt* mCrypt;
};

}  // namespace net
}  // namespace atn

#endif  // ATN_NET_PACKETPACK_H
