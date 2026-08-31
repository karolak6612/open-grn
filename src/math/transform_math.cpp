/**
 * @file transform_math.cpp
 * @brief Transform compositions, decompositions, SRT packing/unpacking, and blending.
 */
#include "transform_math.h"
#include "session.h"
#include <cmath>
#include <cstring>

namespace granny {
void StoreMatrix(float *dst, const float *src, bool transpose) {
  if (!transpose) {
    std::memcpy(dst, src, 9 * sizeof(float));
    return;
  }

  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      dst[row * 3 + col] = src[col * 3 + row];
    }

  }

}

/**
 * @brief Converts a quaternion to a 3x3 row-major rotation matrix.
 *
 * Pure double path: all products/sums run in x87 extended precision.
 * Domain intermediates: xx=x*x, yy=y*y, zz=z*z, xy=x*y, xz=z*x,
 * yz=z*y, wx=w*x, wy=w*y, wz=w*z.
 *
 * @param q Input quaternion (x, y, z, w).
 * @param out Output 3x3 row-major matrix (9 floats).
 */
void TransformRebuild(const float in[16], float out[16]) {

  // Copy quat then re-normalize with (3 - q.q)*0.5. The store to out[0..3]

  // Store transform state array.

  out[0] = in[3];
  out[1] = in[4];
  out[2] = in[5];
  out[3] = in[6];
  const double q0 = out[0], q1 = out[1], q2 = out[2], q3 = out[3];
  const double qq = q0 * q0 + q1 * q1 + q2 * q2 + q3 * q3;
  double renorm = 1.0;
  if (qq > 1e-12) {
    renorm = (std::fabs(qq - 1.0) < 0.05) ? (3.0 - qq) * 0.5 : (1.0 / std::sqrt(qq));
  }
  out[0] = static_cast<float>(q0 * renorm);
  out[1] = static_cast<float>(q1 * renorm);
  out[2] = static_cast<float>(q2 * renorm);
  out[3] = static_cast<float>(q3 * renorm);
  const float x = out[0], y = out[1], z = out[2], w = out[3];
  const double xx = static_cast<double>(x) * x;
  const double yy = static_cast<double>(y) * y;
  const double zz = static_cast<double>(z) * z;
  const float yz = static_cast<float>(static_cast<double>(z) * y);
  const float wx = static_cast<float>(static_cast<double>(w) * x);
  const float wy = static_cast<float>(static_cast<double>(w) * y);
  const float xz = static_cast<float>(static_cast<double>(z) * x);
  const double xy = static_cast<double>(y) * x;
  const double wz = static_cast<double>(w) * z;
  float quatMat[9];
  quatMat[0] = static_cast<float>(1.0 - 2.0 * (yy + zz));
  quatMat[1] = static_cast<float>(2.0 * (xy - wz));
  quatMat[2] = static_cast<float>(2.0f * (wy + xz));
  quatMat[3] = static_cast<float>(2.0 * (xy + wz));
  quatMat[4] = static_cast<float>(1.0 - 2.0 * (zz + xx));
  quatMat[5] = static_cast<float>(2.0f * (yz - wx));
  quatMat[6] = static_cast<float>(2.0f * (xz - wy));
  quatMat[7] = static_cast<float>(2.0f * (wx + yz));
  quatMat[8] = static_cast<float>(1.0 - 2.0 * (yy + xx));

  // out.mat = quatMat * in.mat (quat left).

  // Products/sums run in x87 k=0,1,2 order; 53-bit double accumulation.

  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      double acc = static_cast<double>(in[7 + col]) * quatMat[row * 3 + 0];
      acc = static_cast<double>(in[10 + col]) * quatMat[row * 3 + 1] + acc;
      acc = static_cast<double>(in[13 + col]) * quatMat[row * 3 + 2] + acc;
      out[7 + row * 3 + col] = static_cast<float>(acc);
    }

  }

  out[4] = in[0];
  out[5] = in[1];
  out[6] = in[2];
}

