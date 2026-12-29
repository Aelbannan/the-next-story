#include "atn/ColliBase.h"

#include <algorithm>
#include <float.h>
#include <math.h>
#include <types.h>

#include "MemoryTag.h"
#include "atn/ColliTree.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"

// The list of all collision objects. The file name is descriptive. It has its own constant pool
// (0x808808D0-0x80880930).
namespace atn {

void ColliList::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) ColliList();
    }
}

bool ColliList::Add(ColliBase* colli) {
    if (mItems.full()) {
        return false;
    }
    mItems.push_back(colli);
    return true;
}

void ColliList::Remove(ColliBase* colli) {
    ColliBase** item = std::find(mItems.begin(), mItems.end(), colli);
    if (item != mItems.end()) {
        mItems.erase(item);
    }
    ColliBase** active = std::find(mActives.begin(), mActives.end(), colli);
    if (active != mActives.end()) {
        mActives.erase(active);
    }
}

int ColliList::FindSphereHits(ColliResult* entry, int count, Sphere* query, unsigned int mask, const ColliBase* ignore,
                              int attribute) {
    ColliAreaCheckInfo position;
    float width = mGrid.mCellSize;
    float scale = 1.0f / width;
    Vector3 place = query->mCenter - mGrid.mOrigin;
    place *= scale;
    position.mX = (int)place.x;
    position.mY = (int)place.z;
    position.mSize = (int)(query->mRadius / width) + 1;
    return FindSphereHitsAt(entry, count, query, mask, ignore, attribute, position);
}

