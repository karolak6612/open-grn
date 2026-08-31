/** @file
 * @brief Coordinate-system and transform exports.
 *
 * Provides exported functions for querying tool coordinate systems,
 * transforming models and animations, and computing recommended
 * transforms from orientation/scale/position inputs.
 */
#include <windows.h>
#include "skin_blend.h"
#include <cmath>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "animation.h"
#include "interleaved_track.h"
#include "split_track.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "transform_math.h"
#include "logger.h"

namespace {

constexpr float kMatrixEpsilon = 1.0e-30f; ///< Threshold for singular-matrix detection.

/** @brief Look up a session by its file cookie.
 *  @param file_cookie The file registry key.
 *  @return Pointer to the session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/** @brief Look up a model by its object cookie.
 *  @param session      Active session owning the model.
 *  @param model_cookie Model registry key.
 *  @return Pointer to the model, or nullptr if not found.
 */
granny::Model *FindModel(granny::Session *session, uint32_t model_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Models, model_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Model *>(handle->Object);
}

/** @brief Look up an animation by its object cookie.
 *  @param session     Active session owning the animation.
 *  @param anim_cookie Animation registry key.
 *  @return Pointer to the animation, or nullptr if not found.
 */
granny::Animation *FindAnimation(granny::Session *session,
                                 uint32_t anim_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Animations, anim_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Animation *>(handle->Object);
}

/** @brief Transpose a 3x3 matrix stored in row-major order.
 *  @param in  Source 9-element matrix.
 *  @param out Destination 9-element matrix.
 */
void Transpose3x3(const float in[9], float out[9]) {
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      out[row * 3 + col] = in[col * 3 + row];
    }
  }
}

/** @brief Invert a 3x3 matrix via adjugate/determinant.
 *
 *  Falls back to a copy of the input when the determinant is
 *  near-zero or NaN.
 *
 *  @param m   Source 9-element matrix.
 *  @param out Destination 9-element inverse matrix.
 */
void MatrixInverse(const float m[9], float out[9]) {
  const float fVar3 = m[4] * m[8] - m[7] * m[5];
  const float fVar1 = m[3] * m[8] - m[6] * m[5];
  const float fVar2 = m[7] * m[3] - m[6] * m[4];
  const float det = fVar2 * m[2] + (fVar3 * m[0] - fVar1 * m[1]);
  if (det == kMatrixEpsilon || det != det) {
    std::memcpy(out, m, 9 * sizeof(float));
    return;
  }
  const float s = 1.0f / det;
  out[0] = fVar3 * s;
  out[1] = -((m[1] * m[8] - m[7] * m[2]) * s);
  out[2] = (m[1] * m[5] - m[2] * m[4]) * s;
  out[3] = -(fVar1 * s);
  out[4] = (m[0] * m[8] - m[6] * m[2]) * s;
  out[5] = -((m[0] * m[5] - m[3] * m[2]) * s);
  out[6] = fVar2 * s;
  out[7] = -((m[7] * m[0] - m[6] * m[1]) * s);
  out[8] = (m[4] * m[0] - m[3] * m[1]) * s;
}

/** @brief Compose a position/matrix pair against a bone slot's local transform.
 *
 *  Updates the slot's position, quaternion, and scale-shear fields in
 *  place by applying a similarity (conjugation) transform.
 *
 *  @param slot     Pointer to the bone slot data.
 *  @param position Translation vector (3 floats).
 *  @param matrix   Rotation/scale matrix (9 floats, row-major).
 *  @param inv      Pre-computed inverse of @p matrix (9 floats).
 */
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
  if (len > 0.0f) {
    const float inv_len = 1.0f / len;
    for (int i = 0; i < 4; ++i) q_norm[i] *= inv_len;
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

/** @brief Multiply a 3x3 matrix by a 3-element vector.
 *  @param m   Source 9-element matrix (row-major).
 *  @param v   Source 3-element vector.
 *  @param out Destination 3-element result.
 */
void MatrixVector(const float m[9], const float v[3], float out[3]) {
  for (int row = 0; row < 3; ++row) {
    float acc = v[0] * m[row * 3 + 0];
    acc = v[1] * m[row * 3 + 1] + acc;
    acc = v[2] * m[row * 3 + 2] + acc;
    out[row] = acc;
  }
}

/** @brief Multiply two 3x3 matrices.
 *  @param scale Left-hand 9-element matrix (row-major).
 *  @param inv   Right-hand 9-element matrix (row-major).
 *  @param prod  Destination 9-element product.
 */
void MatrixMultiply(const float scale[9], const float inv[9],
                    float prod[9]) {
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      float acc = inv[col] * scale[row * 3 + 0];
      acc = inv[3 + col] * scale[row * 3 + 1] + acc;
      acc = inv[6 + col] * scale[row * 3 + 2] + acc;
      prod[row * 3 + col] = acc;
    }
  }
}

} // namespace

