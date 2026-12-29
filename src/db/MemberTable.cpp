#include "db/MemberTable.h"

#include <stdlib.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"

// Reads the members of the party. The file name is descriptive.

static const char* const sFileName = "/boot/member_list.csv";
static const char* const sCampFileName = "/boot/member_camp_list.csv";

static db::MemberTable* sMembers;
static int sMemberTableNum;

void LoadMemberTable() {
    atn::Csv csv;
    if (sMembers != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == '\0') {
            sMemberTableNum++;
        }
    }
    sMembers = new (MEMORY_TAG_12, "", "", 0) db::MemberTable[sMemberTableNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == '\0') {
            db::MemberTable* table = &sMembers[index];
            table->mChapter = atoi(csv.GetNextCell());
            csv.GetNextCell();
            csv.GetNextCell();
            table->mMembers[0] = 1;
            table->mMemberNum++;
            for (int i = 1; i < db::NUM_MEMBERS; i++) {
                const char* cell = csv.GetNextCell();
                table->mMembers[i] = cell[0] != '\0';
                if (table->mMembers[i]) {
                    table->mMemberNum++;
                }
            }
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);

    data = atn::Loader::sInstance->ReadFile(sCampFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == '\0') {
            db::MemberTable* table = db::GetMember(atoi(csv.GetNextCell()));
            if (table != 0) {
                csv.GetNextCell();
                csv.GetNextCell();
                table->mCampMembers[0] = 1;
                table->mCampMemberNum++;
                for (int i = 1; i < db::NUM_MEMBERS; i++) {
                    const char* cell = csv.GetNextCell();
                    table->mCampMembers[i] = cell[0] != '\0';
                    if (table->mCampMembers[i]) {
                        table->mCampMemberNum++;
                    }
                }
            }
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

db::MemberTable* db::GetMember(int chapter) {
    const db::MemberTable* last = &sMembers[sMemberTableNum - 1];
    int firstChapter = sMembers->mChapter;
    int lastChapter = last->mChapter;
    if (chapter <= firstChapter) {
        return sMembers;
    }
    if (lastChapter <= chapter) {
        return &sMembers[sMemberTableNum - 1];
    }
    for (int i = 1; i < sMemberTableNum; i++) {
        if (sMembers[i].mChapter > chapter) {
            return &sMembers[i - 1];
        }
    }
    return sMembers;
}