int ColliList::FindSphereHitsAt(ColliResult* entry, int count, Sphere* query, unsigned int mask,
                                const ColliBase* ignore, int attribute, const ColliAreaCheckInfo& position) {
    unsigned int attributes = mask & QUERY_ATTRIBUTE_MASK;
    if ((mask & QUERY_ATTRIBUTE) != QUERY_ATTRIBUTE) {
        attribute = -1;
    }
    int total = 0;
    for (unsigned int i = 0; i < mActives.size(); i++) {
        ColliBase* colli = mActives[i];
        if (colli == ignore) {
            continue;
        }
        if ((mask & QUERY_NO_CHARA) == QUERY_NO_CHARA &&
            (colli->GetFlags() & ColliBase::FLAG_CHARA) == ColliBase::FLAG_CHARA &&
            (colli->GetFlags() & ColliBase::FLAG_SOLID_CHARA) != ColliBase::FLAG_SOLID_CHARA) {
            continue;
        }
        if ((mask & QUERY_NO_CHARA) == QUERY_NO_CHARA && (colli->GetFlags() & 0x10) == 0x10) {
            continue;
        }
        if ((mask & QUERY_ONLY_CHARA) == QUERY_ONLY_CHARA &&
            (colli->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
            continue;
        }
        if ((mask & QUERY_ONLY_TREE) == QUERY_ONLY_TREE &&
            (colli->GetFlags() & ColliBase::FLAG_TREE) != ColliBase::FLAG_TREE) {
            continue;
        }
        if ((mask & 0x10000000) == 0x10000000 && (colli->GetFlags() & 0x10) != 0x10) {
            continue;
        }
        if ((mask & QUERY_ONLY_BIRD_VIEW) == QUERY_ONLY_BIRD_VIEW &&
            (colli->GetFlags() & ColliBase::FLAG_BIRD_VIEW) != ColliBase::FLAG_BIRD_VIEW) {
            continue;
        }
        if ((mask & QUERY_ONLY_BIRD_VIEW) != QUERY_ONLY_BIRD_VIEW &&
            (colli->GetFlags() & ColliBase::FLAG_BIRD_VIEW) == ColliBase::FLAG_BIRD_VIEW) {
            continue;
        }
        if ((attributes & colli->GetAttributeFlags()) != 0) {
            continue;
        }
        if (!colli->IsNearGridPos(position)) {
            continue;
        }
        int num = colli->CollideSphere(entry, count - total, query, attributes, attribute);
        total += num;
        if (total >= count) {
            return total;
        }
        entry += num;
    }
    return total;
}

int ColliBase::CollideSphere(ColliResult*, int, Sphere*, unsigned int, unsigned int) {
    return 0;
}

int ColliList::FindSegmentHitsAt(ColliResult* entry, int count, Segment* query, unsigned int mask,
                                 const ColliBase* ignore, int attribute, const ColliAreaCheckInfo& position) {
    unsigned int attributes = mask & QUERY_ATTRIBUTE_MASK;
    if ((mask & QUERY_ATTRIBUTE) != QUERY_ATTRIBUTE) {
        attribute = -1;
    }
    int total = 0;
    for (unsigned int i = 0; i < mActives.size(); i++) {
        ColliBase* colli = mActives[i];
        if (colli == ignore) {
            continue;
        }
        if ((mask & QUERY_NO_CHARA) == QUERY_NO_CHARA &&
            (colli->GetFlags() & ColliBase::FLAG_CHARA) == ColliBase::FLAG_CHARA &&
            (colli->GetFlags() & ColliBase::FLAG_SOLID_CHARA) != ColliBase::FLAG_SOLID_CHARA) {
            continue;
        }
        if ((mask & QUERY_NO_CHARA) == QUERY_NO_CHARA && (colli->GetFlags() & 0x10) == 0x10) {
            continue;
        }
        if ((mask & QUERY_ONLY_CHARA) == QUERY_ONLY_CHARA &&
            (colli->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
            continue;
        }
        if ((mask & QUERY_ONLY_TREE) == QUERY_ONLY_TREE &&
            (colli->GetFlags() & ColliBase::FLAG_TREE) != ColliBase::FLAG_TREE) {
            continue;
        }
        if ((mask & 0x10000000) == 0x10000000 && (colli->GetFlags() & 0x10) != 0x10) {
            continue;
        }
        if ((mask & QUERY_ONLY_BIRD_VIEW) == QUERY_ONLY_BIRD_VIEW &&
            (colli->GetFlags() & ColliBase::FLAG_BIRD_VIEW) != ColliBase::FLAG_BIRD_VIEW) {
            continue;
        }
        if ((mask & QUERY_ONLY_BIRD_VIEW) != QUERY_ONLY_BIRD_VIEW &&
            (colli->GetFlags() & ColliBase::FLAG_BIRD_VIEW) == ColliBase::FLAG_BIRD_VIEW) {
            continue;
        }
        if ((attributes & colli->GetAttributeFlags()) != 0) {
            continue;
        }
        if (!colli->IsNearGridPos(position)) {
            continue;
        }
        int num = colli->CollideSegment(entry, count - total, query, attributes, attribute);
        total += num;
        if (total >= count) {
            return total;
        }
        entry += num;
    }
    return total;
}

// Like 0x8004CCA0, but for a line. Inlined in ColliList::FindSegmentHit, the name is descriptive.
int ColliList::FindHits(ColliResult* entry, int count, Segment* query, unsigned int mask,
                        const ColliBase* ignore, int attribute) {
    ColliAreaCheckInfo position;
    Vector3 start = query->mStart - mGrid.mOrigin;
    Vector3 end = query->mEnd - mGrid.mOrigin;
    Vector3 place = (end + start) * 0.5f;
    float length = 0.5f * (query->mStart - query->mEnd).GetLength();
    float width = mGrid.mCellSize;
    float scale = 1.0f / width;
    place *= scale;
    position.mX = (int)place.x;
    position.mY = (int)place.z;
    position.mSize = (int)(length / width) + 1;
    return FindSegmentHitsAt(entry, count, query, mask, ignore, attribute, position);
}

int ColliBase::CollideSegment(ColliResult*, int, Segment*, unsigned int, unsigned int) {
    return 0;
}

int ColliBase::CollideCapsule(ColliResult*, int, Capsule*, unsigned int, unsigned int) {
    return 0;
}

void ColliList::UpdateActives() {
    mGrid.mTree = 0;
    for (unsigned int i = 0; i < mItems.size(); i++) {
        ColliBase* colli = mItems[i];
        if ((colli->GetFlags() & ColliBase::FLAG_ACTIVE) == ColliBase::FLAG_ACTIVE &&
            (colli->GetFlags() & ColliBase::FLAG_TREE) == ColliBase::FLAG_TREE) {
            static_cast<ColliTree*>(colli)->InitGrid(&mGrid);
        }
    }
    mActives.clear();
    for (unsigned int i = 0; i < mItems.size(); i++) {
        ColliBase* colli = mItems[i];
        if ((colli->GetFlags() & ColliBase::FLAG_ACTIVE) == ColliBase::FLAG_ACTIVE) {
            mActives.push_back(colli);
            if (mGrid.mTree) {
                colli->UpdateGridPos(&mGrid);
            } else {
                colli->ClearGridPos();
            }
        }
    }
}

void ColliBase::UpdateGridPos(const ColliVec*) {}

void ColliList::DrawObjects(int unused1, int color, int attrColor, int unused2, int drawBirdView) {
    for (unsigned int i = 0; i < mItems.size(); i++) {
        ColliBase* colli = mItems[i];
        if ((colli->GetFlags() & ColliBase::FLAG_ACTIVE) != ColliBase::FLAG_ACTIVE) {
            continue;
        }
        if (drawBirdView && (colli->GetFlags() & ColliBase::FLAG_BIRD_VIEW) != ColliBase::FLAG_BIRD_VIEW) {
            continue;
        }
        if (!drawBirdView && (colli->GetFlags() & ColliBase::FLAG_BIRD_VIEW) == ColliBase::FLAG_BIRD_VIEW) {
            continue;
        }
        colli->Draw(unused1, color, attrColor, unused2);
    }
}

void ColliBase::Draw(int, int, int, int) {}

int ColliList::FindSphereHitPosition(Vector3* hit, const Vector3& start, const Vector3& move, float radius,
                                     unsigned int mask, const ColliBase* ignore, int attribute) {
    ColliResult entry;
    if (FindSphereHit(&entry, start, move, radius, mask, ignore, attribute) != 0) {
        if (hit != 0) {
            *hit = entry.mPosition;
        }
        return 1;
    }
    return 0;
}

// Flags of a result that come from the attributes of the surface. Some of them also keep the point of the hit.
// Inlined in ColliList::FindSphereHit and FindSegmentHit, the name is descriptive.
static inline unsigned int GetSurfaceFlags(const ColliResult& entry, int isOffline, const Vector3& direction,
                                           Vector3* point) {
    unsigned int flags = 0;
    if (entry.mAttribute != 0) {
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_STEEP) == ColliAttribute::FLAG_STEEP) {
            flags |= ColliResult::HIT_STEEP;
            if (isOffline) {
                flags |= ColliResult::HIT_GROUND;
            }
            if (entry.mNormal.Dot(direction) < -0.8660254f) {
                flags |= ColliResult::HIT_STEEP_FRONT;
            }
        }
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_NO_SEAT) == ColliAttribute::FLAG_NO_SEAT) {
            flags |= ColliResult::HIT_NO_SEAT;
        }
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_EXPLOSION_A) == ColliAttribute::FLAG_EXPLOSION_A) {
            flags |= ColliResult::HIT_EXPLOSION_A;
            *point = entry.mContact;
        }
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_EXPLOSION_B) == ColliAttribute::FLAG_EXPLOSION_B) {
            flags |= ColliResult::HIT_EXPLOSION_B;
            *point = entry.mContact;
        }
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_EXPLOSION_C) == ColliAttribute::FLAG_EXPLOSION_C) {
            flags |= ColliResult::HIT_EXPLOSION_C;
            *point = entry.mContact;
        }
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_CLIMB) == ColliAttribute::FLAG_CLIMB) {
            flags |= ColliResult::HIT_CLIMB;
        }
        if ((entry.mAttribute->GetFlags() & ColliAttribute::FLAG_SEAT) == ColliAttribute::FLAG_SEAT) {
            flags |= ColliResult::HIT_SEAT;
        }
    }
    return flags;
}

