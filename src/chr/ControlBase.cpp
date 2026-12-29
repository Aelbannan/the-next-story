#include "chr/ControlBase.h"

#include <boost/bind.hpp>

#include "atn/MatrixUtil.h"

namespace chr {

atn::Vector3 ControlBase::GetPosition() const { return mOwner->GetPosition(); }

atn::Vector3 ControlBase::GetDirection() const {
    return atn::Vector3(0.0f, 0.0f, 1.0f) * atn::EulerMatrix(mOwner->GetRotation());
}

boost::function<void()> ControlBase::GetNextFunc() const {
    return boost::bind(&CharaTask::SetControlMode, mOwner, mOwner->GetPrevCtrlMode());
}

}  // namespace chr
