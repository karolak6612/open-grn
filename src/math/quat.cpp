/**
 * @file quat.cpp
 * @brief Quaternion math operations and rotation conversions.
 */
#include "quat.h"
#include "mat3x3.h"
#include <cmath>
#include <algorithm>
#include <emmintrin.h>

namespace granny {

void QuatToMatrix(const float q[4], float out[9]) {
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float xx = x * x, yy = y * y, zz = z * z;
  const float xy = x * y, xz = z * x, yz = z * y;
  const float wx = w * x, wy = w * y, wz = w * z;

  out[0] = 1.0f - 2.0f * (yy + zz);
  out[1] = 2.0f * (xy - wz);
  out[2] = 2.0f * (xz + wy);

  out[3] = 2.0f * (xy + wz);
  out[4] = 1.0f - 2.0f * (xx + zz);
  out[5] = 2.0f * (yz - wx);

  out[6] = 2.0f * (xz - wy);
  out[7] = 2.0f * (yz + wx);
  out[8] = 1.0f - 2.0f * (xx + yy);
}

float QuatDot(const float a[4], const float b[4]) {
  __m128 va = _mm_loadu_ps(a);
  __m128 vb = _mm_loadu_ps(b);
  __m128 mul = _mm_mul_ps(va, vb);

  // Horizontal add mul components
  __m128 shuf1 = _mm_shuffle_ps(mul, mul, _MM_SHUFFLE(1, 0, 3, 2));
  __m128 sum1 = _mm_add_ps(mul, shuf1);
  __m128 shuf2 = _mm_shuffle_ps(sum1, sum1, _MM_SHUFFLE(2, 3, 0, 1));
  __m128 sum2 = _mm_add_ps(sum1, shuf2);

  alignas(16) float res[4];
  _mm_store_ps(res, sum2);
  return res[0];
}

void QuatSetComponents(float out[4], float x, float y, float z, float w) {
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

void QuatConjugate(float out[4], const float q[4]) {
  out[0] = -q[0];
  out[1] = -q[1];
  out[2] = -q[2];
  out[3] = q[3];
}

void QuatMultiply(float out[4], const float a[4], const float b[4]) {
  float cross[3];
  Vec3Cross(cross, a, b);
  const float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  out[0] = a[3] * b[0] + b[3] * a[0] + cross[0];
  out[1] = a[3] * b[1] + b[3] * a[1] + cross[1];
  out[2] = a[3] * b[2] + b[3] * a[2] + cross[2];
  out[3] = a[3] * b[3] - dot;
}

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

void QuatNormalize(float q[4]) {
  const float dot = QuatDot(q, q);
  if (dot > 1e-12f) {
    float scale;
    if (std::fabs(dot - 1.0f) < 0.05f) {
      scale = 0.5f * (3.0f - dot);
    } else {
      scale = 1.0f / std::sqrt(dot);
    }
    __m128 vq = _mm_loadu_ps(q);
    __m128 vs = _mm_set1_ps(scale);
    _mm_storeu_ps(q, _mm_mul_ps(vq, vs));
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