/**
 * @brief Composes two transforms in place (world layout).
 *
 * Composes transform @p t with transform @p p, storing the result in @p t.
 * The association order and 53-bit double precision are pinned from
 *
 *
 * @param t Transform to compose into (in/out, 16 floats).
 * @param p Transform to compose with (16 floats).
 */
void TransformCompose(float t[16], const float p[16]) {
  const double q0 = t[0], q1 = t[1], q2 = t[2], q3 = t[3];
  const double p0 = p[0], p1 = p[1], p2 = p[2], p3 = p[3];
  double d = q2 * p1 - q1 * p2;
  double e = d + q3 * p0;
  t[0] = static_cast<float>(e + q0 * p3);
  d = q0 * p2 - q2 * p0;
  e = d + q3 * p1;
  t[1] = static_cast<float>(e + q1 * p3);
  d = q1 * p0 - q0 * p1;
  e = d + q3 * p2;
  t[2] = static_cast<float>(e + q2 * p3);
  const double s1 = q2 * p2 + q1 * p1;
  const double s2 = s1 + q0 * p0;
  t[3] = static_cast<float>(q3 * p3 - s2);
  const double f4 = t[4];
  const double f5 = t[5];
  const double f6 = t[6];
  for (int c = 0; c < 3; ++c) {
    const float *pr = p + 7 + c * 3;
    t[4 + c] = static_cast<float>(f6 * pr[2] + f5 * pr[1] + f4 * pr[0]);
  }

  t[4] += p[4];
  t[5] += p[5];
  t[6] += p[6];

  // Matrix product (p*t, p left): per-column term orders.

  // Products/sums round at 53 bits.

  float temp[9];
  for (int row = 0; row < 3; ++row) {
    const float *pr = p + 7 + row * 3;
    temp[row * 3 + 0] = static_cast<float>(
        (static_cast<double>(pr[1]) * t[10] +
         static_cast<double>(pr[2]) * t[13]) +
        static_cast<double>(pr[0]) * t[7]);
    temp[row * 3 + 1] = static_cast<float>(
        (static_cast<double>(pr[2]) * t[14] +
         static_cast<double>(pr[1]) * t[11]) +
        static_cast<double>(pr[0]) * t[8]);
    temp[row * 3 + 2] = static_cast<float>(
        (static_cast<double>(pr[1]) * t[12] +
         static_cast<double>(pr[0]) * t[9]) +
        static_cast<double>(pr[2]) * t[15]);
  }

  std::memcpy(t + 7, temp, 9 * sizeof(float));
}

/**
 * @brief Computes the local matrix from a quaternion and matrix.
 *
 * Pure float path: all intermediates are float. Quat at local[3..6],
 * matrix at local[7..15]. Computes quatMat * localMat.
 *
 * @param local Input local transform layout: [3..6]=quat, [7..15]=3x3 matrix.
 * @param out Output 3x3 row-major matrix (9 floats).
 */
void ComposeLocalMatrix(const float local[16], float out[9]) {
  const float x = local[3];
  const float y = local[4];
  const float z = local[5];
  const float w = local[6];
  const float xx = x * x;
  const float yy = y * y;
  const float zz = z * z;
  const float xy = x * y;
  const float xz = z * x;
  const float yz = z * y;
  const float wx = w * x;
  const float wy = w * y;
  const float wz = w * z;
  float quatMat[9];
  quatMat[0] = 1.0f - 2.0f * (yy + zz);
  quatMat[1] = 2.0f * (xy - wz);
  quatMat[2] = 2.0f * (xz + wy);
  quatMat[3] = 2.0f * (xy + wz);
  quatMat[4] = 1.0f - 2.0f * (zz + xx);
  quatMat[5] = 2.0f * (yz - wx);
  quatMat[6] = 2.0f * (xz - wy);
  quatMat[7] = 2.0f * (yz + wx);
  quatMat[8] = 1.0f - 2.0f * (yy + xx);

  // out = quatMat * localMat (float accumulation).

  float prod[9];
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      float acc = local[7 + col] * quatMat[row * 3 + 0];
      acc = quatMat[row * 3 + 1] * local[10 + col] + acc;
      acc = quatMat[row * 3 + 2] * local[13 + col] + acc;
      prod[row * 3 + col] = acc;
    }

  }

  std::memcpy(out, prod, sizeof(prod));
}