extern "C" {

/** @brief Internal implementation of GrannyGetToolCoordinateSystemForModel.
 *
 *  @param handle Model handle (file cookie + object cookie).
 *  @param out1   Receives the tool position (3 floats).
 *  @param out2   Receives the tool orientation matrix (9 floats).
 *  @return Result code.
 */
static int GrannyGetToolCoordinateSystemForModel_Impl(granny_model handle,
                                                    float *out1,
                                                    float *out2) {
  granny::ResultContextPush("GrannyGetToolCoordinateSystemForModel");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetToolCoordinateSystemForModel@16");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(handle.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out1 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out2 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *model = FindModel(session, handle.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  std::memcpy(out1, model->ToolPosition, 3 * sizeof(float));
  std::memcpy(out2, model->ToolMatrix, 9 * sizeof(float));
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyGetToolCoordinateSystemForAnimation.
 *
 *  @param handle Animation handle (file cookie + object cookie).
 *  @param out1   Receives the tool position (3 floats).
 *  @param out2   Receives the tool orientation matrix (9 floats).
 *  @return Result code.
 */
static int GrannyGetToolCoordinateSystemForAnimation_Impl(
    granny_animation handle, float *out1, float *out2) {
  granny::ResultContextPush("GrannyGetToolCoordinateSystemForAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetToolCoordinateSystemForAnimation@16");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(handle.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out1 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out2 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Animation *anim = FindAnimation(session, handle.ObjectCookie);
  if (anim == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  std::memcpy(out1, anim->ToolPosition, 3 * sizeof(float));
  std::memcpy(out2, anim->ToolMatrix, 9 * sizeof(float));
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyTransformModel.
 *
 *  Composes the given position and matrix against every bone slot's
 *  local transform and accumulates the mesh-space post-transform.
 *
 *  @param handle   Model handle (file cookie + object cookie).
 *  @param position Translation vector (3 floats).
 *  @param matrix   Rotation/scale matrix (9 floats, row-major).
 *  @return Result code.
 */
static int GrannyTransformModel_Impl(granny_model handle,
                                   const float position[3],
                                   const float matrix[9]) {
  granny::ResultContextPush("GrannyTransformModel");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyTransformModel@16");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(handle.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (position == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (matrix == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *model = FindModel(session, handle.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  float m[9];
  if (session->Pref0 == 1) {
    Transpose3x3(matrix, m);
  } else {
    std::memcpy(m, matrix, sizeof(m));
  }
  float inv[9];
  MatrixInverse(m, inv);
  for (uint32_t i = 0; i < model->SlotCount; ++i) {
    uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
    ComposeSlotTransform(slot, position, m, inv);
    // Keep the slot's local-copy in sync for world-transform computation.
    std::memcpy(slot + 0xAC, slot + 0x28, 16 * sizeof(float));
  }
  granny::ModelRecomputeHierarchy(model);
  if (model->RootSlotIndex < model->SlotCount && model->Slots != nullptr) {
    const uint8_t *root_slot = model->Slots + static_cast<size_t>(model->RootSlotIndex) * 300;
    std::memcpy(reinterpret_cast<uint8_t *>(model) + 0x1C, root_slot + 0x28, 16 * sizeof(float));
  }

  // Apply transform directly to model's meshes (vertices, normals, winding)
  if (model->Meshes != nullptr) {
    float inv_trans[9];
    Transpose3x3(inv, inv_trans);
    const float det = granny::MatrixDeterminant(m);
    const bool flip_winding = (det < 0.0f);

    for (uint32_t i = 0; i < model->MeshCount; ++i) {
      granny::ModelMeshEntry *mme = reinterpret_cast<granny::ModelMeshEntry *>(
          model->Meshes + static_cast<size_t>(i) * 0x30);
      if (mme == nullptr || mme->Owner == nullptr) continue;
      granny::MaterializedMesh *mesh = mme->Owner;
      // This rewrites Ch0/Ch1 in place, so any pending deform has to be
      // applied first or it would transform stale vertices and then be
      // overwritten by the deferred skin.
      granny::SkinBlendEnsureApplied(*mesh, *model);

      for (size_t v = 0; v < mesh->Ch0Count; ++v) {
        float x = mesh->Ch0[v * 3 + 0];
        float y = mesh->Ch0[v * 3 + 1];
        float z = mesh->Ch0[v * 3 + 2];
        mesh->Ch0[v * 3 + 0] = m[0] * x + m[1] * y + m[2] * z + position[0];
        mesh->Ch0[v * 3 + 1] = m[3] * x + m[4] * y + m[5] * z + position[1];
        mesh->Ch0[v * 3 + 2] = m[6] * x + m[7] * y + m[8] * z + position[2];
      }
      if (mme->Ch0Data != nullptr && mme->Ch0Data != reinterpret_cast<const uint8_t *>(mesh->Ch0.data())) {
        float *pos = const_cast<float *>(reinterpret_cast<const float *>(mme->Ch0Data));
        for (size_t v = 0; v < mme->Ch0Count; ++v) {
          float x = pos[v * 3 + 0];
          float y = pos[v * 3 + 1];
          float z = pos[v * 3 + 2];
          pos[v * 3 + 0] = m[0] * x + m[1] * y + m[2] * z + position[0];
          pos[v * 3 + 1] = m[3] * x + m[4] * y + m[5] * z + position[1];
          pos[v * 3 + 2] = m[6] * x + m[7] * y + m[8] * z + position[2];
        }
      }

      for (size_t p = 0; p + 2 < mesh->BindSourcePositions.size(); p += 3) {
        float bx = mesh->BindSourcePositions[p + 0];
        float by = mesh->BindSourcePositions[p + 1];
        float bz = mesh->BindSourcePositions[p + 2];
        mesh->BindSourcePositions[p + 0] = m[0] * bx + m[1] * by + m[2] * bz + position[0];
        mesh->BindSourcePositions[p + 1] = m[3] * bx + m[4] * by + m[5] * bz + position[1];
        mesh->BindSourcePositions[p + 2] = m[6] * bx + m[7] * by + m[8] * bz + position[2];
      }

      for (size_t p = 0; p + 2 < mesh->BindSourceNormals.size(); p += 3) {
        float nx = mesh->BindSourceNormals[p + 0];
        float ny = mesh->BindSourceNormals[p + 1];
        float nz = mesh->BindSourceNormals[p + 2];
        float tx = inv_trans[0] * nx + inv_trans[1] * ny + inv_trans[2] * nz;
        float ty = inv_trans[3] * nx + inv_trans[4] * ny + inv_trans[5] * nz;
        float tz = inv_trans[6] * nx + inv_trans[7] * ny + inv_trans[8] * nz;
        float len_sq = tx * tx + ty * ty + tz * tz;
        if (len_sq > 1e-12f) {
          float inv_len = 1.0f / std::sqrt(len_sq);
          mesh->BindSourceNormals[p + 0] = tx * inv_len;
          mesh->BindSourceNormals[p + 1] = ty * inv_len;
          mesh->BindSourceNormals[p + 2] = tz * inv_len;
        } else {
          mesh->BindSourceNormals[p + 0] = tx;
          mesh->BindSourceNormals[p + 1] = ty;
          mesh->BindSourceNormals[p + 2] = tz;
        }
      }

      for (size_t v = 0; v < mesh->Ch1Count; ++v) {
        float nx = mesh->Ch1[v * 3 + 0];
        float ny = mesh->Ch1[v * 3 + 1];
        float nz = mesh->Ch1[v * 3 + 2];
        float tx = inv_trans[0] * nx + inv_trans[1] * ny + inv_trans[2] * nz;
        float ty = inv_trans[3] * nx + inv_trans[4] * ny + inv_trans[5] * nz;
        float tz = inv_trans[6] * nx + inv_trans[7] * ny + inv_trans[8] * nz;
        float len_sq = tx * tx + ty * ty + tz * tz;
        if (len_sq > 1e-12f) {
          float inv_len = 1.0f / std::sqrt(len_sq);
          mesh->Ch1[v * 3 + 0] = tx * inv_len;
          mesh->Ch1[v * 3 + 1] = ty * inv_len;
          mesh->Ch1[v * 3 + 2] = tz * inv_len;
        } else {
          mesh->Ch1[v * 3 + 0] = tx;
          mesh->Ch1[v * 3 + 1] = ty;
          mesh->Ch1[v * 3 + 2] = tz;
        }
      }
      if (mme->Ch1Data != nullptr && mme->Ch1Data != reinterpret_cast<const uint8_t *>(mesh->Ch1.data())) {
        float *nrm = const_cast<float *>(reinterpret_cast<const float *>(mme->Ch1Data));
        for (size_t v = 0; v < mme->Ch1Count; ++v) {
          float nx = nrm[v * 3 + 0];
          float ny = nrm[v * 3 + 1];
          float nz = nrm[v * 3 + 2];
          float tx = inv_trans[0] * nx + inv_trans[1] * ny + inv_trans[2] * nz;
          float ty = inv_trans[3] * nx + inv_trans[4] * ny + inv_trans[5] * nz;
          float tz = inv_trans[6] * nx + inv_trans[7] * ny + inv_trans[8] * nz;
          float len_sq = tx * tx + ty * ty + tz * tz;
          if (len_sq > 1e-12f) {
            float inv_len = 1.0f / std::sqrt(len_sq);
            nrm[v * 3 + 0] = tx * inv_len;
            nrm[v * 3 + 1] = ty * inv_len;
            nrm[v * 3 + 2] = tz * inv_len;
          } else {
            nrm[v * 3 + 0] = tx;
            nrm[v * 3 + 1] = ty;
            nrm[v * 3 + 2] = tz;
          }
        }
      }

      // Transform mesh's BindBoneTransforms matching MeshApplyTransform (1001e160: 1001e2e5)
      for (uint32_t b = 0; b < mesh->BoneCount && b * 16 + 15 < mesh->BindBoneTransforms.size(); ++b) {
        float *btrans = &mesh->BindBoneTransforms[b * 16 + 4];
        float bx = btrans[0], by = btrans[1], bz = btrans[2];
        btrans[0] = m[0] * bx + m[1] * by + m[2] * bz;
        btrans[1] = m[3] * bx + m[4] * by + m[5] * bz;
        btrans[2] = m[6] * bx + m[7] * by + m[8] * bz;

        float inv_m[9];
        granny::Matrix3InverseF(m, inv_m);
        float *brot = &mesh->BindBoneTransforms[b * 16 + 7];
        float temp_rot[9];
        granny::Matrix3x3Multiply(m, brot, temp_rot);
        granny::Matrix3x3Multiply(temp_rot, inv_m, brot);
      }

      if (flip_winding) {
        for (size_t t = 0; t + 2 < mesh->Indices.size(); t += 3) {
          std::swap(mesh->Indices[t + 0], mesh->Indices[t + 1]);
        }
        for (auto &slot : mesh->PassSlots) {
          for (size_t t = 0; t + 2 < slot.TriIndices.size(); t += 3) {
            std::swap(slot.TriIndices[t + 0], slot.TriIndices[t + 1]);
          }
        }
      }
    }
  }


  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyTransformAnimation.
 *
 *  Composes the given position and matrix against every keyframe
 *  value across all split and interleaved tracks.
 *
 *  @param handle   Animation handle (file cookie + object cookie).
 *  @param position Translation vector (3 floats).
 *  @param matrix   Rotation/scale matrix (9 floats, row-major).
 *  @return Result code.
 */
static int GrannyTransformAnimation_Impl(granny_animation handle,
                                       const float position[3],
                                       const float matrix[9]) {
  granny::ResultContextPush("GrannyTransformAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyTransformAnimation@16");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(handle.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (position == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (matrix == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Animation *anim = FindAnimation(session, handle.ObjectCookie);
  if (anim == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  float m[9];
  if (session->Pref0 == 1) {
    Transpose3x3(matrix, m);
  } else {
    std::memcpy(m, matrix, sizeof(m));
  }
  const float *pos_in = position;
  float inv[9];
  MatrixInverse(m, inv);
  for (uint32_t i = 0; i < anim->TrackCount; ++i) {
    if (anim->Tracks != nullptr && anim->Tracks[i] != nullptr) {
      granny::SplitTrackTransform(anim->Tracks[i], pos_in, m, inv);
    }
  }
  for (uint32_t i = 0; i < anim->InterleavedTrackCount; ++i) {
    if (anim->InterleavedTracks != nullptr &&
        anim->InterleavedTracks[i] != nullptr) {
      granny::InterleavedTrackTransform(anim->InterleavedTracks[i], pos_in,
                                        m, inv);
    }
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyRecommendTransform.
 *
 *  Computes a recommended output position and orientation matrix from
 *  the given position, orientation, quaternion, and scale inputs.
 *
 *  @param file     File cookie identifying the session.
 *  @param position Source position (3 floats).
 *  @param orient   Source orientation matrix (9 floats).
 *  @param q        Target position (3 floats).
 *  @param scale    Source scale matrix (9 floats).
 *  @param out1     Receives the recommended position (3 floats).
 *  @param out2     Receives the recommended orientation matrix (9 floats).
 *  @return Result code.
 */
static int GrannyRecommendTransform_Impl(uint32_t file,
                                       const float *position,
                                       const float *orient,
                                       const float *q,
                                       const float *scale,
                                       float *out1, float *out2) {
  granny::ResultContextPush("GrannyRecommendTransform");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyRecommendTransform@28");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (position == nullptr || orient == nullptr || q == nullptr ||
      scale == nullptr || out1 == nullptr || out2 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  float m_orient[9];
  float m_scale[9];
  if (session->Pref0 == 1) {
    Transpose3x3(orient, m_orient);
    Transpose3x3(scale, m_scale);
  } else {
    std::memcpy(m_orient, orient, sizeof(m_orient));
    std::memcpy(m_scale, scale, sizeof(m_scale));
  }
  float inv[9];
  MatrixInverse(m_orient, inv);
  float prod[9];
  MatrixMultiply(m_scale, inv, prod);
  float v[3];
  MatrixVector(prod, position, v);
  out1[0] = q[0] - v[0];
  out1[1] = q[1] - v[1];
  out1[2] = q[2] - v[2];
  if (session->Pref1 == 0) {
    std::memcpy(out2, prod, 9 * sizeof(float));
  } else {
    Transpose3x3(prod, out2);
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

// SEH exception handling: The specification installs an MSVC __try/__except
// frame in each exported function to convert memory faults into GrannyUnknownError (1)
// rather than terminating the host process on invalid input pointers.
//
// Each body is compiled as a plain <Name>_Impl and the exported symbol is a
// thin guarded wrapper without C++ unwinding frames.

/** @brief Retrieves the tool coordinate system for a model.
 *
 * @param handle Model handle (file cookie + object cookie).
 * @param out1   Receives the tool position (3 floats).
 * @param out2   Receives the tool orientation matrix (9 floats).
 * @return GrannyOK on success, or an error code for invalid handles
 *         or null pointers.
 */
int __stdcall GrannyGetToolCoordinateSystemForModel(granny_model handle, float *out1, float *out2) {


  __try {
    return GrannyGetToolCoordinateSystemForModel_Impl(handle, out1, out2);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Retrieves the tool coordinate system for an animation.
 *
 * @param handle Animation handle (file cookie + object cookie).
 * @param out1   Receives the tool position (3 floats).
 * @param out2   Receives the tool orientation matrix (9 floats).
 * @return GrannyOK on success, or an error code for invalid handles
 *         or null pointers.
 */
int __stdcall GrannyGetToolCoordinateSystemForAnimation(granny_animation handle, float *out1, float *out2) {


  __try {
    return GrannyGetToolCoordinateSystemForAnimation_Impl(handle, out1, out2);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Applies a position and matrix transform to a model.
 *
 * Composes the transform against every bone slot's local transform
 * and accumulates the result for mesh-space derivation.
 *
 * @param handle   Model handle (file cookie + object cookie).
 * @param position Translation vector (3 floats).
 * @param matrix   Rotation/scale matrix (9 floats, row-major).
 * @return GrannyOK on success, or an error code for invalid handles
 *         or null pointers.
 */
int __stdcall GrannyTransformModel(granny_model handle, const float position[3], const float matrix[9]) {


  __try {
    return GrannyTransformModel_Impl(handle, position, matrix);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Applies a position and matrix transform to an animation.
 *
 * Composes the transform against every keyframe value across all
 * split and interleaved tracks.
 *
 * @param handle   Animation handle (file cookie + object cookie).
 * @param position Translation vector (3 floats).
 * @param matrix   Rotation/scale matrix (9 floats, row-major).
 * @return GrannyOK on success, or an error code for invalid handles
 *         or null pointers.
 */
int __stdcall GrannyTransformAnimation(granny_animation handle, const float position[3], const float matrix[9]) {


  __try {
    return GrannyTransformAnimation_Impl(handle, position, matrix);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Computes a recommended transform from orientation inputs.
 *
 * Derives an output position and orientation matrix from the given
 * position, orientation, quaternion, and scale parameters.
 *
 * @param file     File cookie identifying the session.
 * @param position Source position (3 floats).
 * @param orient   Source orientation matrix (9 floats).
 * @param q        Target position (3 floats).
 * @param scale    Source scale matrix (9 floats).
 * @param out1     Receives the recommended position (3 floats).
 * @param out2     Receives the recommended orientation matrix (9 floats).
 * @return GrannyOK on success, or an error code for invalid handles
 *         or null pointers.
 */
int __stdcall GrannyRecommendTransform(uint32_t file, const float *position, const float *orient, const float *q, const float *scale, float *out1, float *out2) {


  __try {
    return GrannyRecommendTransform_Impl(file, position, orient, q, scale, out1, out2);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
