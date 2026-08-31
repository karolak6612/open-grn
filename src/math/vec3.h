/**
 * @file vec3.h
 * @brief 3D vector arithmetic, dot/cross products, normalization, and linear interpolation.
 */
#ifndef GRANNY_MATH_VEC3_H
#define GRANNY_MATH_VEC3_H

#include <cstdint>

namespace granny {

/**
 * @struct Vec3
 * @brief 3D floating-point vector container (XYZ layout).
 */
struct Vec3 {
  float x; ///< X coordinate.
  float y; ///< Y coordinate.
  float z; ///< Z coordinate.
};

/**
 * @brief Computes the dot product of two 3D vectors.
 * @param a First vector [3].
 * @param b Second vector [3].
 * @return Dot product scalar.
 */
float Vec3Dot(const float a[3], const float b[3]);

/**
 * @brief Computes the cross product of two 3D vectors (out = a x b).
 * @param out Output vector [3].
 * @param a   Left vector [3].
 * @param b   Right vector [3].
 */
void Vec3Cross(float out[3], const float a[3], const float b[3]);

/**
 * @brief Normalizes a 3D vector in place and returns its standard length.
 * @param v Vector to normalize [3] (inout).
 * @return Standard length of the vector.
 */
float Vec3Normalize(float v[3]);

/**
 * @brief Negates a 3D vector (out = -in).
 * @param out Output negated vector [3].
 * @param in  Input vector [3].
 */
void Vec3Negate(float out[3], const float in[3]);

/**
 * @brief Zeros all three components of a vector.
 * @param out Output zeroed vector [3].
 */
void Vec3SetZero(float out[3]);

/**
 * @brief Adds two 3D vectors (out = a + b).
 * @param out Output vector [3].
 * @param a   Left operand vector [3].
 * @param b   Right operand vector [3].
 */
void Vec3AddF(float out[3], const float a[3], const float b[3]);

/**
 * @brief Scales a 3D vector by a scalar pointer (out = *scalar * v).
 * @param scalar Pointer to scale factor.
 * @param v      Input vector [3].
 * @param out    Output scaled vector [3].
 */
void ScaleVector(const float *scalar, const float v[3], float out[3]);

/**
 * @brief Linearly interpolates between two 3D vectors (out = (1-t)*a + t*b).
 * @param a   Start vector [3].
 * @param b   End vector [3].
 * @param t   Interpolation factor.
 * @param out Output interpolated vector [3].
 */
void LerpVector(const float a[3], const float b[3], float t, float out[3]);

/**
 * @brief Checks if two 3D vectors are equal within machine precision.
 * @param a First vector [3].
 * @param b Second vector [3].
 * @return true if equal, false otherwise.
 */
bool VectorEqual3(const float a[3], const float b[3]);

} // namespace granny

#endif // GRANNY_MATH_VEC3_H
