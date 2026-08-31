/**
 * @file transform_math.h
 * @brief Transform decomposition, composition, SRT unpacking, and bone state math helpers.
 */
#ifndef GRANNY_MATH_TRANSFORM_MATH_H
#define GRANNY_MATH_TRANSFORM_MATH_H

#include <cstdint>
#include "vec3.h"
#include "quat.h"
#include "mat3x3.h"
#include "bbox.h"

namespace granny {

struct Session;

/**
 * @brief Packs position, quaternion, and matrix into a 16-float transform block.
 * @param out  Output 16-float transform array.
 * @param pos  Position vector [3].
 * @param quat Orientation quaternion [4].
 * @param mat  3x3 orientation/scale matrix [9].
 */
void TransformPack(float out[16], const float pos[3],
                   const float quat[4], const float mat[9]);

/**
 * @brief Unpacks position, quaternion, and matrix from a 16-float transform block.
 * @param in   Input 16-float transform array.
 * @param pos  Output position vector [3].
 * @param quat Output orientation quaternion [4].
 * @param mat  Output 3x3 matrix [9].
 */
void TransformUnpack(const float in[16], float pos[3],
                     float quat[4], float mat[9]);

/**
 * @brief Rebuilds and normalizes a transform block's quaternion and rotation matrix.
 * @param in  Input transform block [16].
 * @param out Output reconstructed transform block [16].
 */
void TransformRebuild(const float in[16], float out[16]);

/**
 * @brief Composes parent transform @p p onto transform @p t (inout).
 * @param t Transform to transform [16] (inout).
 * @param p Parent transform [16].
 */
void TransformCompose(float t[16], const float p[16]);

/**
 * @brief Composes local 3x3 matrix from local 16-float transform block.
 * @param local Input 16-float local transform block.
 * @param out   Output 3x3 matrix [9].
 */
void ComposeLocalMatrix(const float local[16], float out[9]);

/**
 * @brief Composes a transform sample with a delta transform block.
 * @param this_transform Base transform [16] (inout).
 * @param delta          Delta transform [16].
 */
void TransformComposeSample(float this_transform[16], const float delta[16]);

/**
 * @brief Blends between this_transform and another transform using factor @p t.
 * @param this_transform Base transform [16] (inout).
 * @param t              Blend weight factor in [0, 1].
 * @param other          Target transform [16].
 */
void TransformBlend(float this_transform[16], float t,
                    const float other[16]);

/**
 * @brief Chains two transform samples into an output transform.
 * @param a   First transform [16].
 * @param b   Second transform [16].
 * @param out Output combined transform [16].
 */
void TransformChainSamples(const float a[16], const float b[16],
                           float out[16]);

/**
 * @brief Initializes a transform sample to the identity transform.
 * @param out Output 16-float identity transform.
 */
void TransformSampleIdentity(float out[16]);

/**
 * @brief Sets position and identity quaternion into a raw memory slot.
 * @param slot Raw memory slot buffer.
 */
void SetPosQuat(uint8_t *slot);

/**
 * @brief Sets identity quaternion and zero position into a raw memory slot.
 * @param slot Raw memory slot buffer.
 */
void SetQuatPos(uint8_t *slot);

/**
 * @brief Linearly interpolates TRS components between @p a and @p b.
 * @param a   Start TRS block.
 * @param b   End TRS block.
 * @param t   Interpolation factor.
 * @param out Output interpolated TRS block.
 */
void InterpolateLinearTRS(const float *a, const float *b, float t, float *out);

/**
 * @brief Composes local scale, rotation, and translation components.
 * @param pos      Output position [3].
 * @param quat     Output quaternion [4].
 * @param mat      Output matrix [9].
 * @param position Input position [3].
 * @param matrix   Input 3x3 matrix [9].
 * @param inv      Input inverse 3x3 matrix [9].
 */
void ComposeLocalSRT(float *pos, float *quat, float *mat,
                     const float position[3], const float matrix[9],
                     const float inv[9]);

/**
 * @brief Inverts a 3x3 matrix via cofactor expansion.
 * @param m   Input matrix [9].
 * @param out Output inverted matrix [9].
 */
void MatrixInverseCofactor(const float m[9], float out[9]);

/**
 * @brief Builds the transform state cache for a bone slot.
 * @param session Owning session.
 * @param state   Output transform state buffer.
 * @param local   Local 16-float transform.
 * @param world   World 16-float transform.
 */
void TransformStateBuild(const Session *session, uint8_t *state,
                         const float local[16], const float world[16]);

/**
 * @brief Copies a 3x3 matrix, optionally transposing during copy.
 * @param dst       Destination matrix buffer [9].
 * @param src       Source matrix buffer [9].
 * @param transpose If true, transposes during copy.
 */
void StoreMatrix(float *dst, const float *src, bool transpose);

/**
 * @brief Builds a 3x3 rotation matrix for Engine-specific yaw angles.
 * @param yaw_degrees Yaw angle in degrees.
 * @param out         Output 3x3 matrix [9].
 */
void BuildEngineYawMatrix(float yaw_degrees, float out[9]);

/**
 * @brief Builds a 3x3 rotation matrix from yaw in degrees.
 * @param yaw_degrees Yaw angle in degrees.
 * @param out         Output 3x3 matrix [9].
 */
void BuildYawMatrix(float yaw_degrees, float out[9]);

} // namespace granny

#endif // GRANNY_MATH_TRANSFORM_MATH_H