/**
 * @brief Computes the dot product of two quaternions.
 * @param a First quaternion (4 floats).
 * @param b Second quaternion (4 floats).
 * @return Dot product as a float.
 */
void TransformComposeSample(float this_transform[16], const float delta[16]) {
  float *q_this = this_transform + 3;
  const float *q_delta = delta + 3;
  const double qx =
      static_cast<double>(q_this[3]) * q_delta[0] +
      static_cast<double>(q_this[0]) * q_delta[3] +
      (static_cast<double>(q_this[2]) * q_delta[1] -
       static_cast<double>(q_this[1]) * q_delta[2]);
  const double qy =
      static_cast<double>(q_this[3]) * q_delta[1] +
      static_cast<double>(q_this[1]) * q_delta[3] +
      (static_cast<double>(q_this[0]) * q_delta[2] -
       static_cast<double>(q_this[2]) * q_delta[0]);
  const double qz =
      static_cast<double>(q_this[3]) * q_delta[2] +
      static_cast<double>(q_this[2]) * q_delta[3] +
      (static_cast<double>(q_this[1]) * q_delta[0] -
       static_cast<double>(q_this[0]) * q_delta[1]);
  const double qw =
      static_cast<double>(q_this[3]) * q_delta[3] -
      (static_cast<double>(q_this[1]) * q_delta[1] +
       static_cast<double>(q_this[2]) * q_delta[2] +
       static_cast<double>(q_this[0]) * q_delta[0]);
  const double qq = qx * qx + qy * qy + qz * qz + qw * qw;
  double renorm = 1.0;
  if (qq > 1e-12) {
    renorm = (std::fabs(qq - 1.0) < 0.05) ? (3.0 - qq) * 0.5 : (1.0 / std::sqrt(qq));
  }
  q_this[0] = static_cast<float>(qx * renorm);
  q_this[1] = static_cast<float>(qy * renorm);
  q_this[2] = static_cast<float>(qz * renorm);
  q_this[3] = static_cast<float>(qw * renorm);
  float r_delta[9];
  QuatToMatrix(q_delta, r_delta);
  float r_this[9];
  QuatToMatrix(q_this, r_this);
  const float *mat_delta = delta + 7;
  float *mat_this = this_transform + 7;
  float tmp[9];
  Matrix3x3Multiply(mat_delta, r_delta, tmp);
  float r_this_trans[9];
  Matrix3Transpose(r_this_trans, r_this);
  float out_mat[9];
  Matrix3x3Multiply(r_this_trans, tmp, out_mat);
  std::memcpy(mat_this, out_mat, sizeof(out_mat));

  Matrix3x3MultiplyVec3(mat_delta, this_transform);
  Matrix3x3MultiplyVec3(r_delta, this_transform);
  this_transform[0] += delta[0];
  this_transform[1] += delta[1];
  this_transform[2] += delta[2];
}

/**
 * @brief Blends two sample-layout transforms using SLERP and lerp.
 *
 * Uses spherical linear interpolation for the quaternion and linear
 * interpolation for position and scale-shear components.
 *
 * @param this_transform Transform to blend into (in/out, 16 floats).
 * @param t Interpolation parameter in [0, 1].
 * @param other Target transform to blend towards (16 floats).
 */
