/**
 * @file quat.h
 * @brief Quaternion arithmetic, spherical interpolation (slerp), and rotation matrix conversions.
 */
#ifndef GRANNY_MATH_QUAT_H
#define GRANNY_MATH_QUAT_H

#include <cstdint>
#include "vec3.h"

namespace granny {

/**
 * @struct Quat
 * @brief Quaternion container (XYZW layout).
 */
struct Quat {
  float x; ///< X component.
  float y; ///< Y component.
  float z; ///< Z component.
  float w; ///< W (scalar) component.
};

/**
 * @brief Sets the 4 components of a quaternion.
 * @param out Output quaternion [4].
 * @param x   X component.
 * @param y   Y component.
 * @param z   Z component.
 * @param w   W component.
 */
void QuatSetComponents(float out[4], float x, float y, float z, float w);

/**
 * @brief Computes the dot product of two quaternions.
 * @param a First quaternion [4].
 * @param b Second quaternion [4].
 * @return Dot product scalar.
 */
float QuatDot(const float a[4], const float b[4]);

/**
 * @brief Multiplies two quaternions using the Hamilton product (out = a * b).
 * @param out Output quaternion [4].
 * @param a   Left quaternion [4].
 * @param b   Right quaternion [4].
 */
void QuatMultiply(float out[4], const float a[4], const float b[4]);

/**
 * @brief Computes the conjugate of a quaternion in place (negates XYZ).
 * @param out Output conjugate quaternion [4].
 * @param q   Input quaternion [4].
 */
void QuatConjugate(float out[4], const float q[4]);

/**
 * @brief Normalizes a quaternion to unit length in place.
 * @param q Quaternion to normalize [4] (inout).
 */
void QuatNormalize(float q[4]);

/**
 * @brief Spherical linear interpolation (slerp) between two quaternions.
 * @param a   Start orientation quaternion [4].
 * @param b   End orientation quaternion [4].
 * @param t   Interpolation factor in [0, 1].
 * @param out Output interpolated quaternion [4].
 */
void QuatSlerp(const float a[4], const float b[4], float t, float out[4]);

/**
 * @brief Converts a unit quaternion to a 3x3 rotation matrix.
 * @param q   Input quaternion [4].
 * @param out Output 3x3 rotation matrix [9] (row-major).
 */
void QuatToMatrix(const float q[4], float out[9]);

/**
 * @brief Converts a 3x3 rotation matrix to a unit quaternion.
 * @param r Input 3x3 rotation matrix [9].
 * @param q Output unit quaternion [4].
 */
void MatrixToQuat(const float r[9], float q[4]);

/**
 * @brief Converts a 3x3 matrix to a quaternion.
 * @param m Input 3x3 matrix [9].
 * @param q Output quaternion [4].
 */
void Matrix3x3ToQuat(const float m[9], float q[4]);

/**
 * @brief Converts a 3x3 matrix to a quaternion using float arithmetic.
 * @param m Input 3x3 matrix [9].
 * @param q Output quaternion [4].
 */
void Matrix3x3ToQuatF(const float m[9], float q[4]);

} // namespace granny

#endif // GRANNY_MATH_QUAT_H
