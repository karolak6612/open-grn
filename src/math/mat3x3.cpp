/**
 * @file mat3x3.cpp
 * @brief 3x3 matrix arithmetic and transformation implementations.
 */
#include "mat3x3.h"
#include <cmath>
#include <cstring>
#include <emmintrin.h>

namespace granny {

void Matrix3x3Multiply(const float a[9], const float b[9], float out[9]) {
  __m128 b0 = _mm_setr_ps(b[0], b[1], b[2], 0.0f);
  __m128 b1 = _mm_setr_ps(b[3], b[4], b[5], 0.0f);
  __m128 b2 = _mm_setr_ps(b[6], b[7], b[8], 0.0f);

  float result[9];
  alignas(16) float tmp[4];
  for (int r = 0; r < 3; ++r) {
    __m128 a0 = _mm_set1_ps(a[r * 3 + 0]);
    __m128 a1 = _mm_set1_ps(a[r * 3 + 1]);
    __m128 a2 = _mm_set1_ps(a[r * 3 + 2]);

    __m128 res = _mm_add_ps(_mm_add_ps(_mm_mul_ps(a0, b0), _mm_mul_ps(a1, b1)), _mm_mul_ps(a2, b2));
    _mm_store_ps(tmp, res);
    result[r * 3 + 0] = tmp[0];
    result[r * 3 + 1] = tmp[1];
    result[r * 3 + 2] = tmp[2];
  }
  std::memcpy(out, result, sizeof(result));
}

/**
 * @brief Multiplies the transpose of @p a by @p b.
 * @param a Matrix to transpose before multiplication (9 floats).
 * @param b Right operand (9 floats).
 * @param out Result of transpose(a) * b (9 floats).
 */
void Matrix3x3MultiplyTransA(const float a[9], const float b[9], float out[9]) {
  __m128 b0 = _mm_setr_ps(b[0], b[1], b[2], 0.0f);
  __m128 b1 = _mm_setr_ps(b[3], b[4], b[5], 0.0f);
  __m128 b2 = _mm_setr_ps(b[6], b[7], b[8], 0.0f);

  float result[9];
  alignas(16) float tmp[4];
  for (int r = 0; r < 3; ++r) {
    __m128 a0 = _mm_set1_ps(a[0 * 3 + r]);
    __m128 a1 = _mm_set1_ps(a[1 * 3 + r]);
    __m128 a2 = _mm_set1_ps(a[2 * 3 + r]);

    __m128 res = _mm_add_ps(_mm_add_ps(_mm_mul_ps(a0, b0), _mm_mul_ps(a1, b1)), _mm_mul_ps(a2, b2));
    _mm_store_ps(tmp, res);
    result[r * 3 + 0] = tmp[0];
    result[r * 3 + 1] = tmp[1];
    result[r * 3 + 2] = tmp[2];
  }
  std::memcpy(out, result, sizeof(result));
}

/**
 * @brief Multiplies a 3x3 matrix by a 3D vector in place.
 * @param m Input matrix (9 floats).
 * @param v Vector to transform (3 floats, modified in place).
 */
void Matrix3x3MultiplyVec3(const float m[9], float v[3]) {
  __m128 vx = _mm_set1_ps(v[0]);
  __m128 vy = _mm_set1_ps(v[1]);
  __m128 vz = _mm_set1_ps(v[2]);

  __m128 col0 = _mm_setr_ps(m[0], m[3], m[6], 0.0f);
  __m128 col1 = _mm_setr_ps(m[1], m[4], m[7], 0.0f);
  __m128 col2 = _mm_setr_ps(m[2], m[5], m[8], 0.0f);

  __m128 res = _mm_add_ps(_mm_add_ps(_mm_mul_ps(vx, col0), _mm_mul_ps(vy, col1)), _mm_mul_ps(vz, col2));

  alignas(16) float tmp[4];
  _mm_store_ps(tmp, res);
  v[0] = tmp[0];
  v[1] = tmp[1];
  v[2] = tmp[2];
}

/**
 * @brief Composes a sample-layout transform with a delta transform.
 *
 * Applies Hamilton product to quaternions with (3 - q.q)*0.5 re-normalization,
 * recomputes orientation matrices, and blends position via matrix multiplication.
 *
 * @param this_transform Transform to compose into (in/out, 16 floats).
 * @param delta Delta transform to apply (16 floats).
 */
void Matrix3SetIdentity(float out[9]) {
  out[0] = 1.0f; out[1] = 0.0f; out[2] = 0.0f;
  out[3] = 0.0f; out[4] = 1.0f; out[5] = 0.0f;
  out[6] = 0.0f; out[7] = 0.0f; out[8] = 1.0f;
}

/**
 * @brief Transposes a 3x3 matrix.
 * @param out Output transposed matrix (9 floats).
 * @param in Input matrix to transpose (9 floats).
 */
void Matrix3Transpose(float out[9], const float in[9]) {
  float result[9];
  result[0] = in[0]; result[1] = in[3]; result[2] = in[6];
  result[3] = in[1]; result[4] = in[4]; result[5] = in[7];
  result[6] = in[2]; result[7] = in[5]; result[8] = in[8];
  std::memcpy(out, result, sizeof(result));
}

/**
 * @brief Sets quaternion components individually.
 * @param out Output quaternion (4 floats).
 * @param x X component.
 * @param y Y component.
 * @param z Z component.
 * @param w W (scalar) component.
 */
void Matrix3InverseF(const float m[9], float out[9]) {
  const float m0 = m[0], m1 = m[1], m2 = m[2], m3 = m[3], m4 = m[4];
  const float m5 = m[5], m6 = m[6], m7 = m[7], m8 = m[8];
  const float f1 = m4 * m8 - m7 * m5;
  const float f3 = m3 * m8 - m6 * m5;
  const float f4 = m7 * m3 - m6 * m4;
  const float det = f4 * m2 + (f1 * m0 - f3 * m1);
  if (std::fabs(det) < 1e-12f || std::isnan(det)) {
    Matrix3SetIdentity(out);
    return;
  }

  const float s = 1.0f / det;
  out[0] = f1 * s;
  out[3] = -(f3 * s);
  out[6] = f4 * s;
  out[1] = -((m1 * m8 - m7 * m2) * s);
  out[4] = (m0 * m8 - m6 * m2) * s;
  out[7] = -((m7 * m0 - m6 * m1) * s);
  out[2] = (m1 * m5 - m2 * m4) * s;
  out[5] = -((m0 * m5 - m3 * m2) * s);
  out[8] = (m4 * m0 - m3 * m1) * s;
}

/**
 * @brief Multiplies two 3x3 matrices using float precision.
 * @param a Left operand (9 floats).
 * @param b Right operand (9 floats).
 * @param out Result of a * b (9 floats).
 */
void Matrix3MultiplyF(const float a[9], const float b[9], float out[9]) {
  Matrix3x3Multiply(a, b, out);
}

/**
 * @brief Multiplies a 3x3 matrix by a 3D vector using float precision.
 * @param out Result vector (3 floats).
 * @param m Input matrix (9 floats).
 * @param v Input vector (3 floats).
 */
void Matrix3Vector3MultiplyF(float out[3], const float m[9],
                             const float v[3]) {
  float vec[3] = {v[0], v[1], v[2]};
  Matrix3x3MultiplyVec3(m, vec);
  out[0] = vec[0];
  out[1] = vec[1];
  out[2] = vec[2];
}

/**
 * @brief Adds two 3D vectors.
 * @param out Result of a + b (3 floats).
 * @param a First operand (3 floats).
 * @param b Second operand (3 floats).
 */
double MatrixDeterminant(const float m[9]) {
  const double m0 = m[0], m1 = m[1], m2 = m[2], m3 = m[3], m4 = m[4];
  const double m5 = m[5], m6 = m[6], m7 = m[7], m8 = m[8];
  return (m7 * m3 - m6 * m4) * m2 +
         ((m4 * m8 - m7 * m5) * m0 - (m3 * m8 - m6 * m5) * m1);
}

/**
 * @brief Computes the inverse of a 3x3 matrix using cofactor expansion.
 *
 * If the determinant is zero or NaN, the input matrix is copied to the output.
 *
 * @param m Input matrix (9 floats).
 * @param out Output inverse matrix (9 floats).
 */
void Transpose3x3(const float in[9], float out[9]) {
  Matrix3Transpose(out, in);
}

void Matrix3Inverse(const float m[9], float out[9]) {
  Matrix3InverseF(m, out);
}

void MatrixInverse(const float m[9], float out[9]) {
  Matrix3InverseF(m, out);
}

void Matrix3x3MultiplyF(const float a[9], const float b[9], float out[9]) {
  Matrix3x3Multiply(a, b, out);
}

} // namespace granny