void TransformBlend(float this_transform[16], float t, const float other[16]) {
  const float this_weight = 1.0f - t;
  for (int i = 0; i < 3; ++i) {
    this_transform[i] =
        this_weight * this_transform[i] + t * other[i];
  }

  const float *q_this = this_transform + 3;
  const float *q_other = other + 3;
  double dot = QuatDot(q_this, q_other);
  double sign = 1.0;
  if (dot < 0.0) {
    dot = -dot;
    sign = -1.0;
  }

  double w_this;
  double w_other;
  if (1.0 - dot <= 0.0001) {
    w_this = sign * this_weight;
    w_other = t;
  } else {

    const double angle = std::acos(dot);
    const double s = std::sin(angle);
    w_this = sign * std::sin(angle * this_weight) / s;
    w_other = std::sin(angle * t) / s;
  }

  float blended[4];
  for (int i = 0; i < 4; ++i) {
    blended[i] = static_cast<float>(w_this * q_this[i] + w_other * q_other[i]);
  }

  const double qq = static_cast<double>(blended[0]) * blended[0] +
                     static_cast<double>(blended[1]) * blended[1] +
                     static_cast<double>(blended[2]) * blended[2] +
                     static_cast<double>(blended[3]) * blended[3];
  double renorm_blend = 1.0;
  if (qq > 1e-12) {
    renorm_blend = (std::fabs(qq - 1.0) < 0.05) ? (3.0 - qq) * 0.5 : (1.0 / std::sqrt(qq));
  }
  for (int i = 0; i < 4; ++i) {
    this_transform[3 + i] = static_cast<float>(blended[i] * renorm_blend);
  }

  for (int i = 0; i < 9; ++i) {
    this_transform[7 + i] =
        this_weight * this_transform[7 + i] + t * other[7 + i];
  }

}

/**
 * @brief Scales a 3D vector by a scalar value.
 * @param scalar Pointer to the scalar multiplier.
 * @param v Input vector (3 floats).
 * @param out Result of scalar * v (3 floats).
 */
void TransformPack(float out[16], const float pos[3], const float quat[4],
                   const float mat[9]) {
  out[0] = pos[0];
  out[1] = pos[1];
  out[2] = pos[2];
  out[3] = quat[0];
  out[4] = quat[1];
  out[5] = quat[2];
  out[6] = quat[3];
  std::memcpy(out + 7, mat, 9 * sizeof(float));
}

/**
 * @brief Computes the conjugate of a quaternion.
 * @param out Output conjugated quaternion (4 floats).
 * @param q Input quaternion (4 floats).
 */
void TransformSampleIdentity(float out[16]) {
  out[0] = out[1] = out[2] = 0.0f;
  out[3] = out[4] = out[5] = 0.0f;
  out[6] = 1.0f;
  Matrix3SetIdentity(out + 7);
}

/**
 * @brief Multiplies two quaternions via Hamilton product (unrenormalized).
 * @param out Result quaternion (4 floats).
 * @param a First quaternion (4 floats).
 * @param b Second quaternion (4 floats).
 */
void TransformChainSamples(const float a[16], const float b[16],
                           float out[16]) {
  const float *aq = a + 3;
  const float *bq = b + 3;
  float cross[3];
  Vec3Cross(cross, aq, bq);
  float qx = aq[3] * bq[0] + bq[3] * aq[0] + cross[0];
  float qy = aq[3] * bq[1] + bq[3] * aq[1] + cross[1];
  float qz = aq[3] * bq[2] + bq[3] * aq[2] + cross[2];
  const float dot = aq[0] * bq[0] + aq[1] * bq[1] + aq[2] * bq[2];
  float qw = aq[3] * bq[3] - dot;
  float matA[9];
  QuatToMatrix(aq, matA);
  float matB[9];
  QuatToMatrix(bq, matB);
  float matBt[9];
  Matrix3Transpose(matBt, matB);
  float tmp1[9];
  Matrix3x3Multiply(matBt, a + 7, tmp1);
  float tmp2[9];
  Matrix3x3Multiply(tmp1, matB, tmp2);
  float result_mat[9];
  Matrix3x3Multiply(tmp2, b + 7, result_mat);
  float pos_vec[3] = {b[0], b[1], b[2]};
  Matrix3x3MultiplyVec3(a + 7, pos_vec);
  Matrix3x3MultiplyVec3(matA, pos_vec);
  const float result_pos[3] = {a[0] + pos_vec[0], a[1] + pos_vec[1],
                               a[2] + pos_vec[2]};
  const float result_quat[4] = {qx, qy, qz, qw};
  TransformPack(out, result_pos, result_quat, result_mat);
}

