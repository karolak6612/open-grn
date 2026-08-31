/**
 * @file mat3x3.cpp
 * @brief 3x3 matrix arithmetic and transformation implementations.
 */
#include "mat3x3.h"
#include <cmath>
#include <cstring>

namespace granny {
void Matrix3x3Multiply(const float a[9], const float b[9], float out[9]) {
  float result[9];
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      double acc = static_cast<double>(a[row * 3 + 0]) * b[0 * 3 + col];
      acc += static_cast<double>(a[row * 3 + 1]) * b[1 * 3 + col];
      acc += static_cast<double>(a[row * 3 + 2]) * b[2 * 3 + col];
      result[row * 3 + col] = static_cast<float>(acc);
    }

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
  float result[9];
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      double acc = static_cast<double>(a[0 * 3 + row]) * b[0 * 3 + col];
      acc += static_cast<double>(a[1 * 3 + row]) * b[1 * 3 + col];
      acc += static_cast<double>(a[2 * 3 + row]) * b[2 * 3 + col];
      result[row * 3 + col] = static_cast<float>(acc);
    }

  }

  std::memcpy(out, result, sizeof(result));
}

/**
 * @brief Multiplies a 3x3 matrix by a 3D vector in place.
 * @param m Input matrix (9 floats).
 * @param v Vector to transform (3 floats, modified in place).
 */
void Matrix3x3MultiplyVec3(const float m[9], float v[3]) {
  const float x = v[0], y = v[1], z = v[2];
  for (int row = 0; row < 3; ++row) {
    double acc = static_cast<double>(x) * m[row * 3 + 0];
    acc += static_cast<double>(y) * m[row * 3 + 1];
    acc += static_cast<double>(z) * m[row * 3 + 2];
    v[row] = static_cast<float>(acc);
  }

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
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      out[row * 3 + col] = (row == col) ? 1.0f : 0.0f;
    }

  }

}

/**
 * @brief Transposes a 3x3 matrix.
 * @param out Output transposed matrix (9 floats).
 * @param in Input matrix to transpose (9 floats).
 */
void Matrix3Transpose(float out[9], const float in[9]) {
  float result[9];
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      result[col * 3 + row] = in[row * 3 + col];
    }

  }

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
  float result[9];
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      float acc = a[row * 3 + 0] * b[0 * 3 + col];
      acc += a[row * 3 + 1] * b[1 * 3 + col];
      acc += a[row * 3 + 2] * b[2 * 3 + col];
      result[row * 3 + col] = acc;
    }

  }

  std::memcpy(out, result, sizeof(result));
}

/**
 * @brief Multiplies a 3x3 matrix by a 3D vector using float precision.
 * @param out Result vector (3 floats).
 * @param m Input matrix (9 floats).
 * @param v Input vector (3 floats).
 */
void Matrix3Vector3MultiplyF(float out[3], const float m[9],
                             const float v[3]) {
  float result[3];
  for (int row = 0; row < 3; ++row) {
    float acc = m[row * 3 + 0] * v[0];
    acc += m[row * 3 + 1] * v[1];
    acc += m[row * 3 + 2] * v[2];
    result[row] = acc;
  }

  out[0] = result[0];
  out[1] = result[1];
  out[2] = result[2];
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
