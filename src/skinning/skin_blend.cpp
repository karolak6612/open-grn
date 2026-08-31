/**
 * @file skin_blend.cpp
 * @brief Linear blend skinning (LBS) position and normal calculation implementations.
 */
#include "skin_blend.h"
#include "logger.h"
#include "mesh_geometry.h"
#include "model.h"
#include "transform_math.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <emmintrin.h>

namespace granny {

namespace {
constexpr size_t kBoneRecordStride = 0x7C;     ///< Per-bone transform record stride.
constexpr size_t kMatrixOffset = 0x4C;          ///< Offset of rotation matrix within record.
constexpr size_t kTranslationOffset = 0x70;     ///< Offset of translation within record.

/**
 * @brief Returns the rotation matrix for a given bone.
 * @param bone_transforms Base of per-bone record array.
 * @param bone_index Index of the bone.
 * @return Pointer to the 3x3 rotation matrix (9 floats).
 */
const float *BoneMatrix(const uint8_t *bone_transforms, uint32_t bone_index) {
  return reinterpret_cast<const float *>(
      bone_transforms + static_cast<size_t>(bone_index) * kBoneRecordStride +
      kMatrixOffset);
}

/**
 * @brief Returns the translation vector for a given bone.
 * @param bone_transforms Base of per-bone record array.
 * @param bone_index Index of the bone.
 * @return Pointer to the 3-float translation vector.
 */
const float *BoneTranslation(const uint8_t *bone_transforms,
                             uint32_t bone_index) {
  return reinterpret_cast<const float *>(
      bone_transforms + static_cast<size_t>(bone_index) * kBoneRecordStride +
      kTranslationOffset);
}
} // namespace

/**
 * @brief Computes weighted vertex positions from multiple bone transforms.
 *
 * For each vertex, accumulates the weighted sum of bone-transformed positions
 * using the provided weight runs.
 *
 * @param bone_transforms Base of per-bone 0x7C-byte record array.
 * @param vertex_count Number of vertices to process.
 * @param src_pos Source vertex positions (3 floats per vertex).
 * @param weight_runs Parsed weight-run data for each vertex.
 * @param dst_pos Output vertex positions (3 floats per vertex).
 */
void SkinBlendComputePositions(const uint8_t *bone_transforms,
                               uint32_t vertex_count, const float *src_pos,
                               const uint32_t *weight_runs, float *dst_pos) {
  alignas(16) float tmp[4];
  for (uint32_t v = 0; v < vertex_count; ++v) {
    __m128 vx = _mm_set1_ps(src_pos[0]);
    __m128 vy = _mm_set1_ps(src_pos[1]);
    __m128 vz = _mm_set1_ps(src_pos[2]);
    src_pos += 3;

    uint32_t run_count = *weight_runs;
    ++weight_runs;

    __m128 accum = _mm_setzero_ps();
    for (uint32_t r = 0; r < run_count; ++r) {
      const uint32_t bone_index = weight_runs[0];
      float weight;
      std::memcpy(&weight, &weight_runs[1], sizeof(weight));
      weight_runs += 2;

      const float *m = BoneMatrix(bone_transforms, bone_index);
      const float *t = BoneTranslation(bone_transforms, bone_index);

      __m128 col0 = _mm_setr_ps(m[0], m[3], m[6], 0.0f);
      __m128 col1 = _mm_setr_ps(m[1], m[4], m[7], 0.0f);
      __m128 col2 = _mm_setr_ps(m[2], m[5], m[8], 0.0f);
      __m128 t_vec = _mm_setr_ps(t[0], t[1], t[2], 0.0f);
      __m128 w_vec = _mm_set1_ps(weight);

      __m128 pos_tr = _mm_add_ps(_mm_add_ps(_mm_mul_ps(vx, col0), _mm_mul_ps(vy, col1)),
                                 _mm_add_ps(_mm_mul_ps(vz, col2), t_vec));

      accum = _mm_add_ps(accum, _mm_mul_ps(pos_tr, w_vec));
    }

    _mm_store_ps(tmp, accum);
    dst_pos[0] = tmp[0];
    dst_pos[1] = tmp[1];
    dst_pos[2] = tmp[2];
    dst_pos += 3;
  }
}

/**
 * @brief Computes weighted vertex normals from multiple bone transforms.
 *
 * For each vertex, accumulates the weighted sum of bone-rotated normals
 * (translation excluded) using the provided weight runs.
 *
 * @param bone_transforms Base of per-bone 0x7C-byte record array.
 * @param vertex_count Number of vertices to process.
 * @param src_normal Source vertex normals (3 floats per vertex).
 * @param weight_runs Parsed weight-run data for each vertex.
 * @param dst_normal Output vertex normals (3 floats per vertex).
 */
void SkinBlendComputeNormals(const uint8_t *bone_transforms,
                             uint32_t vertex_count, const float *src_normal,
                             const uint32_t *weight_runs, float *dst_normal) {
  alignas(16) float tmp[4];
  for (uint32_t v = 0; v < vertex_count; ++v) {
    __m128 nx = _mm_set1_ps(src_normal[0]);
    __m128 ny = _mm_set1_ps(src_normal[1]);
    __m128 nz = _mm_set1_ps(src_normal[2]);
    src_normal += 3;

    uint32_t run_count = *weight_runs;
    ++weight_runs;

    __m128 accum = _mm_setzero_ps();
    for (uint32_t r = 0; r < run_count; ++r) {
      const uint32_t bone_index = weight_runs[0];
      float weight;
      std::memcpy(&weight, &weight_runs[1], sizeof(weight));
      weight_runs += 2;

      const float *m = BoneMatrix(bone_transforms, bone_index);

      __m128 col0 = _mm_setr_ps(m[0], m[3], m[6], 0.0f);
      __m128 col1 = _mm_setr_ps(m[1], m[4], m[7], 0.0f);
      __m128 col2 = _mm_setr_ps(m[2], m[5], m[8], 0.0f);
      __m128 w_vec = _mm_set1_ps(weight);

      __m128 norm_tr = _mm_add_ps(_mm_add_ps(_mm_mul_ps(nx, col0), _mm_mul_ps(ny, col1)),
                                  _mm_mul_ps(nz, col2));

      accum = _mm_add_ps(accum, _mm_mul_ps(norm_tr, w_vec));
    }

    _mm_store_ps(tmp, accum);
    dst_normal[0] = tmp[0];
    dst_normal[1] = tmp[1];
    dst_normal[2] = tmp[2];
    dst_normal += 3;
  }
}

/**
 * @brief Applies a single-bone rigid transform to vertex positions.
 *
 * Transforms each vertex by the specified bone's rotation and
 * translation. Suitable for rigid (single-influence) meshes.
 *
 * @param bone_transforms Base of per-bone 0x7C-byte record array.
 * @param bone_index Index of the bone to apply.
 * @param vertex_count Number of vertices to process.
 * @param src_pos Source vertex positions (3 floats per vertex).
 * @param dst_pos Output vertex positions (3 floats per vertex).
 */
void SkinBlendSingleBonePositions(const uint8_t *bone_transforms,
                                  uint32_t bone_index, uint32_t vertex_count,
                                  const float *src_pos, float *dst_pos) {
  const float *m = BoneMatrix(bone_transforms, bone_index);
  const float *t = BoneTranslation(bone_transforms, bone_index);

  __m128 col0 = _mm_setr_ps(m[0], m[3], m[6], 0.0f);
  __m128 col1 = _mm_setr_ps(m[1], m[4], m[7], 0.0f);
  __m128 col2 = _mm_setr_ps(m[2], m[5], m[8], 0.0f);
  __m128 t_vec = _mm_setr_ps(t[0], t[1], t[2], 0.0f);

  alignas(16) float tmp[4];
  for (uint32_t v = 0; v < vertex_count; ++v) {
    __m128 vx = _mm_set1_ps(src_pos[0]);
    __m128 vy = _mm_set1_ps(src_pos[1]);
    __m128 vz = _mm_set1_ps(src_pos[2]);
    src_pos += 3;

    __m128 res = _mm_add_ps(_mm_add_ps(_mm_mul_ps(vx, col0), _mm_mul_ps(vy, col1)),
                            _mm_add_ps(_mm_mul_ps(vz, col2), t_vec));

    _mm_store_ps(tmp, res);
    dst_pos[0] = tmp[0];
    dst_pos[1] = tmp[1];
    dst_pos[2] = tmp[2];
    dst_pos += 3;
  }
}

/**
 * @brief Applies a single-bone rotation to vertex normals.
 *
 * Transforms each normal by the specified bone's rotation matrix only
 * (no translation, since normals are directions).
 *
 * @param bone_transforms Base of per-bone 0x7C-byte record array.
 * @param bone_index Index of the bone to apply.
 * @param vertex_count Number of vertices to process.
 * @param src_normal Source vertex normals (3 floats per vertex).
 * @param dst_normal Output vertex normals (3 floats per vertex).
 */
void SkinBlendSingleBoneNormals(const uint8_t *bone_transforms,
                                uint32_t bone_index, uint32_t vertex_count,
                                const float *src_normal, float *dst_normal) {
  const float *m = BoneMatrix(bone_transforms, bone_index);

  __m128 col0 = _mm_setr_ps(m[0], m[3], m[6], 0.0f);
  __m128 col1 = _mm_setr_ps(m[1], m[4], m[7], 0.0f);
  __m128 col2 = _mm_setr_ps(m[2], m[5], m[8], 0.0f);

  alignas(16) float tmp[4];
  for (uint32_t v = 0; v < vertex_count; ++v) {
    __m128 nx = _mm_set1_ps(src_normal[0]);
    __m128 ny = _mm_set1_ps(src_normal[1]);
    __m128 nz = _mm_set1_ps(src_normal[2]);
    src_normal += 3;

    __m128 res = _mm_add_ps(_mm_add_ps(_mm_mul_ps(nx, col0), _mm_mul_ps(ny, col1)),
                            _mm_mul_ps(nz, col2));

    _mm_store_ps(tmp, res);
    dst_normal[0] = tmp[0];
    dst_normal[1] = tmp[1];
    dst_normal[2] = tmp[2];
    dst_normal += 3;
  }
}

void SkinBlendRefreshBoneTransforms(MaterializedMesh &mesh, const Model &model) {
  const Model *provider = &model;
  const std::vector<uint32_t> *wear_slots = nullptr;
  if (model.WearNext != nullptr &&
      model.WearNext != reinterpret_cast<const uint8_t *>(&model.WearNext)) {
    provider = reinterpret_cast<const Model *>(model.WearNext);
    // Worn: bones resolve against the WEARER's slots, so the indices must come
    // from the per-wear binding, not from the mesh's own (self-space) table.
    wear_slots = ModelWearBoneSlots(&model, &mesh);
  }
  for (uint32_t b = 0;
       b < mesh.BoneCount && b < mesh.BoneSlotIndices.size(); ++b) {
    if (mesh.BindBoneTransforms.size() < static_cast<size_t>(b + 1) * 16) {
      continue;
    }
    float current[16];
    const uint32_t slot_idx = (wear_slots != nullptr && b < wear_slots->size())
                                  ? (*wear_slots)[b]
                                  : mesh.BoneSlotIndices[b];
    ModelComputeBoneWorldTransform(provider, slot_idx, current);
    const float *bind_rot = mesh.BindBoneTransforms.data() + b * 16 + 7;
    const float *bind_trans = mesh.BindBoneTransforms.data() + b * 16 + 4;
    float bind_rot_inv[9];
    Matrix3InverseF(bind_rot, bind_rot_inv);
    const float *cur_rot = current + 7;
    const float *cur_trans = current + 4;
    float skin_rot[9];
    Matrix3x3Multiply(cur_rot, bind_rot_inv, skin_rot);
    float skin_trans[3] = {bind_trans[0], bind_trans[1], bind_trans[2]};
    Matrix3x3MultiplyVec3(skin_rot, skin_trans);
    skin_trans[0] = cur_trans[0] - skin_trans[0];
    skin_trans[1] = cur_trans[1] - skin_trans[1];
    skin_trans[2] = cur_trans[2] - skin_trans[2];
    uint8_t *record = mesh.CurrentBoneTransforms.data() + b * 0x7C;
    std::memcpy(record + 0x4C, skin_rot, 9 * sizeof(float));
    std::memcpy(record + 0x70, skin_trans, 3 * sizeof(float));
  }
}

/**
 * @brief Applies skin blending to update mesh positions and normals.
 *
 * Handles rigid single-bone (uniform transform) and per-vertex
 * multi-bone blending paths. Re-derives Ch0/Ch1 from the immutable
 * bind-pose snapshot using the current bone transforms.
 *
 * @param mesh The mesh whose vertex channels will be transformed.
 * @param model The model providing the current bone transforms.
 */
void SkinBlendComputeSkinnedChannels(const MaterializedMesh &mesh, const Model &model,
                                     std::vector<float> &out_pos, std::vector<float> &out_norm) {
  out_pos.clear();
  out_norm.clear();
  if (mesh.BoneCount == 0 || mesh.BoneSlotIndices.empty()) {
    out_pos = mesh.Ch0;
    out_norm = mesh.Ch1;
    return;
  }
  const bool is_worn = (model.WearNext != nullptr &&
      model.WearNext != reinterpret_cast<const uint8_t *>(&model.WearNext));
  const bool is_attached = (model.ParentModel != nullptr);
  const Model *skeleton_provider = is_worn
          ? reinterpret_cast<const Model *>(model.WearNext)
          : &model;
  const std::vector<uint32_t> *wear_slots =
      is_worn ? ModelWearBoneSlots(&model, &mesh) : nullptr;

  std::vector<uint8_t> current_bone_transforms(static_cast<size_t>(mesh.BoneCount) * 0x7C, 0);
  for (uint32_t b = 0;
       b < mesh.BoneCount && b < mesh.BoneSlotIndices.size(); ++b) {
    if (mesh.BindBoneTransforms.size() < static_cast<size_t>(b + 1) * 16) {
      continue;
    }
    float current[16];
    const uint32_t slot_idx = (wear_slots != nullptr && b < wear_slots->size())
                                  ? (*wear_slots)[b]
                                  : mesh.BoneSlotIndices[b];
    ModelComputeBoneWorldTransform(skeleton_provider, slot_idx, current);
    const float *bind_rot = mesh.BindBoneTransforms.data() + b * 16 + 7;
    const float *bind_trans = mesh.BindBoneTransforms.data() + b * 16 + 4;
    float bind_rot_inv[9];
    Matrix3InverseF(bind_rot, bind_rot_inv);
    const float *cur_rot = current + 7;
    const float *cur_trans = current + 4;
    float skin_rot[9];
    Matrix3x3Multiply(cur_rot, bind_rot_inv, skin_rot);
    float skin_trans[3] = {bind_trans[0], bind_trans[1], bind_trans[2]};
    Matrix3x3MultiplyVec3(skin_rot, skin_trans);
    skin_trans[0] = cur_trans[0] - skin_trans[0];
    skin_trans[1] = cur_trans[1] - skin_trans[1];
    skin_trans[2] = cur_trans[2] - skin_trans[2];
    uint8_t *record = current_bone_transforms.data() + b * 0x7C;
    std::memcpy(record + 0x4C, skin_rot, 9 * sizeof(float));
    std::memcpy(record + 0x70, skin_trans, 3 * sizeof(float));
  }

  const uint32_t n_pos = static_cast<uint32_t>(mesh.BindSourcePositions.size() / 3);
  const bool have_normals = !mesh.BindSourceNormals.empty();
  const uint32_t n_norm = have_normals ? static_cast<uint32_t>(mesh.BindSourceNormals.size() / 3) : n_pos;

  const bool rigid_mesh = (mesh.WeightVertexCount == 0);
  if (rigid_mesh) {
    if (mesh.Ch0Count > 0 && !mesh.BindSourcePositions.empty()) {
      out_pos.resize(static_cast<size_t>(mesh.Ch0Count) * 3);
      for (uint32_t i = 0; i < mesh.Ch0Count; ++i) {
        const uint32_t src = (i < mesh.VertexSource.size() && mesh.VertexSource[i] != 0xFFFFFFFFu)
                                 ? mesh.VertexSource[i]
                                 : (i < n_pos ? i : 0);
        if (src * 3 + 2 < mesh.BindSourcePositions.size()) {
          const float x = mesh.BindSourcePositions[src * 3 + 0];
          const float y = mesh.BindSourcePositions[src * 3 + 1];
          const float z = mesh.BindSourcePositions[src * 3 + 2];
          const float *m = BoneMatrix(current_bone_transforms.data(), 0);
          const float *t = BoneTranslation(current_bone_transforms.data(), 0);
          out_pos[i * 3 + 0] = x * m[0] + y * m[1] + z * m[2] + t[0];
          out_pos[i * 3 + 1] = x * m[3] + y * m[4] + z * m[5] + t[1];
          out_pos[i * 3 + 2] = x * m[6] + y * m[7] + z * m[8] + t[2];
        }
      }
    }
    if (mesh.Ch1Count > 0 && !mesh.BindSourceNormals.empty()) {
      out_norm.resize(static_cast<size_t>(mesh.Ch1Count) * 3);
      for (uint32_t i = 0; i < mesh.Ch1Count; ++i) {
        const uint32_t src = (i < mesh.NormalSource.size() && mesh.NormalSource[i] != 0xFFFFFFFFu)
                                 ? mesh.NormalSource[i]
                                 : (i < n_norm ? i : 0);
        if (src * 3 + 2 < mesh.BindSourceNormals.size()) {
          const float x = mesh.BindSourceNormals[src * 3 + 0];
          const float y = mesh.BindSourceNormals[src * 3 + 1];
          const float z = mesh.BindSourceNormals[src * 3 + 2];
          const float *m = BoneMatrix(current_bone_transforms.data(), 0);
          out_norm[i * 3 + 0] = x * m[0] + y * m[1] + z * m[2];
          out_norm[i * 3 + 1] = x * m[3] + y * m[4] + z * m[5];
          out_norm[i * 3 + 2] = x * m[6] + y * m[7] + z * m[8];
        }
      }
    }
    return;
  }

  // Per-vertex blending: skin in source-vertex space, gather into out_pos/out_norm.
  if (mesh.BindSourcePositions.empty() || mesh.WeightData.size() < 12) {
    return;
  }
  const uint8_t *weight_data = mesh.WeightData.data();
  const uint32_t weight_data_size = static_cast<uint32_t>(mesh.WeightData.size());
  const uint32_t *weight_runs =
      reinterpret_cast<const uint32_t *>(weight_data) + 3;
  // Weight run table describes the first WeightVertexCount source vertices (+0x4C).
  // Unweighted source vertices beyond WeightVertexCount remain zero-initialized.
  const uint32_t n = n_pos;
  const uint32_t weight_count =
      (mesh.WeightVertexCount < n) ? mesh.WeightVertexCount : n;
  if (n == 0 || weight_count == 0) {
    return;
  }

  // Validate run table bounds prior to skinning evaluation.

  const uint32_t dword_budget = weight_data_size / 4 - 3;
  uint32_t cursor = 0;
  bool valid = true;
  for (uint32_t v = 0; v < weight_count && valid; ++v) {
    if (cursor >= dword_budget) { valid = false; break; }
    const uint32_t run_count = weight_runs[cursor++];
    if (run_count > 32) { valid = false; break; }
    for (uint32_t r = 0; r < run_count; ++r) {
      if (cursor + 2 > dword_budget) { valid = false; break; }
      const uint32_t bone_index = weight_runs[cursor];
      const uint32_t max_transforms = static_cast<uint32_t>(current_bone_transforms.size() / 0x7Cu);
      if (bone_index >= max_transforms || bone_index >= mesh.BoneCount) { valid = false; break; }
      cursor += 2;
    }
  }
  if (!valid) {
    granny::LoggerWrite(
        "SKIN INVALID weight runs: weightVerts=%u dwordBudget=%u bones=%u "
        "ch0=%u - vertices left unskinned",
        weight_count, dword_budget, mesh.BoneCount, mesh.Ch0Count);
    return;
  }

  std::vector<float> skinned_pos(static_cast<size_t>(n) * 3, 0.0f);
  SkinBlendComputePositions(current_bone_transforms.data(), weight_count,
                            mesh.BindSourcePositions.data(), weight_runs,
                            skinned_pos.data());

  // Per-source-vertex run pointers, the equivalent of the mesh's +0x64 table.
  // Entries past weight_count stay null and skin to a zero normal, matching
  // the slots MeshMaterialize never assigns.
  std::vector<const uint32_t *> point_weight_run(n, nullptr);
  const uint32_t *w_ptr = weight_runs;
  for (uint32_t v = 0; v < weight_count; ++v) {
    point_weight_run[v] = w_ptr;
    const uint32_t run_count = *w_ptr;
    w_ptr += 1 + run_count * 2;
  }

  out_pos.resize(static_cast<size_t>(mesh.Ch0Count) * 3);
  if (have_normals) {
    out_norm.resize(static_cast<size_t>(mesh.Ch1Count) * 3, 0.0f);
  }
  for (uint32_t i = 0; i < mesh.Ch0Count && i < mesh.VertexSource.size();
       ++i) {
    const uint32_t src = mesh.VertexSource[i];
    // Unweighted source vertex (src >= weight_count): positions/normals remain zero.
    if (src >= weight_count) continue;
    std::memcpy(&out_pos[static_cast<size_t>(i) * 3],
                &skinned_pos[static_cast<size_t>(src) * 3], 12);
    if (have_normals && i < mesh.Ch1Count) {
      const uint32_t norm_src = (i < mesh.NormalSource.size() && mesh.NormalSource[i] != 0xFFFFFFFFu)
                                    ? mesh.NormalSource[i]
                                    : (i < n_norm ? i : 0);
      // Emitted slots not reached by polygons retain zeroed normals.
      const bool bind_zeroed =
          (i < mesh.BindZeroedNormal.size() && mesh.BindZeroedNormal[i] != 0);
      if (!bind_zeroed && norm_src * 3 + 2 < mesh.BindSourceNormals.size()) {
        const float nx = mesh.BindSourceNormals[norm_src * 3 + 0];
        const float ny = mesh.BindSourceNormals[norm_src * 3 + 1];
        const float nz = mesh.BindSourceNormals[norm_src * 3 + 2];
        const uint32_t *wrun = point_weight_run[src];
        if (wrun != nullptr) {
          const uint32_t run_count = *wrun;
          wrun++;
          float ax = 0.0f, ay = 0.0f, az = 0.0f;
          for (uint32_t r = 0; r < run_count; ++r) {
            const uint32_t bone_index = wrun[0];
            float weight;
            std::memcpy(&weight, &wrun[1], sizeof(weight));
            wrun += 2;
            const float *m = BoneMatrix(current_bone_transforms.data(), bone_index);
            ax += (nx * m[0] + ny * m[1] + nz * m[2]) * weight;
            ay += (nx * m[3] + ny * m[4] + nz * m[5]) * weight;
            az += (nx * m[6] + ny * m[7] + nz * m[8]) * weight;
          }
          out_norm[i * 3 + 0] = ax;
          out_norm[i * 3 + 1] = ay;
          out_norm[i * 3 + 2] = az;
        }
      }
    }
  }
}

void SkinBlendEnsureApplied(const MaterializedMesh &mesh, const Model &model) {
  if (!mesh.SkinDirty) return;
  MaterializedMesh &m = const_cast<MaterializedMesh &>(mesh);
  m.SkinDirty = false;
  SkinBlendApplyToMesh(m, model);
}

void SkinBlendApplyToMesh(MaterializedMesh &mesh, const Model &model) {
  std::vector<float> pos, norm;
  SkinBlendComputeSkinnedChannels(mesh, model, pos, norm);
  if (!pos.empty() && pos.size() == mesh.Ch0.size()) {
    std::memcpy(mesh.Ch0.data(), pos.data(), pos.size() * sizeof(float));
  }
  if (!norm.empty() && norm.size() == mesh.Ch1.size()) {
    std::memcpy(mesh.Ch1.data(), norm.data(), norm.size() * sizeof(float));
  }
}

} // namespace granny
