/**
 * @file quat.cpp
 * @brief Quaternion math operations and rotation conversions.
 */
#include "quat.h"
#include "mat3x3.h"
#include <cmath>
#include <algorithm>

namespace granny {
void QuatToMatrix(const float q[4], float out[9]) {
  const double x = q[0];
  const double y = q[1];
  const double z = q[2];
  const double w = q[3];
  const double xx = x * x;
  const double yy = y * y;
  const double zz = z * z;
  const double xy = x * y;
  const double xz = z * x;
  const double yz = z * y;
  const double wx = w * x;
  const double wy = w * y;
  const double wz = w * z;
  out[0] = static_cast<float>(1.0 - 2.0 * (yy + zz));
  out[1] = static_cast<float>(2.0 * (xy - wz));
  out[2] = static_cast<float>(2.0 * (xz + wy));
  out[3] = static_cast<float>(2.0 * (xy + wz));
  out[4] = static_cast<float>(1.0 - 2.0 * (xx + zz));
  out[5] = static_cast<float>(2.0 * (yz - wx));
  out[6] = static_cast<float>(2.0 * (xz - wy));
  out[7] = static_cast<float>(2.0 * (yz + wx));
  out[8] = static_cast<float>(1.0 - 2.0 * (xx + yy));
}

/**
 * @brief Rebuilds a world transform from position, quaternion, and matrix.
 *
 * Re-normalizes the quaternion with (3 - q.q)*0.5, then computes the
 * orientation matrix with mixed precision (FSTP float for yz/wx/wy/xz,
 * double 53-bit sums for diagonals and xy/wz), and multiplies by the
 * input matrix.
 *
 * @param in Input transform layout: [0..2]=pos, [3..6]=quat, [7..15]=3x3 matrix.
 * @param out Output rebuilt world transform (16 floats).
 */
float QuatDot(const float a[4], const float b[4]) {
  double acc = static_cast<double>(a[0]) * b[0];
  for (int i = 1; i < 4; ++i) {
    acc += static_cast<double>(a[i]) * b[i];
  }

  return static_cast<float>(acc);
}

/**
 * @brief Multiplies two 3x3 row-major matrices.
 * @param a Left operand (9 floats).
 * @param b Right operand (9 floats).
 * @param out Result of a * b (9 floats).
 */
void QuatSetComponents(float out[4], float x, float y, float z, float w) {
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

/**
 * @brief Computes the cross product of two 3D vectors.
 * @param out Result vector (3 floats).
 * @param a First operand (3 floats).
 * @param b Second operand (3 floats).
 */
void QuatConjugate(float out[4], const float q[4]) {
  out[0] = -q[0];
  out[1] = -q[1];
  out[2] = -q[2];
  out[3] = q[3];
}

/**
 * @brief Computes the inverse of a 3x3 matrix using cofactors (float precision).
 *
 * If the determinant is zero, the input matrix is copied to the output.
 *
 * @param m Input matrix (9 floats).
 * @param out Output inverse matrix (9 floats).
 */
void QuatMultiply(float out[4], const float a[4], const float b[4]) {
  float cross[3];
  Vec3Cross(cross, a, b);
  const float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  out[0] = a[3] * b[0] + b[3] * a[0] + cross[0];
  out[1] = a[3] * b[1] + b[3] * a[1] + cross[1];
  out[2] = a[3] * b[2] + b[3] * a[2] + cross[2];
  out[3] = a[3] * b[3] - dot;
}

/**
 * @brief Chains two sample-layout transforms together.
 *
 * Computes the combined transform of @p a followed by @p b, using
 * Hamilton product for quaternions and matrix composition for orientation.
 *
 * @param a First transform (16 floats).
 * @param b Second transform (16 floats).
 * @param out Result of composing a and b (16 floats).
 */
void MatrixToQuat(const float m[9], float out[4]) {
  const float trace = m[0] + m[4] + m[8];
  if (trace > 0.0f) {
    float s = std::sqrt(trace + 1.0f) * 2.0f;
    if (s < 1e-6f) s = 1e-6f;
    out[3] = 0.25f * s;
    out[0] = (m[7] - m[5]) / s;
    out[1] = (m[2] - m[6]) / s;
    out[2] = (m[3] - m[1]) / s;
  } else if (m[0] > m[4] && m[0] > m[8]) {
    const float val = (std::max)(0.0f, 1.0f + m[0] - m[4] - m[8]);
    float s = std::sqrt(val) * 2.0f;
    if (s < 1e-6f) s = 1e-6f;
    out[3] = (m[7] - m[5]) / s;
    out[0] = 0.25f * s;
    out[1] = (m[3] + m[1]) / s;
    out[2] = (m[2] + m[6]) / s;
  } else if (m[4] > m[8]) {
    const float val = (std::max)(0.0f, 1.0f + m[4] - m[0] - m[8]);
    float s = std::sqrt(val) * 2.0f;
    if (s < 1e-6f) s = 1e-6f;
    out[3] = (m[2] - m[6]) / s;
    out[0] = (m[3] + m[1]) / s;
    out[1] = 0.25f * s;
    out[2] = (m[7] + m[5]) / s;
  } else {
    const float val = (std::max)(0.0f, 1.0f + m[8] - m[0] - m[4]);
    float s = std::sqrt(val) * 2.0f;
    if (s < 1e-6f) s = 1e-6f;
    out[3] = (m[3] - m[1]) / s;
    out[0] = (m[2] + m[6]) / s;
    out[1] = (m[7] + m[5]) / s;
    out[2] = 0.25f * s;
  }
}

/**
 * @brief Composes a local SRT against a coordinate-system change.
 *
 * Transforms position, quaternion, and/or matrix by the given coordinate
 * system. Any of @p pos, @p quat, or @p mat may be null to skip that
 * component.
 *
 * @param pos Position to transform (3 floats, or null to skip).
 * @param quat Quaternion to transform (4 floats, or null to skip).
 * @param mat 3x3 matrix to transform (9 floats, or null to skip).
 * @param position Coordinate-system translation (3 floats).
 * @param matrix Coordinate-system rotation matrix (9 floats).
 * @param inv Precomputed inverse of @p matrix (9 floats).
 */
void QuatNormalize(float q[4]) {
  const float dot = QuatDot(q, q);
  if (dot > 1e-12f) {
    float scale;
    if (std::fabs(dot - 1.0f) < 0.05f) {
      scale = 0.5f * (3.0f - dot);
    } else {
      scale = 1.0f / std::sqrt(dot);
    }
    q[0] *= scale;
    q[1] *= scale;
    q[2] *= scale;
    q[3] *= scale;
  }
}

void QuatSlerp(const float a[4], const float b[4], float t, float out[4]) {
  float cos_half_theta = QuatDot(a, b);
  float b_copy[4] = {b[0], b[1], b[2], b[3]};
  if (cos_half_theta < 0.0f) {
    cos_half_theta = -cos_half_theta;
    b_copy[0] = -b_copy[0];
    b_copy[1] = -b_copy[1];
    b_copy[2] = -b_copy[2];
    b_copy[3] = -b_copy[3];
  }

  if (cos_half_theta >= 0.9995f) {
    for (int i = 0; i < 4; ++i) {
      out[i] = a[i] + t * (b_copy[i] - a[i]);
    }
    QuatNormalize(out);
    return;
  }

  const float half_theta = std::acos((std::min)(cos_half_theta, 1.0f));
  const float sin_half_theta = std::sqrt(1.0f - cos_half_theta * cos_half_theta);
  if (sin_half_theta < 1e-6f) {
    for (int i = 0; i < 4; ++i) {
      out[i] = a[i] + t * (b_copy[i] - a[i]);
    }
    QuatNormalize(out);
    return;
  }

  const float ratio_a = std::sin((1.0f - t) * half_theta) / sin_half_theta;
  const float ratio_b = std::sin(t * half_theta) / sin_half_theta;
  for (int i = 0; i < 4; ++i) {
    out[i] = ratio_a * a[i] + ratio_b * b_copy[i];
  }
}

void Matrix3x3ToQuat(const float m[9], float q[4]) {
  MatrixToQuat(m, q);
}

void Matrix3x3ToQuatF(const float m[9], float q[4]) {
  MatrixToQuat(m, q);
}

} // namespace granny
