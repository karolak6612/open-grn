/**
 * @file mesh_geometry.h
 * @brief Old-format mesh geometry types and operations.
 *
 * Defines structures and functions for parsing, materializing, and
 * managing old-format mesh data including vertex data, weights,
 * polygons, and rendering pass slots.
 */
#ifndef GRANNY_RUNTIME_MESH_GEOMETRY_H
#define GRANNY_RUNTIME_MESH_GEOMETRY_H

#include <cstdint>
#include <string>
#include <vector>

#include "model.h"
#include "old_parse.h"

#include "old_mesh_parser.h"

namespace granny {

/** Forward declaration for render pass data. */
struct OldRenderPass;

/** Forward declaration for materialized mesh. */
struct MaterializedMesh;

/**
 * @brief Model mesh entry with channel data pointers.
 *
 * Contains rendering pass count, owner reference, and channel
 * data pointers for positions, normals, and texture coordinates.
 */
/** Per-wear bone binding for one mesh of a worn model.
 *
 *  The wearer's slot index for each of the mesh's bones. Rebuilt from scratch
 *  on every ModelWear and dropped on ModelStopWearing, so the mesh's OWN
 *  BoneSlotIndices - which are load-time data - are never modified and need no
 *  restore. This mirrors the standard: ModelWearSequence  calls
 *  MeshWearBindingRebuild , which operator_delete's and
 *  reallocates the index array at mesh-entry +0x10 and reads the mesh's own
 *  bone records for their NAMES ONLY.
 *
 *  Writing the wearer's indices back over the mesh's own bindings instead
 *  corrupts the item permanently: once unworn it is rendered against its own
 *  (much smaller) slot array using wearer indices, which collapses the
 *  geometry until the model is reloaded.
 */
struct MeshWearBinding {
  const void *Wearer;                  ///< Model supplying the skeleton.
  std::vector<uint32_t> BoneSlotIndices; ///< Bone -> wearer slot index.
};

struct ModelMeshEntry {
  uint32_t PassCount;         // +0x00: the matching render-pass count
  MaterializedMesh *Owner;    // +0x04: the materialized mesh (pass slots)
  // Pad08[0] = 1 marks entries whose channel data is owned (deep-copied
  // by ModelCopy, freed by ModelRelease); 0 = borrowed from MaterializedMesh.
  uint8_t Pad08[0x14 - 0x08];
  // +0x14: Wear binding pointer (nullptr when model is not worn).
  // Wear binding storage block.
  MeshWearBinding *WearBinding;
  uint32_t Ch0Count;  // +0x18 (positions)
  const uint8_t *Ch0Data; // +0x1C
  uint32_t Ch1Count;  // +0x20 (normals)
  const uint8_t *Ch1Data; // +0x24
  uint32_t Ch2Count;  // +0x28 (texpoints)
  const uint8_t *Ch2Data; // +0x2C
};

static_assert(sizeof(ModelMeshEntry) == 0x30,
              "the model mesh entry is 0x30 bytes");

/**
 * @brief Materialized mesh with channel data and render pass slots.
 *
 * Contains the four channel vectors (positions, normals, texture coordinates),
 * triangle indices, and per-render-pass slot data for rendering.
 */
struct MaterializedMesh {
  /**
   * @brief Set when the driving model advanced and the skinned channels are stale.
   *
   * Enables lazy skinning: deferred until first read of Ch0/Ch1 on rendered meshes.
   */
  bool SkinDirty = false;
  uint32_t Ch0Count;            // +0x18 (positions)
  std::vector<float> Ch0;       // +0x1C
  uint32_t Ch1Count;            // +0x20 (normals)
  std::vector<float> Ch1;       // +0x24
  uint32_t Ch2Count;            // +0x28
  std::vector<float> Ch2;       // +0x2C
  uint32_t Ch3Count;            // +0x30
  std::vector<float> Ch3;       // +0x34
  uint32_t IndexCount;          // +0x38 (source polygon count * 3)
  std::vector<uint16_t> Indices;// +0x3C
  uint32_t PassSlotCount;       // +0x40
  uint32_t PassSlotCapacity;    // +0x44

