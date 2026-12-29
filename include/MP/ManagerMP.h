#pragma once
#ifndef MP_MANAGERMP_H
#define MP_MANAGERMP_H

#include "atn/SingletonNoStatic.h"
#include "MP/PacketPackMP.h"
#include "atn/net/Manager.h"

extern int gLanPlayerNum;  // number of players of a LAN match

// Callbacks of the network thread in MP/Manager2.cpp, also used by the menus.
int SaveUserList(atn::net::UserData* list, int size);  // 0x804F7EF4, name descriptive: writes the user data to the file
// 0x804F7F1C, name descriptive: is something being loaded or saved
int IsProcessingUserList();

// Condition of every search with ManagerMP::GetVersionKey(), in MP/Manager2.cpp: 1.
extern int gMatchVersion;

namespace MP {

// Multiplayer manager, allocated in MP::Manager2::Manager2, sizeof 0xC220. Vtable 0x807916A0.
class ManagerMP : public atn::net::Manager, public atn::SingletonNoStatic<ManagerMP> {
public:
    static ManagerMP* instance_;                           // 0x8087F618

    // Creates the manager and the messages, inlined in MP::Manager2::Manager2. That one function
    // of this class does both is
    // inferred: the order of the registers there needs a function around Create(), ~PacketPack (0x804D14BC) stands
    // among the weak functions that a class of a header mentions, and the strings of PacketPackMP::Create()
    // (0x8087E184) stand before those of ManagerMP::Create(). The name is descriptive.
    static void CreateInstances() {
        Create();
        gNetManager = instance_;
        PacketPackMP::Create();
        gPacketPack = PacketPackMP::instance_;
    }

    // Name of gMatchVersion in the search. The place of the text (0x80791B00, among those of inline functions) shows
    // that a function returns it; the name is descriptive.
    static const char* GetVersionKey() { return "lw_debug"; }

    virtual ~ManagerMP() {}  // slot 0, 0x804D24B4
    virtual int Shutdown() {  // slot 1, 0x804FC294: also deletes the message object
        int result = Manager::Shutdown();
        PacketPackMP::Delete();
        return result;
    }
    // Slots 2 and 3, 0x804FC244 and 0x804FC26C.
    virtual const Player* GetPlayer(unsigned int index) const { return Manager::GetPlayer(index & 0xF); }
    virtual Player* GetPlayer(unsigned int index) { return Manager::GetPlayer(index & 0xF); }
};

}  // namespace MP

#endif  // MP_MANAGERMP_H
