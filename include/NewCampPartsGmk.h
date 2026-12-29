#pragma once
#ifndef NEWCAMPPARTSGMK_H
#define NEWCAMPPARTSGMK_H

#include "NewCampPartsBase.h"
#include "atn/EfpFile.h"
#include "boost/scoped_array.hpp"

// sizeof 0x138. Creator 0x805128C4 with the constructor inlined in it, destructor 0x80512A88, vtable 0x80793320.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members without another source are descriptive.
class NewCampPartsGmk : public NewCampPartsBase {
public:
    enum { PART_NUM = 13 };

    // sizeof 0x40, constructor 0x80512A38. The type name is descriptive.
    struct GmkPart : public LayoutPart {};

    explicit NewCampPartsGmk(NewCampTask* parent);
    virtual ~NewCampPartsGmk();          // slot 0, 0x80512A88
    virtual void Execute();              // slot 2, 0x80512C74
    virtual void Draw();                 // slot 3, 0x80512C78
    virtual void SetMap(MapTask* map);   // slot 5, 0x80512B48
    virtual void Open();                 // slot 7, 0x80512C7C
    virtual void Close();                // slot 8, 0x80512C80
    virtual int IsLoading();             // slot 17, 0x80512B18

    void StartPageEffects(int pageNo);           // 0x80512C94, name descriptive
    void StartBack(int backType, int pageNo);    // 0x80513024, name descriptive

    // 0x805128C4. Named like the creators in LastWorld_tools.rso.
    static NewCampPartsGmk* SetTask(NewCampTask* parent);

    boost::scoped_array<GmkPart> mBackParts;  // +0xD4, 0x80512930: the layouts of the background
    atn::EfpFile mEfps[8];              // +0xD8, array built at 0x80512948
};

#endif  // NEWCAMPPARTSGMK_H
