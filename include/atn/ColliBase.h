#pragma once
#ifndef ATN_COLLIBASE_H
#define ATN_COLLIBASE_H

#include "atn/Vector3.h"
#include "atn/Sphere.h"
#include "atn/static_vector.h"

#include <string.h>

namespace atn {
class ColliBase;
struct ColliResult;
struct Triangle;
class Task;

// Kind of the surface of a triangle, sizeof 0x20. The name is in LastWorld_tools.rso, like those of the
// shapes below and of ColliResult; all are assigned by elimination.
struct ColliAttribute {
    // Bits of mFlags. Names descriptive. A query leaves out the surfaces that have a bit of its mask; the FLAG_PASS
    // names say who passes them. The bits 2 and 0x400 are not clear.
    enum {
        FLAG_PASS_SHOT = 4,
        FLAG_PASS_CAMERA = 8,
        FLAG_PASS_SIGHT = 0x10,     // lines that ask what is visible
        FLAG_PASS_PLAYER = 0x20,
        FLAG_PASS_FRIEND = 0x40,
        FLAG_PASS_ENEMY = 0x80,
        FLAG_STEEP = 0x100,         // the next ones become the ColliResult::HIT bits with these names
        FLAG_NO_SEAT = 0x200,
        FLAG_PASS_NPC = 0x800,
        FLAG_EXPLOSION_A = 0x1000,
        FLAG_EXPLOSION_B = 0x2000,
        FLAG_EXPLOSION_C = 0x4000,
        FLAG_CLIMB = 0x8000,
        FLAG_PASS_WATER = 0x10000,  // characters in water
        FLAG_PASS_BOSS = 0x20000,
        FLAG_SEAT = 0x40000,
        FLAG_PASS_CIRCLE = 0x80000  // magic circles
    };
    ColliAttribute() {
        mId = 0;
        mFlags = 0;
        mColor = 0;
        memset(mField0C, 0, sizeof(mField0C));
    }

    unsigned int GetAttributeId() const { return mId; }       // inlined in CharaTask::MoveLockOn
    unsigned int GetFlags() const { return mFlags; }          // inlined in ColliList::FindSphereHit

    unsigned int mId;           // +0x00, compared without a sign at 0x80320F58
    unsigned int mFlags;        // +0x04, bit flags, compared without a sign (0x8004F288)
    unsigned int mColor;        // +0x08, of the edges in the debug drawing (ColliTree::DrawNodeEdges)
    unsigned int mField0C[5];   // +0x0C, words (HcColliObjectReader::SwapChunks), never read
};

struct ColliPoint {
    float mX;
    float mY;
    float mZ;
};
// sizeof 0x18.
struct Segment {
    Vector3 mStart;  // +0x00, copied as a Vector3 by the constructor of BattleCharaTask (0x800E2C64)
    Vector3 mEnd;    // +0x0C
};
// sizeof 0x1C.
struct Capsule : Segment {
    float mRadius;  // +0x18
};
// A line without ends, sizeof 0x18.
struct Line {
    Vector3 mOrigin;     // +0x00
    Vector3 mDirection;  // +0x0C, length 1
};
// Result of a collision query, sizeof 0x50. Layout from ColliList::FindSegmentHit, which fills one; the
// constructor is inlined in ColliAttrManager::PlayEff and PlaySe.
// Member names without a source in their comment are descriptive.
struct ColliResult {
    // Values of mHitType. Names descriptive.
    enum {
        HIT_TYPE_NONE = 0,   // or a round shape
        HIT_TYPE_FACE = 1,
        HIT_TYPE_EDGE = 2,
        HIT_TYPE_CORNER = 3
    };
    // Bits of mFlags. Names descriptive, from ColliList::FindSegmentHit, the attributes of the surface and their uses.
    enum {
        HIT_GROUND = 0x1,
        HIT_CHARA = 0x2,
        HIT_STEEP = 0x4,
        HIT_STEEP_FRONT = 0x8,    // with HIT_STEEP: the surface faces the movement
        HIT_NO_SEAT = 0x10,       // CharaTask::SitDownAtEdge refuses it
        HIT_WALL = 0x20,
        HIT_EXPLOSION_A = 0x40,   // touching it causes an explosion, see CharaTask::CHARA_FLAG_EXPLOSION_A
        HIT_EXPLOSION_B = 0x80,
        HIT_CEILING = 0x100,
        HIT_EXPLOSION_C = 0x200,
        HIT_CLIMB = 0x400,        // a wall that can be climbed
        HIT_SEAT = 0x800          // CharaTask::SitDownAtEdge needs it
    };
    ColliResult() : mAttribute(0), mOwner(0), mFlags(0), mTriangle(0) {}

    // Inlined in CharaTask::MoveLockOn and MoveWithoutTurn, the names are descriptive.
    bool IsAttribute(unsigned int attribute) const {
        return mAttribute != 0 && mAttribute->GetAttributeId() == attribute;
    }
    int GetAttribute() const { return mAttribute != 0 ? mAttribute->GetAttributeId() : -1; }