  /**
   * @brief Per-render-pass slot containing triangle indices and material info.
   */
  struct PassSlot {
    uint32_t IndexCount = 0;   ///< Number of triangle indices in this slot
    uint32_t IndexPtr = 0;     ///< Pointer to triangle index data
    uint32_t MaterialId = 0;   ///< Material identifier
    uint32_t TextureKey = UINT32_MAX; ///< Texture key for lookup
    std::vector<uint16_t> TriIndices; ///< Per-pass triangle index buffer
  };
  std::vector<PassSlot> PassSlots; // +0x48
  uint16_t PopRefcount;      // +0x08-low (the pop-refcount shorts)
  uint32_t BoneCount;         // +0x0C: the binding's 0x0C09 bone-ref count
  uint32_t WeightVertexCount; // +0x4C: the mesh's 0702 weight-vertex count
  std::vector<uint32_t> BoneSlotIndices;
  std::vector<std::string> BoneNames;
  std::vector<float> BindBoneTransforms;    // BoneCount * 16 floats
  std::vector<uint8_t> CurrentBoneTransforms; // BoneCount * 0x7C bytes
  std::vector<uint32_t> VertexSource;       // Ch0Count entries, maps deduped vertex -> source vertex index
  std::vector<uint32_t> NormalSource;       // Ch1Count entries, maps deduped normal -> source normal index
  std::vector<float> BindSourcePositions;  // Immutable source vertex positions (3 floats per vertex)
  std::vector<float> BindSourceNormals;    // Immutable source vertex normals (3 floats per vertex)
  std::vector<uint8_t> WeightData;         // Raw vertex skin weight runs
  // One byte per emitted vertex: 1 when no polygon reached that vertex slot,
  // indicating its normal should remain zeroed.
  std::vector<uint8_t> BindZeroedNormal;
  /// Per-render-pass bone index array.
  std::vector<uint32_t> PassBoneIndices;
};

/**
 * @brief Doubly-linked list node for mesh queue operations.
 */
struct MeshQueueNode {
  uint32_t Next;           // +0x00
  uint32_t Prev;           // +0x04
  MaterializedMesh *Mesh;  // +0x08
};

/**
 * @brief Session mesh queue managing new and retained meshes.
 *
 * Maintains doubly-linked lists for new meshes awaiting consumption
 * and retained meshes that have been processed.
 */
struct MeshQueue {
  uint32_t NewNext;   // +0x00: the first node (0 = empty)
  uint32_t NewPrev;   // +0x04: the last node
  uint32_t NewMesh;   // +0x08: reserved (0)
  uint32_t NewCount;  // +0x0C Item count in queue.
  uint32_t List2Head; // +0x10 (retained removed-by-count nodes)
  uint32_t List2Prev; // +0x14
  uint32_t List2Mesh; // +0x18
  uint32_t List2Count;// +0x1C
  uint32_t List3Head; // +0x20
  uint32_t List3Prev; // +0x24
  uint32_t List3Mesh; // +0x28
  uint32_t List3Count;// +0x2C
};

/**
 * @brief Parses the mesh container's entries into a vector.
 *
 * Reads mesh entries from the stream and appends them to the meshes vector,
 * including a sentinel entry at index 0.
 *
 * @param stream The input stream containing mesh container data.
 * @param meshes Vector to receive the parsed mesh entries.
 * @param sentinel_count Output parameter receiving the total entry count.
 */
void ParseMeshContainer(OldStream &stream, std::vector<OldMeshEntry> &meshes,
                        uint32_t &sentinel_count);

/**
 * @brief Materializes a mesh for a form render binding.
 *
 * Builds the channel object and appends the entry to the model's mesh vector.
 * Pushes the materialized mesh into the session mesh queue.
 *
 * @param queue The session mesh queue to receive the materialized mesh.
 * @param model The model owning this mesh.
 * @param mesh The source mesh entry to materialize.
 * @param passes Render passes for the model.
 * @param binding_index Index selecting the matching render pass(es).
 * @param bone_count Number of bone references for this binding.
 * @param bone_slot_indices Per-bone Model::Slots indices; may be empty.
 * @return Pointer to the materialized mesh, or nullptr on failure.
 */
MaterializedMesh *MaterializeMesh(MeshQueue &queue, Model *model,
                                  const OldMeshEntry &mesh,
                                  const std::vector<OldRenderPass> &passes,
                                  uint32_t binding_index, uint32_t bone_count,
                                  const std::vector<uint32_t> &bone_slot_indices,
                                  const std::vector<std::string> &bone_names = {});

/**
 * @brief Refreshes bone transforms from the model's current pose.
 *
 * Computes skin rotation and translation for each referenced bone
 * and writes the result into the mesh's CurrentBoneTransforms buffer.
 *
 * @param mesh The materialized mesh whose bone transforms to refresh.
 * @param model The model providing the current pose.
 */
void SkinBlendRefreshBoneTransforms(MaterializedMesh &mesh,
                                    const Model &model);

/**
 * @brief Applies skin blending to update mesh channel data.
 *
 * Re-derives positions and normals from the immutable bind-pose snapshot
 * using the model's current bone transforms. Handles both rigid single-bone
 * and per-vertex multi-bone blending paths.
 *
 * @param mesh The materialized mesh to update.
 * @param model The model providing the current bone transforms.
 */
void SkinBlendApplyToMesh(MaterializedMesh &mesh, const Model &model);

/**
 * @brief Computes skinned positions and normals into caller-provided vectors
 * without mutating the shared MaterializedMesh base geometry.
 */
void SkinBlendComputeSkinnedChannels(const MaterializedMesh &mesh, const Model &model,
                                     std::vector<float> &out_pos, std::vector<float> &out_norm);

/**
 * @brief Fills the mesh state buffer for the lock-new-mesh export.
 *
 * Populates channel descriptors and triangle block data into the
 * caller-provided state buffer.
 *
 * @param mesh The materialized mesh source.
 * @param consumed Index of the pass slot to use for the triangle block.
 * @param flags Bitmask of channel present flags (bits 1/4/8/0x10/0x20).
 * @param state Output buffer to receive the state data (0xCC bytes).
 */
void FillMeshState(const MaterializedMesh &mesh, uint32_t consumed,
                   uint32_t flags, uint8_t *state);

/**
 * @brief Pushes a mesh onto the session mesh queue's new list.
 *
 * @param queue The mesh queue to modify.
 * @param mesh The materialized mesh to enqueue.
 */
void MeshQueuePush(MeshQueue &queue, MaterializedMesh *mesh);

/**
 * @brief Returns the first mesh from the queue's new list.
 *
 * Does not remove the node; increments the mesh's pop refcount.
 *
 * @param queue The mesh queue to query.
 * @return Pointer to the head mesh, or nullptr if empty.
 */
MaterializedMesh *MeshQueuePop(MeshQueue &queue);

/**
 * @brief Returns the current count of meshes in the new list.
 *
 * @param queue The mesh queue to query.
 * @return Number of meshes in the new list.
 */
uint32_t MeshQueueCount(MeshQueue &queue);

/**
 * @brief Walks the new list, counting qualifying meshes.
 *
 * Non-countable meshes (weighted, multi-bone, or no pass slots) are
 * moved to the retained list. Returns the sum of pass-slot counts
 * for countable meshes.
 *
 * @param queue The mesh queue to walk.
 * @return Total pass-slot count of qualifying meshes.
 */
uint32_t MeshQueueCountWalk(MeshQueue &queue);

/**
 * @brief Moves a specific mesh from the new list to the retained list.
 *
 * @param queue The mesh queue containing the mesh.
 * @param mesh The materialized mesh to move.
 */
void MeshQueueMoveMeshToRetained(MeshQueue &queue, MaterializedMesh *mesh);

/**
 * @brief Ray-triangle intersection test (Moller-Trumbore algorithm).
 *
 * @param origin Ray origin point.
 * @param direction Ray direction vector.
 * @param v0 First triangle vertex.
 * @param v1 Second triangle vertex.
 * @param v2 Third triangle vertex.
 * @param t Output ray parameter at intersection.
 * @param u Output barycentric coordinate u.
 * @param v Output barycentric coordinate v.
 * @return True if the ray intersects the triangle.
 */
bool RayTriangleIntersect(const float origin[3], const float direction[3],
                          const float v0[3], const float v1[3], const float v2[3],
                          float *t, float *u, float *v);

/**
 * @brief Single intersection result from ray-mesh testing.
 */
struct RayIntersection {
  float Position[3];    ///< Intersection point in world space
  float Normal[3];      ///< Face normal at the intersection point
  float Distance;       ///< Ray parameter t at intersection
  uint32_t MeshIndex;   ///< Index of the mesh that was hit
  uint32_t TriangleIndex; ///< Index of the triangle that was hit
};

/**
 * @brief Holds results from a ray-sequence intersection test.
 *
 * Accumulates intersection results and tracks the next result
 * to return via iteration.
 */
struct RayIntersectionLock {
  std::vector<RayIntersection> Results; ///< Accumulated intersection results
  uint32_t NextIndex;   ///< Next result index to return
};

/**
 * @brief Performs ray-mesh intersection testing against all model meshes.
 *
 * Computes skin-blended positions when weight data is available.
 *
 * @param model The model to test against.
 * @param origin Ray origin point.
 * @param direction Ray direction vector.
 * @param lock Lock structure to receive intersection results.
 */
void RayIntersectModel(const Model *model, const float origin[3],
                       const float direction[3], RayIntersectionLock &lock);

} // namespace granny

/**
 * @brief Retrieves weight data for a materialized mesh.
 *
 * @param mesh Pointer to the materialized mesh.
 * @return Pointer to the weight data, or nullptr if not found.
 */
const uint8_t *GetMeshWeightData(const void *mesh);

#endif /* GRANNY_RUNTIME_MESH_GEOMETRY_H */
