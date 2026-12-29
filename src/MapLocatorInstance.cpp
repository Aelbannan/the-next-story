#include "MapPartsLocatorSet.h"

#include "atn/Crc.h"
#include "atn/MatrixUtil.h"

static int sNextNo;  // 0x8087F550, name descriptive: number of the next instance

MapLocatorInstance::MapLocatorInstance(const char* name, const atn::LocatorNode& locator)
    : mInstance(atn::ModelInstanceEntry::GetEntry(name)) {
    mFlag.mDrawOffset = sNextNo++;
    mFlag.mDrawCount = 0;
    mFlag.mIsHidden = 0;

    atn::Vector3 rotation(atn::math::DegreeToRadian(locator.mRotation.x),
                          atn::math::DegreeToRadian(locator.mRotation.y),
                          atn::math::DegreeToRadian(locator.mRotation.z));
    atn::Matrix3x4 matrix = atn::ScaleMatrix(locator.mScale);
    matrix.PreMultiply(atn::EulerMatrix(rotation));
    matrix.PreMultiply(atn::TransMatrix(locator.mPosition));
    mInstance.SetMatrix(matrix);
    const atn::LocatorInstance* param = locator.mParam;
    mInstance.SetLightMapRect(param->mLightMapOffset, param->mLightMapScale);
    mNameCrc = atn::crc32(locator.mName);
}

MapLocatorInstance::MapLocatorInstance(const char* name, const atn::LocatorEx& locator)
    : mInstance(atn::ModelInstanceEntry::GetEntry(name)) {
    mFlag.mDrawOffset = sNextNo++;
    mFlag.mDrawCount = 0;
    mFlag.mIsHidden = 0;

    atn::Vector3 rotation(atn::math::DegreeToRadian(locator.mRotation.x),
                          atn::math::DegreeToRadian(locator.mRotation.y),
                          atn::math::DegreeToRadian(locator.mRotation.z));
    atn::Matrix3x4 matrix = atn::ScaleMatrix(locator.mScale);
    atn::Matrix3x4 shear;
    shear.SetIdentity();
    shear.m[0][1] = locator.mShear.x;
    shear.m[0][2] = locator.mShear.y;
    shear.m[1][2] = locator.mShear.z;
    matrix.PreMultiply(shear);
    matrix.PreMultiply(atn::EulerMatrix(rotation));
    matrix.PreMultiply(atn::TransMatrix(locator.mPosition));
    mInstance.SetMatrix(matrix);
    const atn::LocatorInstance* param = locator.mParam;
    mInstance.SetLightMapRect(param->mLightMapOffset, param->mLightMapScale);
    mNameCrc = atn::crc32(locator.mName);
}

bool MapLocatorInstance::Query() {
    if (mInstance.mEntry->IsLoading()) {
        return false;
    }
    mInstance.SetMatrix(mInstance.mMtx);
    return true;
}

void MapLocatorInstance::Execute() {
    int count = mFlag.mDrawOffset + mFlag.mDrawCount;
    if (count % 8 == 0) {
        mInstance.UpdateLod();
    }
    mFlag.mDrawCount++;
}

void MapLocatorInstance::Draw(int drawFlag) {
    if (mFlag.mIsHidden == 1) {
        return;
    }
    mInstance.AddRender(drawFlag);
}
