#pragma once
#ifndef ATN_TEXTUREMATRIX_H
#define ATN_TEXTUREMATRIX_H

#include "atn/Matrix3x4.h"

namespace atn {

class Sphere;

// Texture matrices. The name of the header is descriptive.

// 0x800D5C84, name descriptive: from a scale,
// a rotation (sine and cosine) around the middle of the texture and a translation.
void CalcTextureMatrix(Matrix3x4& matrix, float scaleX, float scaleY, float sine, float cosine, float transX,
                       float transY);
// 0x800D5D00, name descriptive: the same as C_MTXLightPerspective, the angle is in degrees.
void CalcLightPerspective(Matrix3x4& matrix, float angle, float aspect, float scaleS, float scaleT, float transS,
                          float transT);
// 0x800D5E18, name descriptive: the same as C_MTXLightOrtho.
void CalcLightOrtho(Matrix3x4& matrix, float top, float bottom, float left, float right, float scaleS, float scaleT,
                    float transS, float transT);

// 0x800D5F68, name descriptive: for one kind of coordinates (TexMatrixMappingType), applied to positions or directions
// in view space. TEX_MATRIX_MAPPING_CAMERA takes a camera of the scene if its number is above 0; with a sphere it looks
// down on the sphere instead. The number of the light is not used, it is always the first one.
Matrix3x4 CalcProjectionMatrix(int kind, int cameraNo, int lightNo, const Sphere* sphere);

}  // namespace atn

#endif  // ATN_TEXTUREMATRIX_H
