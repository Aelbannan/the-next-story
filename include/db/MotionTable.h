#pragma once
#ifndef DB_MOTIONTABLE_H
#define DB_MOTIONTABLE_H

// db::GetMotionIdFromMotionName is in db/MapTable.h.
// 0x80217E18, name descriptive: prepares the tables, reads /boot/hair_back_control.csv
void LoadMotionTable();
// 0x8021823C, name descriptive: name of a gimmick motion, 0 if there is none
const char* GetGimmickMotionName(int no);
// 0x80218260, name descriptive: motion for a mouth shape, for atn::LipSyncControl
int GetMouthMotionNo(int no);
// 0x80218268, name descriptive: selects the motions that a map uses
void SelectMapMotions(int mapType, int mapNo, int subNo);
const unsigned char* GetUsedMotions();                    // 0x802185F4, name descriptive: whether each motion is used
// 0x802185FC, name descriptive: 1 if the back hair of a model has to be controlled (not proven)
int NeedsBackHairControl(const char* name);

namespace db {
const char* GetMotionNameFromMotionId(int no);  // 0x80218218: name of a motion, 0 if there is none
}  // namespace db

#endif  // DB_MOTIONTABLE_H