/**
 * @brief Accumulates a transformed bounding box into min/max extents.
 *
 * Iterates over all 8 corners of the oriented box defined by @p bpos,
 * @p bmat, and @p p5, expanding the min/max extents.
 *
 * @param min_out Minimum extents (3 floats, updated in place).
 * @param max_out Maximum extents (3 floats, updated in place).
 * @param bpos Box center position (3 floats).
 * @param bmat Box orientation matrix (3 column vectors, 9 floats).
 * @param p5 Box half-extents along each axis (3 floats).
 */
void MatrixInverseCofactor(const float m[9], float out[9]) {
  const double det = MatrixDeterminant(m);
  if (det == 0.0 || det != det) {
    std::memcpy(out, m, 9 * sizeof(float));
    return;
  }

  const double s = 1.0 / det;
  const double m0 = m[0], m1 = m[1], m2 = m[2], m3 = m[3], m4 = m[4];
  const double m5 = m[5], m6 = m[6], m7 = m[7], m8 = m[8];
  out[0] = static_cast<float>((m4 * m8 - m5 * m7) * s);
  out[3] = static_cast<float>(-((m3 * m8 - m6 * m7) * s));
  out[6] = static_cast<float>((m3 * m5 - m6 * m4) * s);
  out[1] = static_cast<float>(-((m8 * m1 - m7 * m2) * s));
  out[4] = static_cast<float>((m8 * m0 - m6 * m2) * s);
  out[7] = static_cast<float>(-((m7 * m0 - m6 * m1) * s));
  out[2] = static_cast<float>((m5 * m1 - m4 * m2) * s);
  out[5] = static_cast<float>(-((m5 * m0 - m3 * m2) * s));
  out[8] = static_cast<float>((m4 * m0 - m3 * m1) * s);
}

/**
 * @brief Builds a bone transform state from local/world transforms.
 *
 * Fills a transform state buffer based on flag-selected components.
 * Flags at state+0xC: 1=pos, 2=orientation, 4=quat, 8=scaleShearInv,
 * 0x10=scaleShear, 0x100 selects local vs world source.
 *
 * @param session Session containing preferences (e.g. transpose flag).
 * @param state Transform state buffer (at least 0x20 + component sizes).
 * @param local Local transform layout (16 floats).
 * @param world World transform layout (16 floats).
 */