int ColliList::FindSphereHit(ColliResult* result, const Vector3& start, const Vector3& move, float radius,
                             unsigned int mask, const ColliBase* ignore, int attribute) {
    if (radius <= 0.0f) {
        return 0;
    }
    int maxHits;
    int steps;
    Sphere sphere;
    Vector3 velocity = move;
    int isHit = 0;
    ColliResult* entries = mEntries;
    unsigned int state = 0;
    ColliAttribute* colliAttribute = 0;
    sphere.mCenter = start;
    sphere.mRadius = radius;
    Vector3 up(0.0f, 1.0f, 0.0f);
    float moveSquareLength = velocity.GetSquareLength();
    Vector3 direction = moveSquareLength > 0.0001f ? velocity.GetNormalize() : up;
    ColliBase* owner = 0;
    ColliResult hits[8];
    Vector3 point(0.0f, 0.0f, 0.0f);

    if (moveSquareLength > 0.25f * (radius * radius)) {
        ColliResult entry;
        Vector3 end = velocity + start;
        if (FindSegmentHit(&entry, start, end, mask | QUERY_UPRIGHT, ignore, attribute)) {
            velocity = entry.mContact - start;
            float length = velocity.GetLength();
            if (length > 0.01f) {
                velocity -= velocity.GetNormalize() * MIN(0.5f * radius, 0.95f * length);
            }
            if (entry.mNormal.Dot(up) > 0.70710677f) {
                if (entry.mAttribute != 0) {
                    colliAttribute = entry.mAttribute;
                }
                if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                    state |= ColliResult::HIT_GROUND;
                }
            } else if (entry.mNormal.Dot(up) < -0.70710677f) {
                if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                    state |= ColliResult::HIT_CEILING;
                }
            } else if (entry.mOwner != 0 &&
                       (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                state |= ColliResult::HIT_WALL;
            }
            if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) == ColliBase::FLAG_CHARA) {
                state |= ColliResult::HIT_CHARA;
                owner = entry.mOwner;
            }
            state |= GetSurfaceFlags(entry, mIsOffline, direction, &point);
        }
    }

    maxHits = 4;
    if ((mask & ColliAttribute::FLAG_PASS_PLAYER) == ColliAttribute::FLAG_PASS_PLAYER) {
        maxHits = 8;
    }
    if ((mask & QUERY_STEPS) == QUERY_STEPS) {
        steps = MIN(8, MAX(1, (int)(velocity.GetLength() / (0.2f * radius))));
    } else {
        steps = 1;
    }
    float rate = 1.0f / steps;
    Vector3 stepMove = velocity * rate;
    for (int step = 0; step < steps; step++) {
        velocity = stepMove;
        int num = 0;
        while (num < maxHits) {
            Vector3 last = sphere.mCenter;
            sphere.mCenter += velocity;
            int count = FindSphereHits(entries, ARRAY_SIZE(mEntries), &sphere, mask, ignore, attribute);
            if (count == 0) {
                break;
            }

            // The nearest hit, surfaces before edges and corners.
            float nearest = 1e16f;
            int index = -1;
            unsigned int nearestType = 4;
            for (int i = 0; i < count; i++) {
                if ((entries[i].mAttribute->GetFlags() & 0x400) == 0x400) {
                    state |= ColliResult::HIT_STEEP;
                    continue;
                }
                if (nearestType >= entries[i].mHitType) {
                    float squareDistance = last.GetSquareDistance(entries[i].mContact);
                    for (int j = 0; j < num; j++) {
                        if (hits[j].mTriangle == entries[i].mTriangle) {
                            squareDistance += 4.0f * (radius * radius);
                        }
                    }
                    if (nearestType > entries[i].mHitType || nearest > squareDistance) {
                        nearest = squareDistance;
                        nearestType = entries[i].mHitType;
                        index = i;
                    }
                }
            }
            if (index < 0) {
                break;
            }

            // The nearest other wall.
            float cosine = 0.0f;
            float secondNearest = 1e16f;
            int isOldWall = 0;
            int second = -1;
            for (int i = 0; i < count; i++) {
                if ((entries[i].mAttribute->GetFlags() & 0x400) == 0x400 || i == index ||
                    entries[i].mHitType != ColliResult::HIT_TYPE_FACE) {
                    continue;
                }
                float squareDistance = last.GetSquareDistance(entries[i].mContact);
                if (secondNearest > squareDistance && entries[i].mNormal.Dot(up) < 0.25881904f) {
                    float dot = entries[index].mNormal.Dot(entries[i].mNormal);
                    if (dot > -0.9659258f && dot < 0.9659258f) {
                        secondNearest = squareDistance;
                        second = i;
                        cosine = dot;
                    }
                }
            }

            float upDot = entries[index].mNormal.Dot(up);
            hits[num] = entries[index];
            int found = -1;
            for (int i = 0; i < num; i++) {
                if (hits[i].mTriangle == hits[num].mTriangle) {
                    found = i;
                    break;
                }
            }
            if (found >= 0) {
                if (entries[index].mHitType == ColliResult::HIT_TYPE_FACE) {
                    if (upDot < 0.25881904f && num >= 2) {
                        int other = -1;
                        for (int i = 0; i < num; i++) {
                            if (hits[i].mHitType == ColliResult::HIT_TYPE_FACE &&
                                hits[i].mTriangle != entries[index].mTriangle &&
                                hits[i].mNormal.Dot(up) < 0.25881904f) {
                                float dot = entries[index].mNormal.Dot(hits[i].mNormal);
                                if (dot > -0.9659258f && dot < 0.9659258f) {
                                    cosine = dot;
                                    other = i;
                                    break;
                                }
                            }
                        }
                        if (other >= 0) {
                            isOldWall = 1;
                            second = index == 0;
                            entries[second] = hits[other];
                        }
                    }
                } else if ((mask & ColliAttribute::FLAG_PASS_PLAYER) != ColliAttribute::FLAG_PASS_PLAYER) {
                    break;
                }
            }
            num++;
            isHit = 1;

            // Between two walls the sphere stops where it touches both.
            int isSliding = 1;
            if (second >= 0 && entries[index].mHitType == ColliResult::HIT_TYPE_FACE && upDot < 0.25881904f) {
                float halfCosine = (float)cos(0.5f * (float)acos(cosine));
                Vector3 middle = entries[index].mNormal + entries[second].mNormal;
                if (middle.GetSquareLength() > 1e-05f) {
                    middle.Normalize();
                    Vector3 flat(direction.x, 0.0f, direction.z);
                    if (isOldWall || (flat.GetSquareLength() > 1e-05f &&
                                      flat.GetNormalize().Dot(-middle) >= halfCosine)) {
                        Line wall;
                        wall.mOrigin = entries[index].mContact;
                        wall.mOrigin.y = 0.0f;
                        wall.mDirection = entries[index].mNormal.Cross(up);
                        Line otherWall;
                        otherWall.mOrigin = entries[second].mContact;
                        otherWall.mOrigin.y = 0.0f;
                        otherWall.mDirection = entries[second].mNormal.Cross(up);
                        Vector3 position = entries[index].mPosition;
                        position.y = 0.0f;
                        if (GetSquareDistance(position, otherWall, 0) < sphere.mRadius * sphere.mRadius) {
                            Segment line;
                            GetSquareDistance(wall, otherWall, &line);
                            Vector3 corner = (line.mStart + line.mEnd) * 0.5f;
                            Vector3 toWall = wall.mOrigin - corner;
                            Vector3 toOtherWall = otherWall.mOrigin - corner;
                            Vector3 toMiddle = toWall + toOtherWall;
                            if (toMiddle.GetSquareLength() > 1e-05f && toMiddle.Dot(middle) > 0.0f) {
                                Vector3 center = middle * ((0.01f + sphere.mRadius) / halfCosine) + corner;
                                center.y = sphere.mCenter.y;
                                if ((sphere.mCenter - center).GetSquareLength() < sphere.mRadius * sphere.mRadius) {
                                    isSliding = 0;
                                    sphere.mCenter = center;
                                    velocity.Set(0.0f, 0.0f, 0.0f);
                                }
                            }
                        }
                    }
                }
            }
            if (isSliding) {
                if (upDot > 0.5f && entries[index].mOwner != 0 &&
                    (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA &&
                    entries[index].mHitType == ColliResult::HIT_TYPE_FACE) {
                    // On the ground it only moves up.
                    float distance = (float)sqrt(nearest);
                    float height = distance / upDot;
                    float offset = radius * height / distance - height;
                    offset += 1e-07f;
                    sphere.mCenter.y += offset;
                    if (sphere.mCenter.y < 0.001f + entries[index].mPosition.y) {
                        sphere.mCenter.y = 0.001f + entries[index].mPosition.y;
                    }
                    velocity.Set(0.0f, 0.0f, 0.0f);
                } else {
                    velocity = sphere.mCenter - entries[index].mPosition;
                    Vector3 offset = entries[index].mContactNormal * 0.001f;
                    sphere.mCenter = entries[index].mPosition + offset;
                    Vector3 blocked = entries[index].mContactNormal * velocity.Dot(entries[index].mContactNormal);
                    velocity -= blocked;
                }
            }

            if (upDot > 0.70710677f) {
                if (entries[index].mAttribute != 0) {
                    colliAttribute = entries[index].mAttribute;
                }
                if (entries[index].mOwner != 0 &&
                    (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                    state |= ColliResult::HIT_GROUND;
                }
            } else if (upDot < -0.70710677f) {
                if (entries[index].mOwner != 0 &&
                    (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                    state |= ColliResult::HIT_CEILING;
                }
            } else if (entries[index].mOwner != 0 &&
                       (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                state |= ColliResult::HIT_WALL;
            }
            if (entries[index].mOwner != 0 &&
                (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) == ColliBase::FLAG_CHARA) {
                state |= ColliResult::HIT_CHARA;
                owner = entries[index].mOwner;
            }
            state |= GetSurfaceFlags(entries[index], mIsOffline, direction, &point);
        }
    }

    // Did it go through something on the whole way.
    int isMoved = 0;
    Vector3 way = sphere.mCenter - start;
    if (way.GetSquareLength() > 0.25f * (radius * radius)) {
        way.Normalize();
        ColliResult entry;
        Vector3 end = sphere.mCenter + way * radius;
        if (FindSegmentHit(&entry, start, end, mask | QUERY_NO_CHARA, ignore, attribute)) {
            sphere.mCenter = entry.mContact + entry.mContactNormal * radius;
            if (entry.mNormal.Dot(up) > 0.70710677f) {
                if (entry.mAttribute != 0) {
                    colliAttribute = entry.mAttribute;
                }
                if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                    state |= ColliResult::HIT_GROUND;
                }
            } else if (entry.mNormal.Dot(up) < -0.70710677f) {
                if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                    state |= ColliResult::HIT_CEILING;
                }
            } else if (entry.mOwner != 0 &&
                       (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                state |= ColliResult::HIT_WALL;
            }
            if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & ColliBase::FLAG_CHARA) == ColliBase::FLAG_CHARA) {
                state |= ColliResult::HIT_CHARA;
                owner = entry.mOwner;
            }
            state |= GetSurfaceFlags(entry, mIsOffline, direction, &point);
        }
        isMoved = 1;
    }

    if (result != 0) {
        result->mPosition = sphere.mCenter;
        result->mContact = sphere.mCenter;
        result->mAttribute = colliAttribute;
        result->mFlags = state;
        result->mOwner = owner;
        result->mSurfacePoint = point;
        float limit = 10000.0f + (radius * radius + move.GetSquareLength());
        if (!((result->mPosition.x - start.x) * (result->mPosition.x - start.x) < limit &&
              (result->mPosition.y - start.y) * (result->mPosition.y - start.y) < limit &&
              (result->mPosition.z - start.z) * (result->mPosition.z - start.z) < limit)) {
            result->mPosition = start;
            result->mContact = start;
            result->mAttribute = 0;
            result->mFlags = 0;
            result->mOwner = 0;
            return 0;
        }
    }

    if (result != 0 && isHit && (isMoved || (state & ColliResult::HIT_CHARA) == ColliResult::HIT_CHARA)) {
        if ((mask & QUERY_RETRY_STEPS) == QUERY_RETRY_STEPS && (mask & QUERY_STEPS) != QUERY_STEPS) {
            velocity = sphere.mCenter - start;
            if (velocity.GetSquareLength() > 0.04f * (radius * radius)) {
                FindSphereHit(result, start, velocity, radius, mask | QUERY_STEPS | QUERY_NO_CHARA, ignore, attribute);
                result->mAttribute = colliAttribute;
                result->mFlags = state;
                result->mOwner = owner;
                result->mSurfacePoint = point;
            }
        }
    }
    return isHit;
}

