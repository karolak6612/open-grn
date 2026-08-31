/**
 * @file model_transform.cpp
 * @brief Model coordinate system transformation implementation.
 */
#include "model_transform.h"
#include "transform_math.h"
#include "mat3x3.h"
#include "quat.h"
#include "vec3.h"
#include <cmath>
#include <cstring>

namespace granny {

void ComposeSlotTransform(uint8_t *slot, const float position[3],
                          const float matrix[9], const float inv[9]) {
  float *old_pos = reinterpret_cast<float *>(slot + 0x28);
  float *old_quat = reinterpret_cast<float *>(slot + 0x34);
  float *old_mat = reinterpret_cast<float *>(slot + 0x44);

  float new_pos[3] = {old_pos[0], old_pos[1], old_pos[2]};
  granny::Matrix3x3MultiplyVec3(matrix, new_pos);
  new_pos[0] += position[0];
  new_pos[1] += position[1];
  new_pos[2] += position[2];

  const float len = std::sqrt(granny::QuatDot(old_quat, old_quat));
  float q_norm[4] = {old_quat[0], old_quat[1], old_quat[2], old_quat[3]};
  if (len > 1e-12f) {
    const float inv_len = 1.0f / len;
    for (int i = 0; i < 4; ++i) q_norm[i] *= inv_len;
  } else {
    q_norm[0] = 0.0f; q_norm[1] = 0.0f; q_norm[2] = 0.0f; q_norm[3] = 1.0f;
  }
  float r[9];
  granny::QuatToMatrix(q_norm, r);
  float tmp[9];
  float r2[9];
  granny::Matrix3x3Multiply(matrix, r, tmp);
  granny::Matrix3x3Multiply(tmp, inv, r2);
  float new_quat[4];
  granny::MatrixToQuat(r2, new_quat);
  for (int i = 0; i < 4; ++i) new_quat[i] *= len;

  float tmp2[9];
  float new_mat[9];
  granny::Matrix3x3Multiply(matrix, old_mat, tmp2);
  granny::Matrix3x3Multiply(tmp2, inv, new_mat);

  old_pos[0] = new_pos[0];
  old_pos[1] = new_pos[1];
  old_pos[2] = new_pos[2];
  old_quat[0] = new_quat[0];
  old_quat[1] = new_quat[1];
  old_quat[2] = new_quat[2];
  old_quat[3] = new_quat[3];
  std::memcpy(old_mat, new_mat, 9 * sizeof(float));
}

void ModelGetRecommendedTransformVector(const float tool_pos[3],
                                        const float tool_mat[36],
                                        const float origin[3],
                                        const float right[3],
                                        const float up[3],
                                        const float back[3],
                                        float out_pos[3], float out_quat[4],
                                        float out_mat[9], float out_inv[9]) {
  const float *src_r = tool_mat;
  const float *src_u = tool_mat + 3;
  const float *src_b = tool_mat + 6;

  float target_mat[9] = {
    right[0], right[1], right[2],
    up[0],    up[1],    up[2],
    back[0],  back[1],  back[2]
  };

  float src_mat[9] = {
    src_r[0], src_r[1], src_r[2],
    src_u[0], src_u[1], src_u[2],
    src_b[0], src_b[1], src_b[2]
  };

  float src_inv[9];
  Matrix3InverseF(src_mat, src_inv);
  Matrix3x3Multiply(target_mat, src_inv, out_mat);
  Matrix3InverseF(out_mat, out_inv);
  MatrixToQuat(out_mat, out_quat);

  out_pos[0] = origin[0] - tool_pos[0];
  out_pos[1] = origin[1] - tool_pos[1];
  out_pos[2] = origin[2] - tool_pos[2];
}

void ModelGetRecommendedTransform(const Model *model,
                                  const float target_origin[3],
                                  const float target_right[3],
                                  const float target_up[3],
                                  const float target_back[3],
                                  float out_pos[3], float out_quat[4],
                                  float out_mat[9], float out_inv[9]) {
  if (model == nullptr) return;
  ModelGetRecommendedTransformVector(model->ToolPosition, model->ToolMatrix,
                                     target_origin, target_right, target_up, target_back,
                                     out_pos, out_quat, out_mat, out_inv);
}

} // namespace granny