void TransformStateBuild(const Session *session, uint8_t *state,
                         const float local[16], const float world[16]) {
  const uint32_t flags = *reinterpret_cast<const uint32_t *>(state + 0xC);
  const bool use_world = (flags & 0x100) == 0;
  if ((flags & 1) != 0) {
    const float *src = local;
    if (use_world) {
      src = world + 4;
    }

    std::memcpy(state + 0x20, src, 3 * sizeof(float));
  }

  if ((flags & 2) != 0) {
    const float *q = world;
    if (!use_world) {
      q = local + 3;
    }

    const double xx = static_cast<double>(q[0]) * q[0];
    const double yy = static_cast<double>(q[1]) * q[1];
    const double zz = static_cast<double>(q[2]) * q[2];
    const float yz = static_cast<float>(static_cast<double>(q[2]) * q[1]);
    const float wx = static_cast<float>(static_cast<double>(q[3]) * q[0]);
    const float wy = static_cast<float>(static_cast<double>(q[3]) * q[1]);
    const float xz = static_cast<float>(static_cast<double>(q[2]) * q[0]);
    const double xy = static_cast<double>(q[1]) * q[0];
    const double wz = static_cast<double>(q[3]) * q[2];
    float mat[9];
    mat[0] = static_cast<float>(1.0 - 2.0 * (yy + zz));
    mat[1] = static_cast<float>(2.0 * (xy - wz));
    mat[2] = static_cast<float>(2.0f * (wy + xz));
    mat[3] = static_cast<float>(2.0 * (xy + wz));
    mat[4] = static_cast<float>(1.0 - 2.0 * (zz + xx));
    mat[5] = static_cast<float>(2.0f * (yz - wx));
    mat[6] = static_cast<float>(2.0f * (xz - wy));
    mat[7] = static_cast<float>(2.0f * (wx + yz));
    mat[8] = static_cast<float>(1.0 - 2.0 * (yy + xx));
    StoreMatrix(reinterpret_cast<float *>(state + 0x2C), mat,
                session->Pref1 != 0);
  }

  if ((flags & 4) != 0) {
    const float *q = world;
    if (!use_world) {
      q = local + 3;
    }

    std::memcpy(state + 0x50, q, 4 * sizeof(float));
  }

  if ((flags & 8) != 0) {
    if (!use_world) {
      StoreMatrix(reinterpret_cast<float *>(state + 0x60), local + 7,
                  session->Pref1 != 0);
    } else {

      const float conj[4] = {-world[0], -world[1], -world[2], world[3]};
      float qm[9];
      QuatToMatrix(conj, qm);
      float prod[9];
      for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
          double acc = static_cast<double>(qm[row * 3 + 0]) * world[7 + col];
          acc = qm[row * 3 + 1] * static_cast<double>(world[10 + col]) + acc;
          acc = qm[row * 3 + 2] * static_cast<double>(world[13 + col]) + acc;
          prod[row * 3 + col] = static_cast<float>(acc);
        }

      }

      StoreMatrix(reinterpret_cast<float *>(state + 0x60), prod,
                  session->Pref1 != 0);
    }

  }

  if ((flags & 0x10) != 0) {
    if (!use_world) {
      float prod[9];
      ComposeLocalMatrix(local, prod);
      StoreMatrix(reinterpret_cast<float *>(state + 0x84), prod,
                  session->Pref1 != 0);
    } else {

      StoreMatrix(reinterpret_cast<float *>(state + 0x84), world + 7,
                  session->Pref1 != 0);
    }

  }

}

/**
 * @brief Converts a 3x3 rotation matrix to a quaternion.
 *
 * Uses the largest-diagonal-component method with four branches
 * to avoid numerical instability. Output is in (x, y, z, w) order.
 *
 * @param m Input 3x3 row-major matrix (9 floats).
 * @param out Output quaternion in (x, y, z, w) order (4 floats).
 */
void ComposeLocalSRT(float *pos, float *quat, float *mat,
                     const float position[3], const float matrix[9],
                     const float inv[9]) {
  if (pos != nullptr) {
    float p[3] = {pos[0], pos[1], pos[2]};
    Matrix3x3MultiplyVec3(matrix, p);
    pos[0] = p[0] + position[0];
    pos[1] = p[1] + position[1];
    pos[2] = p[2] + position[2];
  }

  if (quat != nullptr) {
    const float len = std::sqrt(QuatDot(quat, quat));
    float q[4] = {quat[0], quat[1], quat[2], quat[3]};
    if (len > 0.0f) {
      const float inv_len = 1.0f / len;
      for (int i = 0; i < 4; ++i) q[i] *= inv_len;
    }

    float r[9];
    QuatToMatrix(q, r);
    float tmp[9];
    float r2[9];
    Matrix3x3Multiply(matrix, r, tmp);
    Matrix3x3Multiply(tmp, inv, r2);
    MatrixToQuat(r2, quat);
    for (int i = 0; i < 4; ++i) quat[i] *= len;
  }

  if (mat != nullptr) {
    float tmp[9];
    float out[9];
    Matrix3x3Multiply(matrix, mat, tmp);
    Matrix3x3Multiply(tmp, inv, out);
    std::memcpy(mat, out, sizeof(out));
  }

}

