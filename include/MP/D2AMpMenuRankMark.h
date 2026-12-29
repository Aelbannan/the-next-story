#pragma once
#ifndef MP_D2AMPMENURANKMARK_H
#define MP_D2AMPMENURANKMARK_H

#include "atn/D2ARect.h"
#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"

namespace atn {
class D2A_Task;
}  // namespace atn

namespace MP {

// Marks of the online rank, shared by the menus. sizeof 0xC8 (0x804AEFE0). The constructor is inlined in
// MP::D2AMpMenu::D2AMpMenu, vtable 0x80790A78. The class name is from RTTI; member names are descriptive, method names
// are descriptive or keep their address.
class D2AMpMenuRankMark : public atn::Task {
public:
    enum {
        COLOR_NUM = 8,
        MARK_NUM = 3
    };

    static D2AMpMenuRankMark* Create(atn::Task* parent);  // creates the instance when needed, inlined in 0x804AE888

    static D2AMpMenuRankMark* instance_;  // 0x8087F5A0, name descriptive as in the sister classes

    explicit D2AMpMenuRankMark(atn::Task* parent);
    virtual ~D2AMpMenuRankMark();  // slot 0, 0x804B4304
    virtual bool Query();          // slot 1, 0x804B43A8

    void ReadRankMarkTable();  // 0x804B4400, name descriptive: reads rank_mark_table.csv
    void PlayMark(int index, float step, int loop);  // 0x804B4678, name descriptive: plays a mark, -1 for all
    void ShowMark(int index);                          // 0x804B4700, name descriptive: shows a mark, -1 for all
    void HideMark(int index);                          // 0x804B4770, name descriptive: hides a mark, -1 for all
    // 0x804B47E0, name descriptive: the mark of a rank; -1 for the own one
    void SetMarkRank(int exp, int index);
    void SetMarkRect(atn::D2ARect rect, int index);    // 0x804B49C0, name descriptive: moves a mark
    void SetRankColor(int exp, int index);             // 0x804B49E0, name descriptive

private:
    // Colors of a mark, 0xRRGGBB. sizeof 0xC.
    struct MarkColor {
        unsigned int mBase;     // +0x00
        unsigned int mPattern;  // +0x04
        unsigned int mSword;    // +0x08
    };

    // Line of the table for one rank, sizeof 0x10.
    struct Rank {
        unsigned int mColor;    // +0x00, index in mColors
        unsigned int mPattern;  // +0x04
        unsigned int mSword;    // +0x08
        unsigned int mDrawNum;  // +0x0C, how many of the four parts are drawn
    };

    atn::LH_Binary mTable;            // +0x48, rank_mark_table.csv
    MarkColor mColors[COLOR_NUM];     // +0x50
    atn::SimpleArray<Rank> mRanks;    // +0xB0
    atn::D2A_Task* mMarks[MARK_NUM];  // +0xB8, online_rank_mark.d2a
    int mUnkC4;                       // +0xC4, never used
};

}  // namespace MP

#endif  // MP_D2AMPMENURANKMARK_H
