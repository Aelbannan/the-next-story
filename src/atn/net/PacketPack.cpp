#include "atn/net/PacketPack.h"

#include "MP/ManagerMP.h"
#include "atn/net/Crypt.h"

#include <stddef.h>

int gPPDATARType = 5;
int gPPDATAUType = 3;

namespace atn {
namespace net {

int PacketPack::AddUser(unsigned int id) {
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (id == it->mId) {
            DebugPrint(it->mValid != 1, "in adduser");
            it->mUnreliable.Clear();
            it->mReliable.Clear();
            if (it->mSendSequence != 0) {
                memset(it->mSendSequence, 0, it->mMessageNum * sizeof(unsigned short));
            }
            if (it->mReceiveSequence != 0) {
                memset(it->mReceiveSequence, 0, it->mMessageNum * sizeof(unsigned short));
            }
            it->mValid = true;
            return 1;
        }
    }

    PacketPackEntry entry;
    entry.mId = id;
    mEntries.push_back(entry);
    PacketPackEntry& added = mEntries.back();
    added.Allocate(GetMessageCount());
    return 1;
}

int PacketPack::SendMessage(int reliable, int id) {
    unsigned char sent[8];
    int sentNum = 0;
    int result = 0;
    int index = 0;
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it, index++) {
        PPDATA* data = it->GetData(reliable);
        if (it->mValid == 1 && data->mSize != 0 && (id == -1 || id == it->mId)) {
            if (result != 1) {
                result = 2;
            }
            if (--data->mTimer <= 0) {
                int size = data->mSize + 1;
                data->InitType();
                char* buffer;
                if (mCrypt != 0) {
                    mCrypt->Process(0, data->mBuffer, &size);
                    buffer = mCrypt->GetEncrypted();
                } else {
                    buffer = data->GetBuffer();
                }
                gNetManager->Send((const unsigned char*)buffer, size, (unsigned char)it->mId, reliable);
                DebugPrint(GetEndId() == data->mBuffer[data->mSize], "assert in sendmessage\n");
                sent[sentNum++] = index;
                result = 1;
                data->mSize = 0;
            }
        }
    }
    return result;
}

void PacketPack::Flush(int id, int reliable) {
    while (SendMessage(reliable, id) != 0) {
    }
}

void PacketPack::ClearMessages() {
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
        it->mReliable.mSize = 0;
        it->mUnreliable.mSize = 0;
    }
}

void PacketPack::Update() {
    UpdateUsers();
    SendMessage(0, -1);
    SendMessage(1, -1);
}

inline void PacketPack::RemoveUser(unsigned int id) {
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (id == it->mId) {
            it->mValid = false;
            break;
        }
    }
}

void PacketPack::UpdateUsers() {
    unsigned char* ids;
    int num = Manager::GetIdList(&ids);
    for (int i = 0; i < num; i++) {
        if (ids[i] != gNetManager->GetMyId()) {
            int found = 0;
            for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
                if (it->mValid == 1 && ids[i] == it->mId) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                AddUser(ids[i]);
            }
        }
    }
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (it->mValid == 1) {
            int found = 0;
            for (int i = 0; i < num; i++) {
                if (ids[i] != gNetManager->GetMyId() && ids[i] == it->mId) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                RemoveUser(it->mId);
            }
        }
    }
}

// Of a message in the byte order of the host. The largest is func_apply_skill.
enum { MAX_PAYLOAD_SIZE = 256 };

