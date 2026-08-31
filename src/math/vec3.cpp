/**
 * @file vec3.cpp
 * @brief 3D vector math operations implementation.
 */
#include "vec3.h"
#include <cmath>

namespace granny {
void ScaleVector(const float *scalar, const float v[3], float out[3]) {
  for (int i = 0; i < 3; ++i) {
    out[i] = *scalar * v[i];
  }

}

/**
 * @brief Sets a 3D vector to zero.
 * @param out Output vector set to (0, 0, 0).
 */
void Vec3SetZero(float out[3]) {
  out[0] = 0.0f;
  out[1] = 0.0f;
  out[2] = 0.0f;
}

/**
 * @brief Negates a 3D vector.
 * @param out Output vector (3 floats).
 * @param in Input vector to negate (3 floats).
 */
void Vec3Negate(float out[3], const float in[3]) {
  out[0] = -in[0];
  out[1] = -in[1];
  out[2] = -in[2];
}

/**
 * @brief Sets a 3x3 matrix to the identity matrix.
 * @param out Output 3x3 identity matrix (9 floats).
 */
void Vec3Cross(float out[3], const float a[3], const float b[3]) {
  const float x = a[1] * b[2] - a[2] * b[1];
  const float y = a[2] * b[0] - a[0] * b[2];
  const float z = a[0] * b[1] - a[1] * b[0];
  out[0] = x;
  out[1] = y;
  out[2] = z;
}

/**
 * @brief Packs position, quaternion, and matrix into a 16-float sample layout.
 * @param out Output transform buffer (16 floats).
 * @param pos Position (3 floats).
 * @param quat Quaternion (4 floats).
 * @param mat 3x3 row-major matrix (9 floats).
 */
void Vec3AddF(float out[3], const float a[3], const float b[3]) {
  out[0] = a[0] + b[0];
  out[1] = a[1] + b[1];
  out[2] = a[2] + b[2];
}

/**
 * @brief Sets a transform to the identity pose.
 *
 * Position is zero, quaternion is identity (0, 0, 0, 1), and the
 * 3x3 matrix is the identity matrix.
 *
 * @param out Output transform buffer (16 floats).
 */
float Vec3Dot(const float a[3], const float b[3]) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

float Vec3Normalize(float v[3]) {
  const float len_sq = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
  if (len_sq > 1e-12f) {
    const float len = std::sqrt(len_sq);
    const float inv_len = 1.0f / len;
    v[0] *= inv_len;
    v[1] *= inv_len;
    v[2] *= inv_len;
    return len;
  }
  return 0.0f;
}

void LerpVector(const float a[3], const float b[3], float t, float out[3]) {
  out[0] = a[0] + t * (b[0] - a[0]);
  out[1] = a[1] + t * (b[1] - a[1]);
  out[2] = a[2] + t * (b[2] - a[2]);
}

bool VectorEqual3(const float a[3], const float b[3]) {
  return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

} // namespace granny