    unsigned int mHitType;       // +0x00, 0 to 3, part of the shape that was hit; compared without a sign (0x8004DC2C)
    Vector3 mContact;            // +0x04
    Vector3 mPosition;           // +0x10, hit position (ColliAttrManager::PlayEff)
    Vector3 mContactNormal;      // +0x1C
    Vector3 mNormal;             // +0x28
    ColliAttribute* mAttribute;  // +0x34, its first word is the attribute id (ColliAttrManager::CheckAttr)
    ColliBase* mOwner;           // +0x38
    unsigned int mFlags;         // +0x3C, bit flags (0x803084DC)
    const Triangle* mTriangle;   // +0x40, the triangle of the hit in 0x80059660 and 0x8005AADC, else null
    Vector3 mSurfacePoint;       // +0x44
};
// Position in the collision grid, sizeof 0x0C. The name is in LastWorld_tools.rso, whose debug symbols have it between
// ColliBase and ColliAttribute, the type of its last member.
struct ColliAreaCheckInfo {
    ColliAreaCheckInfo() : mX(-1), mY(-1), mSize(-1) {}  // inlined in ColliList::FindSphereHits

    int mX;     // +0x00, -1: no position
    int mY;     // +0x04
    int mSize;  // +0x08
};
class ColliTree;

// The grid that sorts the objects by their position, sizeof 0x24.
struct ColliVec {
    ColliVec() : mTree(0) {}  // inlined in ColliList::CreateInstance

