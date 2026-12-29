#include <nw4r/math.h>
#include <nw4r/snd.h>

#include <cmath>

namespace nw4r {
namespace snd {
namespace {

// Value at x of the line through (x1, y1) and (x2, y2)
inline f32 SolveLinerFunction(f32 x, f32 x1, f32 x2, f32 y1,
                              f32 y2) { // @typo
    if (x1 == x2) {
        return (y1 + y2) / 2;
    }

    f32 dx = x1 - x2;

    return x * (y1 - y2) / dx + (x1 * y2 - x2 * y1) / dx;
}

} // namespace

void Sound3DCalculator::CalcVolumeAndPriority(const Sound3DManager& rManager,
                                              const Sound3DListener& rListener,
                                              const Sound3DParam& rParam,
                                              f32* pVolume, int* pPriority) {
    math::VEC3 relativePos;
    math::VEC3Sub(&relativePos, &rParam.position, &rListener.GetPosition());

    f32 distance = math::VEC3Len(&relativePos);
    f32 decayRatio = rParam.decayRatio / 256.0f;
    f32 maxVolumeDistance = rListener.GetMaxVolumeDistance();
    f32 unitDistance = rListener.GetUnitDistance();
    int maxPriorityReduction = rManager.GetMaxPriorityReduction();
    u8 decayCurve = rParam.decayCurve;

    f32 volume = 1.0f;

    if (distance > maxVolumeDistance) {
        switch (decayCurve) {
        case Sound3DParam::DECAY_CURVE_LOGARITHMIC:
            volume = std::pow(decayRatio,
                              (distance - maxVolumeDistance) / unitDistance);
            break;

        case Sound3DParam::DECAY_CURVE_LINEAR:
            volume = 1.0f - (1.0f - decayRatio) *
                                ((distance - maxVolumeDistance) / unitDistance);
            if (volume < 0.0f) {
                volume = 0.0f;
            }
            break;
        }
    }

    *pVolume = volume;
    *pPriority = -static_cast<int>((1.0f - volume) * maxPriorityReduction);
}

void Sound3DCalculator::CalcPan(const Sound3DManager& rManager,
                                const Sound3DListener& rListener,
                                const Sound3DParam& rParam,
                                const CalcPanParam& rCalcPanParam, f32* pPan,
                                f32* pSurroundPan) {
    f32 speakerAngleStereo;
    f32 frontSpeakerAngleDpl2;
    f32 rearSpeakerAngleDpl2;
    f32 initPan;
    f32 panRange;
    f32 interiorSize;
    f32 distance;

    math::VEC3 position;
    math::VEC3Transform(&position, &rListener.GetMatrix(), &rParam.position);

    distance = math::VEC3Len(&position);
    panRange = rManager.GetPanRange();
    interiorSize = rListener.GetInteriorSize();
    initPan = rCalcPanParam.initPan;
    rearSpeakerAngleDpl2 = rCalcPanParam.rearSpeakerAngleDpl2;
    frontSpeakerAngleDpl2 = rCalcPanParam.frontSpeakerAngleDpl2;
    speakerAngleStereo = rCalcPanParam.speakerAngleStereo;

    switch (detail::AxManager::GetInstance().GetOutputMode()) {
    case OUTPUT_MODE_SURROUND:
    case OUTPUT_MODE_DPL2:
        CalcPanDpl2(position, interiorSize, distance, panRange,
                    frontSpeakerAngleDpl2, rearSpeakerAngleDpl2, initPan, pPan,
                    pSurroundPan);
        break;

    case OUTPUT_MODE_STEREO:
        CalcPanStereo(position, interiorSize, distance, panRange,
                      speakerAngleStereo, pPan, pSurroundPan);
        break;

    case OUTPUT_MODE_MONO:
    default:
        *pPan = 0.0f;
        *pSurroundPan = 0.0f;
        break;
    }
}

void Sound3DCalculator::CalcPitch(const Sound3DManager& rManager,
                                  const Sound3DListener& rListener,
                                  const Sound3DParam& rParam, f32* pPitch) {
    f32 sonicVelocity = rManager.GetSonicVelocity();

    if (0.0f == sonicVelocity) {
        *pPitch = 1.0f;
        return;
    }

    math::VEC3 direction;
    math::VEC3Sub(&direction, &rParam.position, &rListener.GetPosition());

    f32 distance = math::VEC3Len(&direction);

    if (distance > 0.0f) {
        direction /= distance;
    }

    f32 dopplerFactor = rParam.dopplerFactor / 32.0f;
    f32 actorVelocity;
    f32 listenerVelocity;

    if (distance > 0.0f) {
        actorVelocity = -math::VEC3Dot(&direction, &rParam.velocity);
        listenerVelocity = -math::VEC3Dot(&direction, &rListener.GetVelocity());
    } else {
        actorVelocity = -math::VEC3Len(&rParam.velocity);
        listenerVelocity = math::VEC3Len(&rListener.GetVelocity());
    }

    listenerVelocity *= dopplerFactor;
    actorVelocity *= dopplerFactor;

    f32 pitch;
    if (listenerVelocity > sonicVelocity) {
        pitch = 0.0f;
    } else if (actorVelocity >= sonicVelocity) {
        pitch = 65535.0f;
    } else {
        pitch = (sonicVelocity - listenerVelocity) /
                (sonicVelocity - actorVelocity);
    }

    *pPitch = pitch;
}

void Sound3DCalculator::CalcBiquadFilterValue(const Sound3DManager& rManager,
                                              const Sound3DListener& rListener,
                                              const Sound3DParam& rParam,
                                              f32* pValue) {
#pragma unused(rManager)

    math::VEC3 relativePos;
    math::VEC3Sub(&relativePos, &rParam.position, &rListener.GetPosition());

    f32 distance = math::VEC3Len(&relativePos);
    f32 maxVolumeDistance = rListener.GetMaxVolumeDistance();
    f32 value = 0.0f;
    f32 maxValue = rListener.GetMaxBiquadFilterValue();

    if (distance > maxVolumeDistance) {
        value = (distance - maxVolumeDistance) / rListener.GetUnitDistance() *
                rListener.GetUnitBiquadFilterValue();

        if (value > maxValue) {
            value = maxValue;
        }
    }

    *pValue = value;
}

void Sound3DCalculator::CalcPanDpl2(const math::VEC3& rPosition,
                                    f32 interiorSize, f32 distance,
                                    f32 panRange, f32 frontSpeakerAngle,
                                    f32 rearSpeakerAngle, f32 initPan,
                                    f32* pPan, f32* pSurroundPan) {
    f32 angle;
    f32 distanceNrm;
    CalcAngleAndDistance(rPosition, distance, interiorSize, &angle,
                         &distanceNrm);

    f32 angleRearLeft = -rearSpeakerAngle;
    f32 angleFrontLeft = -frontSpeakerAngle;
    f32 angleFrontRight = frontSpeakerAngle;
    f32 angleRearRight = rearSpeakerAngle;

    f32 panLR, panFR;

    // clang-format off
    if (angle < angleRearLeft) {
        panLR = SolveLinerFunction(angle, -NW4R_MATH_PI, angleRearLeft, 0.0f, -1.0f);
        panFR = 1.0f;
    } else if (angle < -NW4R_MATH_PI / 2) {
        panLR = -1.0f;
        panFR = SolveLinerFunction(angle, angleRearLeft, -NW4R_MATH_PI / 2, 1.0f, 0.0f);
    } else if (angle < angleFrontLeft) {
        panLR = -1.0f;
        panFR = SolveLinerFunction(angle, -NW4R_MATH_PI / 2, angleFrontLeft, 0.0f, -1.0f);
    } else if (angle < angleFrontRight) {
        panLR = SolveLinerFunction(angle, angleFrontLeft, angleFrontRight, -1.0f, 1.0f);
        panFR = -1.0f;
    } else if (angle < NW4R_MATH_PI / 2) {
        panLR = 1.0f;
        panFR = SolveLinerFunction(angle, angleFrontRight, NW4R_MATH_PI / 2, -1.0f, 0.0f);
    } else if (angle < angleRearRight) {
        panLR = 1.0f;
        panFR = SolveLinerFunction(angle, NW4R_MATH_PI / 2, angleRearRight, 0.0f, 1.0f);
    } else {
        panLR = SolveLinerFunction(angle, angleRearRight, NW4R_MATH_PI, 1.0f, 0.0f);
        panFR = 1.0f;
    }
    // clang-format on

    f32 cosAvg =
        (std::cosf(frontSpeakerAngle) + std::cosf(rearSpeakerAngle)) / 2.0f;
    f32 rearFactor = cosAvg / (cosAvg + -std::cosf(rearSpeakerAngle));

    panLR *= panRange;
    panFR *= panRange;

    *pPan = panLR * distanceNrm;
    *pSurroundPan = initPan + (1.0f + (panFR * distanceNrm +
                                       rearFactor * (1.0f - distanceNrm)));
}

void Sound3DCalculator::CalcPanStereo(const math::VEC3& rPosition,
                                      f32 interiorSize, f32 distance,
                                      f32 panRange, f32 speakerAngle,
                                      f32* pPan, f32* pSurroundPan) {
    f32 angle;
    f32 distanceNrm;
    CalcAngleAndDistance(rPosition, distance, interiorSize, &angle,
                         &distanceNrm);

    f32 angleRearLeft = -NW4R_MATH_PI + speakerAngle;
    f32 angleFrontLeft = -speakerAngle;
    f32 angleFrontRight = speakerAngle;
    f32 angleRearRight = NW4R_MATH_PI - speakerAngle;

    f32 panLR;

    // clang-format off
    if (angle < angleRearLeft) {
        panLR = SolveLinerFunction(angle, -NW4R_MATH_PI, angleRearLeft, 0.0f, -1.0f);
    } else if (angle < angleFrontLeft) {
        panLR = -1.0f;
    } else if (angle < angleFrontRight) {
        panLR = SolveLinerFunction(angle, angleFrontLeft, angleFrontRight, -1.0f, 1.0f);
    } else if (angle < angleRearRight) {
        panLR = 1.0f;
    } else {
        panLR = SolveLinerFunction(angle, angleRearRight, NW4R_MATH_PI, 1.0f, 0.0f);
    }
    // clang-format on

    panLR *= panRange;

    *pPan = panLR * distanceNrm;
    *pSurroundPan = 0.0f;
}

void Sound3DCalculator::CalcAngleAndDistance(const math::VEC3& rPosition,
                                             f32 distance, f32 interiorSize,
                                             f32* pAngle, f32* pDistance) {
    math::VEC3 adjustedPos;

    if (0.0f == distance) {
        adjustedPos.z = 0.0f;
        adjustedPos.y = 0.0f;
        adjustedPos.x = 0.0f;
    } else {
        math::VEC3 positionXZ(rPosition.x, 0.0f, rPosition.z);

        f32 distanceXZ = math::VEC3Len(&positionXZ);
        if (distanceXZ > interiorSize) {
            positionXZ.x *= interiorSize / distanceXZ;
            positionXZ.z *= interiorSize / distanceXZ;
        }

        f32 ratioXZ = math::VEC3Len(&positionXZ);
        adjustedPos.x = rPosition.x * ratioXZ / distance;
        adjustedPos.y = 0.0f;
        adjustedPos.z = rPosition.z * ratioXZ / distance;
    }

    *pAngle = atan2(adjustedPos.x, -adjustedPos.z);
    *pDistance = math::VEC3Len(&adjustedPos) / interiorSize;
}

} // namespace snd
} // namespace nw4r
