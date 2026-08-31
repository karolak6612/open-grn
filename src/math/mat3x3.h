/**
 * @file mat3x3.h
 * @brief 3x3 matrix arithmetic, inversion, determinant, and multiplication functions.
 */
#ifndef GRANNY_MATH_MAT3X3_H
#define GRANNY_MATH_MAT3X3_H

#include <cstdint>

namespace granny {

/**
 * @struct Matrix3x3
 * @brief Row-major 3x3 floating-point matrix container.
 */
struct Matrix3x3 {
  float m[9]; ///< 9 row-major float components.
};

/**
 * @brief Initializes a 3x3 matrix to the identity matrix.
 * @param out Output matrix buffer [9].
 */
void Matrix3SetIdentity(float out[9]);

/**
 * @brief Transposes a 3x3 matrix.
 * @param out Transposed output matrix [9].
 * @param in  Input matrix [9].
 */
void Matrix3Transpose(float out[9], const float in[9]);

/**
 * @brief Transposes a 3x3 matrix (alias).
 * @param in  Input matrix [9].
 * @param out Transposed output matrix [9].
 */
void Transpose3x3(const float in[9], float out[9]);

/**
 * @brief Inverts a 3x3 matrix using full cofactor decomposition.
 * @param m   Input matrix [9].
 * @param out Inverted output matrix [9].
 */
void Matrix3Inverse(const float m[9], float out[9]);

/**
 * @brief Inverts a 3x3 matrix using float-precision arithmetic.
 * @param m   Input matrix [9].
 * @param out Inverted output matrix [9].
 */
void Matrix3InverseF(const float m[9], float out[9]);

/**
 * @brief Inverts a 3x3 matrix (alias).
 * @param m   Input matrix [9].
 * @param out Inverted output matrix [9].
 */
void MatrixInverse(const float m[9], float out[9]);

/**
 * @brief Computes the determinant of a 3x3 matrix.
 * @param m Input matrix [9].
 * @return Determinant scalar value.
 */
double MatrixDeterminant(const float m[9]);

/**
 * @brief Multiplies two 3x3 matrices (out = a * b).
 * @param a   Left operand matrix [9].
 * @param b   Right operand matrix [9].
 * @param out Output matrix [9].
 */
void Matrix3x3Multiply(const float a[9], const float b[9], float out[9]);

/**
 * @brief Multiplies two 3x3 matrices (out = a * b).
 * @param a   Left operand matrix [9].
 * @param b   Right operand matrix [9].
 * @param out Output matrix [9].
 */
void Matrix3x3MultiplyF(const float a[9], const float b[9], float out[9]);

/**
 * @brief Multiplies two 3x3 matrices (out = a * b).
 * @param a   Left operand matrix [9].
 * @param b   Right operand matrix [9].
 * @param out Output matrix [9].
 */
void Matrix3MultiplyF(const float a[9], const float b[9], float out[9]);

/**
 * @brief Multiplies the transpose of matrix @p a by matrix @p b (out = a^T * b).
 * @param a   Left operand matrix to transpose [9].
 * @param b   Right operand matrix [9].
 * @param out Output matrix [9].
 */
void Matrix3x3MultiplyTransA(const float a[9], const float b[9], float out[9]);

/**
 * @brief Transforms a 3D vector by a 3x3 matrix in place.
 * @param m Input matrix [9].
 * @param v Vector to transform [3] (inout).
 */
void Matrix3x3MultiplyVec3(const float m[9], float v[3]);

/**
 * @brief Transforms a 3D vector by a 3x3 matrix into an output vector.
 * @param out Output transformed vector [3].
 * @param m   Input matrix [9].
 * @param v   Input vector [3].
 */
void Matrix3Vector3MultiplyF(float out[3], const float m[9], const float v[3]);

} // namespace granny

#endif // GRANNY_MATH_MAT3X3_H
