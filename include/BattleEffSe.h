#pragma once
#ifndef BATTLEEFFSE_H
#define BATTLEEFFSE_H

#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Xsca.h"
#include "db/BattleEffSe.h"

// The files of one record of battle_eff_se_table.csv, sizeof 0x48. The type name is descriptive.
// The names of the members are descriptive, unless a comment says something else.
struct BattleEffSeFiles {
    BattleEffSeFiles() : mData(0), mLoaded(0) {}  // 0x800EF6BC

    void LoadRequest();  // 0x800EF3EC, name descriptive: requests the files

    // The next two are inlined in ChangeBattleEffSeMap and IsLoadingBattleEffSe, the names are descriptive.
    void Release() {
        if (mLoaded != 0) {
            mLoaded = 0;
            mApplyEfp.Destroy();
            mLoopEfp.Destroy();
            mBulletEff.Destroy();
            mExplodeEfp.Destroy();
            mApplyCamera.Release();
            mHitCamera.Release();
        }
    }
    bool IsLoading() {
        if (mApplyEfp.IsLoading()) {
            return true;
        }
        if (mLoopEfp.IsLoading()) {
            return true;
        }
        if (mBulletEff.IsLoading()) {
            return true;
        }
        if (mExplodeEfp.IsLoading()) {
            return true;
        }
        if (mApplyCamera.IsLoading()) {
            return true;
        }
        return mHitCamera.IsLoading();
    }

    const db::BattleEffSe* mData;  // +0x00
    atn::EfpFile mApplyEfp;    // +0x04, from db::BattleEffSe::mApplyEfp
    atn::EfpFile mLoopEfp;     // +0x10, from db::BattleEffSe::mLoopEfp
    atn::EffFile mBulletEff;   // +0x1C, from db::BattleEffSe::mBulletEff, effect of a bullet
    atn::EfpFile mExplodeEfp;  // +0x28, from db::BattleEffSe::mExplodeEfp
    atn::LH_Xsca mApplyCamera;  // +0x34, from db::BattleEffSe::mApplyCamera, camera of a special attack
    atn::LH_Xsca mHitCamera;    // +0x3C, from db::BattleEffSe::mHitCamera, camera of a special attack
    int mLoaded;               // +0x44
};

// id is db::BattleEffSe::mId, for example SkillBase::mEffectId. All of them return 0 without a record; those for files
// also while the file is loading or if there is none.
// 0x800EF588, name descriptive: creates the table and requests the files for the map
void CreateBattleEffSe(int mapType, int mapId);
void DeleteBattleEffSe();        // 0x800EF8DC, name descriptive: deletes the table
int IsLoadingBattleEffSe();      // 0x800EF91C, name descriptive: are files of the table loading
// 0x800EFA18, name descriptive: releases and requests files for another map
void ChangeBattleEffSeMap(int mapType, int mapId);
BattleEffSeFiles* FindBattleEffSe(int id);  // 0x800EFB78, name descriptive
const char* GetApplySe(int id);  // 0x800EFE3C, name descriptive: db::BattleEffSe::mApplySe, name of a sound
const char* GetLoopSe(int id);   // 0x800EFEA0, name descriptive: db::BattleEffSe::mLoopSe
// 0x800EFF04, name descriptive: db::BattleEffSe::mBulletSe, name of the sound of a shot
const char* GetShotSe(int id);

// The names are in LastWorld_tools.rso.
class BattleEffSe {
public:
    static const atn::EfpFile* GetApplyEfp(int id);    // 0x800EFBC4: mApplyEfp
    static const atn::EfpFile* GetLoopEfp(int id);     // 0x800EFC64: mLoopEfp
    static const atn::EffFile* GetBulletEff(int id);   // 0x800EFD04: mBulletEff
    static const atn::EfpFile* GetExplodeEfp(int id);  // 0x800EFDA0: mExplodeEfp
};

#endif  // BATTLEEFFSE_H
