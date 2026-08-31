/**
 * @file skin_blend.h
 * @brief Linear blend skinning (LBS) for mesh vertex positions and normals.
 */
#ifndef GRANNY_SKINNING_SKIN_BLEND_H
#define GRANNY_SKINNING_SKIN_BLEND_H

#include <cstdint>
#include <vector>

namespace granny {

struct MaterializedMesh;
struct Model;

/**
 * @brief Computes multi-bone weighted skinned vertex positions.
 * @param bone_transforms Array of 48-byte bone matrices.
 * @param vertex_count    Number of vertices to skin.
 * @param src_pos         Source bind-pose position stream [vertex_count * 3].
 * @param weight_runs     Packed bone weight and index runs.
 * @param dst_pos         Destination skinned position stream [vertex_count * 3].
 */
void SkinBlendComputePositions(const uint8_t *bone_transforms,
                               uint32_t vertex_count, const float *src_pos,
                               const uint32_t *weight_runs, float *dst_pos);

/**
 * @brief Computes multi-bone weighted skinned vertex normals.
 * @param bone_transforms Array of 48-byte bone matrices.
 * @param vertex_count    Number of vertices to skin.
 * @param src_normal      Source bind-pose normal stream [vertex_count * 3].
 * @param weight_runs     Packed bone weight and index runs.
 * @param dst_normal      Destination skinned normal stream [vertex_count * 3].
 */
void SkinBlendComputeNormals(const uint8_t *bone_transforms,
                             uint32_t vertex_count, const float *src_normal,
                             const uint32_t *weight_runs, float *dst_normal);

/**
 * @brief Computes rigid single-bone transformed vertex positions (unweighted mesh).
 * @param bone_transforms Array of 48-byte bone matrices.
 * @param bone_index      Index of the rigid bone.
 * @param vertex_count    Number of vertices.
 * @param src_pos         Source position stream [vertex_count * 3].
 * @param dst_pos         Destination position stream [vertex_count * 3].
 */
void SkinBlendSingleBonePositions(const uint8_t *bone_transforms,
                                  uint32_t bone_index, uint32_t vertex_count,
                                  const float *src_pos, float *dst_pos);

/**
 * @brief Computes rigid single-bone transformed vertex normals (unweighted mesh).
 * @param bone_transforms Array of 48-byte bone matrices.
 * @param bone_index      Index of the rigid bone.
 * @param vertex_count    Number of vertices.
 * @param src_normal      Source normal stream [vertex_count * 3].
 * @param dst_normal      Destination normal stream [vertex_count * 3].
 */
void SkinBlendSingleBoneNormals(const uint8_t *bone_transforms,
                                uint32_t bone_index, uint32_t vertex_count,
                                const float *src_normal, float *dst_normal);

/**
 * @brief Refreshes composite skinning matrices from model current pose and bind pose.
 * @param mesh  Target materialized mesh.
 * @param model Source skeleton model.
 */
void SkinBlendRefreshBoneTransforms(MaterializedMesh &mesh, const Model &model);

/**
 * @brief Computes skinned vertex positions and normals into separate output vectors.
 * @param mesh     Source mesh geometry.
 * @param model    Source model skeleton.
 * @param out_pos  Output skinned positions.
 * @param out_norm Output skinned normals.
 */
void SkinBlendComputeSkinnedChannels(const MaterializedMesh &mesh, const Model &model,
                                     std::vector<float> &out_pos, std::vector<float> &out_norm);

/**
 * @brief Evaluates skinning and updates mesh vertex channel buffers directly.
 * @param mesh  Target mesh.
 * @param model Source model skeleton.
 */
void SkinBlendApplyToMesh(MaterializedMesh &mesh, const Model &model);

/**
 * @brief Skins @p mesh only if marked dirty, then clears the dirty flag.
 *
 * Call this immediately before reading vertex channels on any path that hands
 * them to the consumer. Cheap when clean (single bool test).
 *
 * @param mesh  Target mesh.
 * @param model Source model skeleton.
 */
void SkinBlendEnsureApplied(const MaterializedMesh &mesh, const Model &model);

} // namespace granny

#endif // GRANNY_SKINNING_SKIN_BLEND_H
