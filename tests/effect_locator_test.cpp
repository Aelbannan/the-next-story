// What an effect is attached to (atn/EffSystem.h).

#include "test.hpp"

#include <atn/EffSystem.h>
#include <atn/ModelBase.h>

// The light of a fully upgraded weapon has the model itself as its source, and not a matrix in it.
static void testModelLocator() {
    atn::ModelBase model;
    atn::Matrix3x4& pose = model.GetPose().mMtx;
    pose.SetIdentity();
    pose.Scale(2.0f, 2.0f, 2.0f);
    pose.SetTranslation(10.0f, 20.0f, 30.0f);
    atn::Matrix3x4 local;
    local.SetIdentity();
    local.SetTranslation(1.0f, 2.0f, 3.0f);

    atn::Matrix3x4 matrix;
    atn::Vector3 position;
    const atn::eff::Locator locator(atn::eff::Locator::TYPE_MODEL, &model, 0, -1);
    atn::eff::CalcLocatorMatrix(&locator, &local, &matrix, &position, 0);
    CHECK(matrix.m[0][0] == 2.0f && matrix.m[1][1] == 2.0f && matrix.m[2][2] == 2.0f);
    CHECK(position.x == 12.0f && position.y == 24.0f && position.z == 36.0f);

    const atn::eff::Locator positionOnly(atn::eff::Locator::TYPE_MODEL, &model,
                                         atn::eff::Locator::FLAG_POSITION_ONLY, -1);
    atn::eff::CalcLocatorMatrix(&positionOnly, &local, &matrix, &position, 0);
    CHECK(matrix.m[0][0] == 1.0f);
    CHECK(position.x == 11.0f && position.y == 22.0f && position.z == 33.0f);
}

void tns_tests::testEffectLocator() { testModelLocator(); }