/**
 * @brief Builds a rotation matrix from a yaw angle (degrees) with +180 offset.
 *
 * Produces R_y(yaw + 180), a Y-axis rotation with both cos and sin negated.
 *
 * @param yaw_degrees Yaw angle in degrees.
 * @param out Output 3x3 row-major rotation matrix (9 floats).
 */
void BuildEngineYawMatrix(float yaw_degrees, float out[9]) {
  const double kDegToRad = 0.017453292519943295;
  double rad = static_cast<double>(yaw_degrees) * kDegToRad;
  float c = static_cast<float>(std::cos(rad));
  float s = static_cast<float>(std::sin(rad));
  float len = std::sqrt(c * c + s * s);
  if (len >= 1e-07f) {
    float inv = 1.0f / len;
    c *= inv;
    s *= inv;
  } else {

    c = 0.0f;
    s = 0.0f;
  }

  float neg_c = -c;
  float neg_s = -s;
  out[0] = neg_c;
  out[1] = 0.0f;
  out[2] = neg_s;
  out[3] = 0.0f;
  out[4] = 1.0f;
  out[5] = 0.0f;
  out[6] = -neg_s;
  out[7] = 0.0f;
  out[8] = neg_c;
}

/**
 * @brief Builds a standard rotation matrix from a yaw angle (degrees).
 *
 * Produces R_y(yaw), a standard Y-axis rotation without offset.
 *
 * @param yaw_degrees Yaw angle in degrees.
 * @param out Output 3x3 row-major rotation matrix (9 floats).
 */
void BuildYawMatrix(float yaw_degrees, float out[9]) {
  const double kDegToRad = 0.017453292519943295;
  double rad = static_cast<double>(yaw_degrees) * kDegToRad;
  float c = static_cast<float>(std::cos(rad));
  float s = static_cast<float>(std::sin(rad));
  out[0] = c;
  out[1] = 0.0f;
  out[2] = s;
  out[3] = 0.0f;
  out[4] = 1.0f;
  out[5] = 0.0f;
  out[6] = -s;
  out[7] = 0.0f;
  out[8] = c;
}

void SetPosQuat(uint8_t *slot) {
  float *dst = reinterpret_cast<float *>(slot);
  TransformSampleIdentity(dst);
}

void SetQuatPos(uint8_t *slot) {
  float *dst = reinterpret_cast<float *>(slot);
  dst[0] = 0.0f; dst[1] = 0.0f; dst[2] = 0.0f; dst[3] = 1.0f;
  dst[4] = 0.0f; dst[5] = 0.0f; dst[6] = 0.0f;
  Matrix3SetIdentity(dst + 7);
}

void TransformUnpack(const float in[16], float pos[3],
                     float quat[4], float mat[9]) {
  std::memcpy(pos, in, 3 * sizeof(float));
  std::memcpy(quat, in + 3, 4 * sizeof(float));
  std::memcpy(mat, in + 7, 9 * sizeof(float));
}

void InterpolateLinearTRS(const float *a, const float *b, float t, float *out) {
  LerpVector(a, b, t, out);
  QuatSlerp(a + 3, b + 3, t, out + 3);
  for (int i = 0; i < 9; ++i) {
    out[7 + i] = a[7 + i] + t * (b[7 + i] - a[7 + i]);
  }
}

} // namespace granny