// Looks for a message of the same kind that the new one replaces. Returns its place, -1 if there is none.
inline int PacketPack::FindMessage(PPDATA* data, int size, FuncMessage* message, const FuncMessagePayload* payload) {
    int messageIndex = message->GetRecordId();
    char* cursor = data->GetBuffer();
    int found = 0;
    for (;;) {
        char* current = cursor;
        if (current - data->GetBuffer() >= size) {
            break;
        }
        unsigned char id = MP::ManagerMP::Instance()->GetPacketPack()->ReadMessage(&cursor, 0);
        if (id == MP::ManagerMP::Instance()->GetPacketPack()->GetEndId()) {
            break;
        }
        if (id == messageIndex) {
            // What waits is in the byte order of the wire already.
            ALIGN(8) char waiting[MAX_PAYLOAD_SIZE];
            char* contents = current + sizeof(FuncMessageRecord);
            if (message->GetPayloadSize() <= (int)sizeof(waiting)) {
                message->Deserialize((FuncMessagePayload*)waiting, sizeof(waiting), &contents, 1);
                if (message->IsSameKey((const FuncMessagePayload*)waiting, payload) == 1) {
                    found = 1;
                    cursor = current;
                    break;
                }
            }
        }
    }
    if (found == 0) {
        return -1;
    }
    return cursor - data->GetBuffer();
}

int PacketPack::AddMessage(int id, int messageId, const FuncMessagePayload* payload, int reliable) {
    FuncMessage* message = GetMessage(GetMessageIndex(messageId));
    if (message == 0) {
        return 0;
    }
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (it->mValid == 1 && (id == -1 || id == it->mId)) {
            PPDATA* data = it->GetData(reliable);
            unsigned short sequence = it->mSendSequence[message->GetRecordId()]++;
            int place = -1;
            int size = data->mSize;
            if (size != 0 && message->IsReplacing() == 1) {
                place = FindMessage(data, data->mSize, message, payload);
                if (place != -1) {
                    size = place;
                }
            }
            message->GetPayloadSize();
            message->GetMessageIndex();
            int payloadSize = message->GetPayloadSize();
            if (size + payloadSize + 5 >= 0x3DF) {
                Flush(it->mId, reliable);
                size = 0;
            }
            char* dest = data->GetBuffer() + size;
            memset(dest, message->GetRecordId(), 1);
            dest[1] = 0;
            // BUG: memset writes the low byte twice, so the number starts at 0 again after 256 messages.
            memset(dest + 2, sequence, 2);
            message->Serialize((FuncMessagePayload*)(dest + 4), payload);
            if (place == -1) {
                data->mSize += payloadSize + 4;
                dest[payloadSize + 4] = GetEndId();
            }
        }
    }
    return 1;
}

unsigned char PacketPack::ReadMessage(char** cursor, unsigned int mode) {
    unsigned char id = **cursor;
    FuncMessage* message = GetMessage(id);
    if (message == 0) {
        return GetEndId();
    }
    if (mode == 1) {
        message->GetPayloadSize();
        message->GetMessageIndex();
    }
    unsigned char* buffer = GetBuffer();
    *cursor += sizeof(FuncMessageRecord);
    message->Deserialize((FuncMessagePayload*)buffer, 0x1000, cursor, mode);
    return id;
}

int PacketPack::SetCrypt(Crypt* crypt) {
    if (mCrypt != 0) {
        return 1;
    }
    mCrypt = crypt;
    return 1;
}

char* PacketPack::Decrypt(const unsigned char* data, int size) {
    if (mCrypt == 0) {
        return 0;
    }
    if (mCrypt->Process(1, (char*)data, &size) == 0) {
        return 0;
    }
    return mCrypt->GetDecrypted();
}

bool PacketPack::IsOldMessage(unsigned int id, const char* data) {
    // The message may lie at an odd address.
    const unsigned char recordId = tns::load_unaligned<unsigned char>(data + offsetof(FuncMessageRecord, mId));
    const unsigned short sequence = tns::be_load<unsigned short>(data + offsetof(FuncMessageRecord, mSequence));
    for (std::list<PacketPackEntry>::iterator it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (it->mValid == 1 && id == it->mId) {
            unsigned short& newest = it->mReceiveSequence[recordId];
            if (newest <= sequence) {
                newest = sequence;
                break;
            }
            // The number has started at 0 again.
            if (newest - sequence >= 0x8000) {
                newest = sequence;
                break;
            }
            return true;
        }
    }
    return false;
}

int PacketPack::SetDataUType(int type) {
    if (type != -1) {
        gPPDATAUType = type;
    }
    return gPPDATAUType;
}

void PacketPack::DebugPrint(int condition, const char* format, ...) {}

}  // namespace net
}  // namespace atn
