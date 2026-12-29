#include "Event/Path.h"

#include "Event/Action.h"
#include "Event/Sequence.h"

namespace Event {

// Attributes of a point in the file of the sequence.
static const ActionType::Param s_PointParams[] = {
    {"pos_x", CalcCrc32("pos_x", 0), 4, ToParamDefault(0.0f)},
    {"pos_y", CalcCrc32("pos_y", 0), 5, ToParamDefault(0.0f)},
    {"pos_z", CalcCrc32("pos_z", 0), 6, ToParamDefault(0.0f)},
    {"rot_y", CalcCrc32("rot_y", 0), 3, ToParamDefault(0.0f)},
};

void Path::RemovePoint(Point* point) {
    mPoints.erase(mPoints.begin() + GetPointIndex(point));
    UpdateCurve();
}

atn::Vector3 Path::GetPosition(float rate) const {
    if (mPoints.size() < 2) {
        return atn::constant::VEC3_ZERO;
    }
    return mOwner->ToWorldPosition(mCurve.GetPosition(rate));
}

void Path::UpdateCurve() {
    if (mPoints.size() >= 2) {
        std::vector<atn::Vector3> points(mPoints.size());
        for (int i = 0; i < (int)mPoints.size(); i++) {
            points[i] = mPoints[i].mPosition;
        }
        mCurve.Create(points);
    } else {
        mCurve.Clear();
    }
}

}  // namespace Event