    const ColliTree* mTree;  // +0x00: the first active one, null without one (0x8004D1E0, 0x80058EE4)
    Vector3 mOrigin;         // +0x04: smallest corner of all active trees
    Vector3 mMax;            // +0x10: largest corner
    float mCellSize;         // +0x1C: along x and z
    int mCellNumX;           // +0x20: never read
};
class ColliBase {
public:
    // Bits of mFlags. Names descriptive, from ColliList and from the places that set them.
    enum {
        FLAG_ACTIVE = 1,
        FLAG_CHARA = 2,                 // belongs to a character
        FLAG_TREE = 4,                  // a ColliTree
        FLAG_GIMMICK = 8,
        FLAG_BIRD_VIEW = 0x20,          // only for the bird view
        FLAG_SOLID_CHARA = 0x40000000,  // ColliList::QUERY_NO_CHARA does not leave it out
        FLAG_UPRIGHT = 0x80000000       // a capsule that ColliList::QUERY_UPRIGHT tests as if it stood upright
    };
    ColliBase(int type = 1);
    virtual ~ColliBase();
    virtual int CollideSphere(ColliResult* entry, int count, Sphere* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideSegment(ColliResult* entry, int count, Segment* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideCapsule(ColliResult* entry, int count, Capsule* query,
                         unsigned int mask, unsigned int attribute);
    // Draws the shape; the arguments go to the draw command of ColliObject and ColliTree.
    virtual void Draw(int unused1, int color, int attrColor, int unused2);
    virtual void UpdateGridPos(const ColliVec* vec);

    // 0x80056EB0, name descriptive: is this object near the position
    bool IsNearGridPos(const ColliAreaCheckInfo& position) const;

    unsigned int GetFlags() const { return mFlags; }
    int IsCharaColli() const { return (mFlags & FLAG_CHARA) != 0; }  // 0x801A03F4, name descriptive
    void SetFlags(unsigned int flags) { mFlags |= flags; }
    Task* GetOwner() const { return mOwner; }              // 0x801A0400
    void SetOwner(Task* owner) { mOwner = owner; }
    int GetAttributeFlags() const { return mData.mFlags; }      // inlined in 0x8004CD5C, name descriptive
    void ClearGridPos() {  // inlined in ColliList::UpdateActives, name descriptive
        mAreaInfo.mX = -1;
        mAreaInfo.mY = -1;
        mAreaInfo.mSize = -1;
    }
    void SetAttributeFlags(int flags) { mData.mFlags = flags; }
    void SetFlag(unsigned int flag, int on) {  // inlined at 0x80395C80, name descriptive
        if (on != 0) {
            mFlags |= flag;
        } else {
            mFlags &= ~flag;
        }
    }
    void SetAttributeId(unsigned int id) { mData.mId = id; }       // inlined at 0x80395C70, name descriptive
    void ClearFlags(unsigned int flags) { mFlags &= ~flags; }
    void SetUpright(int upright) {  // 0x80338CDC, the name is descriptive
        if (upright) {
            mFlags |= FLAG_UPRIGHT;
        } else {
            mFlags &= ~FLAG_UPRIGHT;
        }
    }

protected:
    int mType;                 // +0x04: 0 sphere, 1 capsule, 2 box, 3 ColliObject, 4 ColliTree
    unsigned int mFlags;              // +0x08
    Task* mOwner;              // +0x0C
    ColliAreaCheckInfo mAreaInfo;  // +0x10
    ColliAttribute mData;      // +0x1C
};

// Every live collision object, sizeof 0x9038 (0x8004C9B4). Member and class names are descriptive, not recovered.
class ColliList {
public:
    // Bits of the mask of a query; the bits below are those of ColliAttribute::mFlags. Names descriptive. 0x10000000 is
    // not clear.
    enum {
        QUERY_ATTRIBUTE_MASK = 0xFFFFFF,
        QUERY_UPRIGHT = 0x800000,          // see ColliBase::FLAG_UPRIGHT
        QUERY_STEPS = 0x1000000,           // a sphere moves in small steps
        QUERY_RETRY_STEPS = 0x2000000,     // the same, only after a hit
        QUERY_ATTRIBUTE = 0x4000000,       // only surfaces with the attribute id of the caller
        QUERY_ONLY_BIRD_VIEW = 0x8000000,
        QUERY_ONLY_TREE = 0x20000000,
        QUERY_ONLY_CHARA = 0x40000000,
        QUERY_NO_CHARA = 0x80000000
    };
    ColliList() : mMaxHitHeight(-1.0f), mUseMaxHitHeight(0), mIsOffline(1) {}  // inlined in ColliList::CreateInstance

    static void CreateInstance();   // 0x8004C9B4, name descriptive: creates the one object
    bool Add(ColliBase* colli);     // 0x8004CB70
    void Remove(ColliBase* colli);  // 0x8004CBB0

    static ColliList* GetInstance();  // 0x801404F8

    static ColliList* instance_;  // 0x8087EE98, name descriptive as in the sister classes

    // All hits of a shape with the active objects. Return the number of entries.
    int FindSphereHits(ColliResult* entry, int count, Sphere* query, unsigned int mask, const ColliBase* ignore,
                       int attribute);  // 0x8004CCA0, name descriptive
    int FindSphereHitsAt(ColliResult* entry, int count, Sphere* query, unsigned int mask, const ColliBase* ignore,
                         int attribute, const ColliAreaCheckInfo& position);  // 0x8004CD5C, name descriptive
    int FindSegmentHitsAt(ColliResult* entry, int count, Segment* query, unsigned int mask, const ColliBase* ignore,
                          int attribute, const ColliAreaCheckInfo& position);  // 0x8004CF3C, name descriptive
    void UpdateActives();  // 0x8004D124, name descriptive: collects the active objects again
    // Draws the objects, either all with FLAG_BIRD_VIEW or all without it.
    // 0x8004D258, name descriptive
    void DrawObjects(int unused1, int color, int attrColor, int unused2, int drawBirdView);

    // Moves a sphere from start by move and finds where it stops. The results may be null.
    int FindSphereHitPosition(Vector3* hit, const Vector3& start, const Vector3& move, float radius, unsigned int mask,
                              const ColliBase* ignore, int attribute);  // 0x8004D314, name descriptive
    int FindSphereHit(ColliResult* result, const Vector3& start, const Vector3& move, float radius, unsigned int mask,
                      const ColliBase* ignore, int attribute);  // 0x8004D388, name descriptive
    // Finds what the line from start to end hits first. The results may be null.
    int FindSegmentHitPosition(Vector3* hit, const Vector3& start, const Vector3& end, unsigned int mask,
                               const ColliBase* ignore, int attribute);  // 0x8004ECC0, name descriptive
    int FindSegmentHit(ColliResult* result, const Vector3& start, const Vector3& end, unsigned int mask,
                       const ColliBase* ignore, int attribute);  // 0x8004ED34, name descriptive

    void SetOffline(int isOffline) { mIsOffline = isOffline; }  // inlined in 0x80365C94, name descriptive
    ColliResult* GetEntries() { return mEntries; }  // inlined in gmk::Lemon::CheckHit, name descriptive

private:
    int FindHits(ColliResult* entry, int count, Segment* query, unsigned int mask, const ColliBase* ignore,
                 int attribute);

    static_vector<ColliBase*, 0x800> mItems;    // +0x0000
    static_vector<ColliBase*, 0x800> mActives;  // +0x2004, filled by ColliList::UpdateActives
    ColliResult mEntries[0x100];                // +0x4008, hits of the current query
    ColliVec mGrid;                             // +0x9008
    float mMaxHitHeight;                        // +0x902C, height limit of the hits of a line (0x8004F054)
    int mUseMaxHitHeight;                       // +0x9030, 0: no height limit
    int mIsOffline;                             // +0x9034, 1 at first, 0 while a network game runs (0x80365C94)
};

}  // namespace atn

// The one ColliList; the name of the pointer is descriptive.
inline atn::ColliList* atn::ColliList::GetInstance() { return instance_; }    // 0x801404F8

#endif  // ATN_COLLIBASE_H