int ColliList::FindSegmentHitPosition(Vector3* hit, const Vector3& start, const Vector3& end, unsigned int mask,
                                      const ColliBase* ignore, int attribute) {
    ColliResult entry;
    if (FindSegmentHit(&entry, start, end, mask, ignore, attribute) != 0) {
        if (hit != 0) {
            *hit = entry.mPosition;
        }
        return 1;
    }
    return 0;
}

int ColliList::FindSegmentHit(ColliResult* result, const Vector3& start, const Vector3& end, unsigned int mask,
                              const ColliBase* ignore, int attribute) {
    ColliResult* entries = mEntries;
    Segment segment;
    segment.mStart = start;
    segment.mEnd = end;
    Vector3 direction = end - start;
    float squareLength = direction.GetSquareLength();
    if (squareLength < 1e-07f) {
        return 0;
    }
    direction.Normalize();
    // Long lines are tested in parts.
    while (true) {
        float length = (segment.mEnd - segment.mStart).GetLength();
        if (fabsf(length) < FLT_EPSILON) {
            return 0;
        }
        bool isLong = length > 200.0f;
        if (isLong) {
            segment.mEnd = segment.mStart + direction * 200.0f;
        }
        int count = FindHits(entries, ARRAY_SIZE(mEntries), &segment, mask, ignore, attribute);
        if (count != 0) {
            float nearest = 1e16f;
            int index = -1;
            for (int i = 0; i < count; i++) {
                if (mUseMaxHitHeight != 0 && entries[i].mPosition.y > mMaxHitHeight) {
                    continue;
                }
                float distance = segment.mStart.GetDistance(entries[i].mContact);
                if (nearest > distance) {
                    nearest = distance;
                    index = i;
                }
            }
            if (index != -1) {
                if (result != 0) {
                    *result = entries[index];
                    float dot = entries[index].mNormal.Dot(Vector3(0.0f, 1.0f, 0.0f));
                    if (dot > 0.70710677f) {
                        if (entries[index].mOwner != 0 &&
                            (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                            result->mFlags |= ColliResult::HIT_GROUND;
                        }
                    } else if (dot < -0.70710677f) {
                        if (entries[index].mOwner != 0 &&
                            (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                            result->mFlags |= ColliResult::HIT_CEILING;
                        }
                    } else if (entries[index].mOwner != 0 &&
                               (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) != ColliBase::FLAG_CHARA) {
                        result->mFlags |= ColliResult::HIT_WALL;
                    }
                    if (entries[index].mOwner != 0 &&
                        (entries[index].mOwner->GetFlags() & ColliBase::FLAG_CHARA) == ColliBase::FLAG_CHARA) {
                        result->mFlags |= ColliResult::HIT_CHARA;
                        result->mOwner = entries[index].mOwner;
                    }
                    result->mFlags |= GetSurfaceFlags(entries[index], mIsOffline, direction, &result->mSurfacePoint);
                    if (!((result->mContact.x - start.x) * (result->mContact.x - start.x) < 10000.0f + squareLength &&
                          (result->mContact.y - start.y) * (result->mContact.y - start.y) < 10000.0f + squareLength &&
                          (result->mContact.z - start.z) * (result->mContact.z - start.z) < 10000.0f + squareLength)) {
                        return 0;
                    }
                }
                return 1;
            }
        }
        if (!isLong) {
            break;
        }
        segment.mStart = segment.mEnd;
        segment.mEnd = end;
    }
    return 0;
}

}  // namespace atn

atn::ColliList* atn::ColliList::instance_;
