#pragma once
#ifndef EVENTHOOKLIST_H
#define EVENTHOOKLIST_H

#include "atn/Singleton.h"
#include "std/vector.h"

// Functions called when a game event happens. sizeof 0x10, object 0x807C6BB8 (guard 0x8087EE74),
// destructor 0x8003EFB0. No symbol names this class: every name here is descriptive. The base is inferred: the object
// lies behind the globals of ApplySkill.cpp, so its function was made at the first use, like that of a template.
class EventHookList : public atn::Singleton<EventHookList> {
public:
    // The events, names descriptive from the callers and from MP::Manager2::OnEvent. Nothing calls 13.
    enum {
        EVENT_DEFEAT = 5,                 // a character is down for good
        EVENT_ITEM_APPLIED = 6,           // ApplySkillEvent of ApplySkill.h
        EVENT_SKILL_APPLIED = 7,          // the same
        EVENT_SPECIAL_ENEMY_DAMAGED = 8,  // SpecialEnemyBase
        EVENT_SPECIAL_ARMS = 9,           // a character gets or loses special arms
        EVENT_REINFORCE = 10,             // a character appears at a gmk::ReinforcePoint
        EVENT_GIMMICK_STATE = 11,
        EVENT_SHOT = 12,                  // Bullet and HomingBullet
        EVENT_HIT_FORCE = 14,             // sent as MESSAGE_HIT_FORCE
        EVENT_EXPLOSION = 15
    };

    // The event decides what the pointers are: a gimmick and its gmk::ScriptParam for EVENT_GIMMICK_STATE, a
    // character and its AttackInfo for EVENT_SPECIAL_ENEMY_DAMAGED (0x805A4F84), a character and an int for
    // EVENT_SPECIAL_ARMS (0x8014F698), a Bullet and its BulletEvent for EVENT_SHOT. These classes have no common base.
    typedef void (*Func)(int type, void* target, void* param);

    struct Hook {
        int mType;   // +0x00, -1 for every event
        Func mFunc;  // +0x04
    };

    // The destructor (0x8003EFB0) tests its pointer once more than a plain std::vector member gives, so the vector is
    // inside another class. The name is descriptive.
    struct HookVector : public std::vector<Hook> {};

    EventHookList() : mEnabled(1) {}

    // The game has one copy of this function, for EVENT_SPECIAL_ARMS and EVENT_HIT_FORCE alike (0x8014F860), so it
    // is no template.
    void Call(int type, void* target, void* param) const {
        if (mEnabled != 0) {
            for (int i = 0; i < (int)mHooks.size(); i++) {
                const Hook& hook = mHooks[i];
                if (hook.mType == -1 || type == hook.mType) {
                    hook.mFunc(type, target, param);
                }
            }
        }
    }

    // Inlined in MP::Manager2::UpdateRespawns.
    void SetEnabled(int enabled) { mEnabled = enabled; }
    int GetEnabled() const { return mEnabled; }  // inlined in MP::Manager2::RemoveLeftPlayers, name descriptive
    // Inlined in the constructor of MP::Manager2 (0x804D0328).
    void Clear() { mHooks.clear(); }
    void Add(int type, Func func) {
        Hook hook;
        hook.mType = type;
        hook.mFunc = func;
        mHooks.push_back(hook);
    }

private:
    HookVector mHooks;  // +0x00
    int mEnabled;       // +0x0C
};

#endif  // EVENTHOOKLIST_H
