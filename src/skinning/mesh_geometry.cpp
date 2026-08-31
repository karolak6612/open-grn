/**
 * @file mesh_geometry.cpp
 * @brief Old-format mesh geometry implementation.
 *
 * Provides parsing, materialization, and state fill for old-format
 * mesh data. Includes vertex deduplication, weight-data storage,
 * skin-blend pipeline integration, and mesh queue management.
 */
#include "mesh_geometry.h"
#include "logger.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "old_model.h"
#include "old_parse.h"
#include "skin_blend.h"
#include "transform_math.h"

namespace granny {

namespace {

constexpr uint32_t kMapEnd = 0xFFFFFFFEu;
constexpr uint32_t kMapReal = 0xFFFFFFFFu;

} // namespace

/**
 * @brief Returns the last node in the new list.
 * @param queue The mesh queue.
 * @return Pointer to the tail node, or nullptr if empty.
 */
static MeshQueueNode *MeshQueueLast(MeshQueue &queue) {
  return reinterpret_cast<MeshQueueNode *>(queue.NewPrev);
}

/**
 * @brief Moves a node from the new list to the retained list.
 *
 * Unlinks the node from the new list and appends it to the retained list,
 * preserving the mesh until the session destructor.
 *
 * @param queue The mesh queue to modify.
 * @param node The node to move.
 */
static void MeshQueueMoveToRetained(MeshQueue &queue, MeshQueueNode *node) {
  MeshQueueNode *prev = reinterpret_cast<MeshQueueNode *>(node->Prev);
  MeshQueueNode *next = reinterpret_cast<MeshQueueNode *>(node->Next);
  if (prev != nullptr) {
    prev->Next = node->Next;
  } else {
    queue.NewNext = node->Next;
  }
  if (next != nullptr) {
    next->Prev = node->Prev;
  } else {
    queue.NewPrev = node->Prev;
  }
  if (queue.NewCount > 0) {
    queue.NewCount--;
  }
  node->Next = 0;
  node->Prev = queue.List2Prev;
  MeshQueueNode *retained_tail =
      reinterpret_cast<MeshQueueNode *>(queue.List2Prev);
  if (retained_tail != nullptr) {
    retained_tail->Next = reinterpret_cast<uint32_t>(node);
  } else {
    queue.List2Head = reinterpret_cast<uint32_t>(node);
  }
  queue.List2Prev = reinterpret_cast<uint32_t>(node);
  queue.List2Count++;
}

/**
 * @brief Pushes a mesh onto the new list of the queue.
 *
 * @param queue The mesh queue to modify.
 * @param mesh The materialized mesh to enqueue.
 */
void MeshQueuePush(MeshQueue &queue, MaterializedMesh *mesh) {
  MeshQueueNode *node = new (std::nothrow) MeshQueueNode();
  if (node == nullptr) {
    return;
  }
  node->Mesh = mesh;
  node->Next = 0;
  node->Prev = queue.NewPrev;
  MeshQueueNode *tail = MeshQueueLast(queue);
  if (tail != nullptr) {
    tail->Next = reinterpret_cast<uint32_t>(node);
  } else {
    queue.NewNext = reinterpret_cast<uint32_t>(node);
  }
  queue.NewPrev = reinterpret_cast<uint32_t>(node);
  queue.NewCount++;
}

/**
 * @brief Returns the head mesh without removing it from the queue.
 *
 * Increments the mesh's pop refcount on success.
 *
 * @param queue The mesh queue to query.
 * @return Pointer to the head mesh, or nullptr if empty.
 */
MaterializedMesh *MeshQueuePop(MeshQueue &queue) {
  MeshQueueNode *head = reinterpret_cast<MeshQueueNode *>(queue.NewNext);
  if (head == nullptr) {
    return nullptr;
  }
  if (head->Mesh != nullptr) {
    head->Mesh->PopRefcount++;
  }
  return head->Mesh;
}

/**
 * @brief Returns the count of meshes in the new list.
 * @param queue The mesh queue.
 * @return Number of meshes in the new list.
 */
uint32_t MeshQueueCount(MeshQueue &queue) {
  return queue.NewCount;
}

/**
 * @brief Walks the new list, counting qualifying meshes.
 *
 * Non-countable meshes (no pass slots, weighted, or multi-bone) are
 * moved to the retained list. Returns the sum of pass-slot counts
 * for countable meshes.
 *
 * @param queue The mesh queue to walk.
 * @return Total pass-slot count of qualifying meshes.
 */
uint32_t MeshQueueCountWalk(MeshQueue &queue) {
  uint32_t out = 0;
  MeshQueueNode *node = reinterpret_cast<MeshQueueNode *>(queue.NewNext);
  while (node != nullptr) {
    MeshQueueNode *next = reinterpret_cast<MeshQueueNode *>(node->Next);
    MaterializedMesh *mesh = node->Mesh;
    if (mesh != nullptr && mesh->PassSlotCount != 0 &&
        mesh->WeightVertexCount == 0 && mesh->BoneCount < 2) {
      out += mesh->PassSlotCount;
    } else {
      MeshQueueMoveToRetained(queue, node);
    }
    node = next;
  }
  return out;
}

/**
 * @brief Moves a specific mesh from the new list to the retained list.
 *
 * @param queue The mesh queue containing the mesh.
 * @param mesh The materialized mesh to move.
 */
void MeshQueueMoveMeshToRetained(MeshQueue &queue, MaterializedMesh *mesh) {
  MeshQueueNode *node = reinterpret_cast<MeshQueueNode *>(queue.NewNext);
  while (node != nullptr && node->Mesh != mesh) {
    node = reinterpret_cast<MeshQueueNode *>(node->Next);
  }
  if (node != nullptr) {
    MeshQueueMoveToRetained(queue, node);
  }
}

// ---------------------------------------------------------------------------
// Mesh materialization
// ---------------------------------------------------------------------------

/**
 * @brief Deduplicates and writes vertex data into the mesh channels.
 *
 * Walks the vertex map chain for deduplication. Returns the materialized
 * slot index for the given source vertex.
 *
 * @param mesh The materialized mesh to write into.
 * @param map Vertex deduplication map (0xFFFFFFFE/0xFFFFFFFF sentinels).
 * @param vertex_count Running allocation count (modified on new slot).
 * @param source_index Source vertex index to emit.
 * @param position Position vector (3 floats).
 * @param normal Normal vector (3 floats).
 * @param chan3 Texture coordinate vector (3 floats).
 * @param chan4 Format/color vector (3 floats).
 * @return Materialized slot index.
 */
static uint32_t EmitVertex(MaterializedMesh &mesh, std::vector<uint32_t> &map,
                           uint32_t &vertex_count, uint32_t source_index,
                           uint32_t normal_index,
                           const float position[3], const float normal[3],
                           const float chan3[3], const float chan4[3]) {
  uint32_t slot = source_index;
  while (true) {
    if (slot * 3 + 2 < mesh.Ch0.size() &&
        VectorEqual3(&mesh.Ch0[slot * 3], position) &&
        VectorEqual3(&mesh.Ch1[slot * 3], normal) &&
        VectorEqual3(&mesh.Ch2[slot * 3], chan3) &&
        VectorEqual3(&mesh.Ch3[slot * 3], chan4)) {
      if (slot < mesh.NormalSource.size() && mesh.NormalSource[slot] == 0xFFFFFFFFu) {
        mesh.NormalSource[slot] = normal_index;
      }
      // Record slot ownership in VertexSource when polygon resolves to this slot.
      if (slot < mesh.VertexSource.size() && mesh.VertexSource[slot] == 0xFFFFFFFFu) {
        mesh.VertexSource[slot] = source_index;
      }
      return slot;
    }
    if (slot >= map.size()) {
      break;
    }
    const uint32_t next = map[slot];
    if (next >= kMapEnd) {
      if (next == kMapReal) {
        if (vertex_count >= map.size()) {
          break;
        }
        const uint32_t fresh = vertex_count++;
        map[slot] = fresh;
        map[fresh] = kMapReal;
        if (fresh >= mesh.VertexSource.size()) {
          mesh.VertexSource.resize(fresh + 1, 0xFFFFFFFFu);
        }
        if (fresh >= mesh.NormalSource.size()) {
          mesh.NormalSource.resize(fresh + 1, 0xFFFFFFFFu);
        }
        mesh.VertexSource[fresh] = source_index;
        mesh.NormalSource[fresh] = normal_index;
        slot = fresh;
      } else {
        map[slot] = kMapReal;
        if (slot >= mesh.VertexSource.size()) {
          mesh.VertexSource.resize(slot + 1, 0xFFFFFFFFu);
        }
        if (slot >= mesh.NormalSource.size()) {
          mesh.NormalSource.resize(slot + 1, 0xFFFFFFFFu);
        }
        mesh.VertexSource[slot] = source_index;
        mesh.NormalSource[slot] = normal_index;
      }
      break;
    }
    slot = next;
  }
  if (slot >= mesh.NormalSource.size()) {
    mesh.NormalSource.resize(slot + 1, 0xFFFFFFFFu);
  }
  mesh.NormalSource[slot] = normal_index;
  const uint32_t at = slot * 3;
  if (at + 2 >= mesh.Ch0.size()) {
    return slot;
  }
  std::memcpy(&mesh.Ch0[at], position, 12);
  std::memcpy(&mesh.Ch1[at], normal, 12);
  std::memcpy(&mesh.Ch2[at], chan3, 12);
  std::memcpy(&mesh.Ch3[at], chan4, 12);
  return slot;
}

/**
 * @brief Materializes a mesh for a form render binding.
 *
 * Builds channel data, performs vertex deduplication, populates pass slots,
 * applies the model transform, and enqueues the result.
 *
 * @param queue The session mesh queue.
 * @param model The model owning this mesh.
 * @param entry The source mesh entry to materialize.
 * @param passes Render passes for the model.
 * @param binding_index Index selecting the matching pass(es).
 * @param bone_count Number of bone references.
 * @param bone_slot_indices Per-bone Model::Slots indices.
 * @return Pointer to the materialized mesh, or nullptr on failure.
 */
MaterializedMesh *MaterializeMesh(MeshQueue &queue, Model *model,
                                  const OldMeshEntry &entry,
                                  const std::vector<OldRenderPass> &passes,
                                  uint32_t binding_index, uint32_t bone_count,
                                  const std::vector<uint32_t> &bone_slot_indices,
                                  const std::vector<std::string> &bone_names) {
  const uint32_t child_idx = (binding_index < entry.Children.size()) ? binding_index : 0;
  const OldMeshChild &child = entry.Children[child_idx];
  granny::LoggerWrite(
      "MESH ENTER binding=%u child=%u points=%u normals=%u polys=%u "
      "boneCount=%u boneSlots=%zu weightVerts=%u weightDwords=%u",
      binding_index, child_idx, child.PointCount, child.NormalCount,
      entry.PolyCount, bone_count, bone_slot_indices.size(),
      entry.WeightVertexCount, entry.WeightDataCount);
  if (child.Points == nullptr) {
    granny::LoggerWrite("MESH ABORT no points");
    return nullptr;
  }
  MaterializedMesh *mesh = new (std::nothrow) MaterializedMesh();
  if (mesh == nullptr) {
    return nullptr;
  }
  mesh->BoneCount = bone_count;
  mesh->WeightVertexCount = entry.WeightVertexCount;
  mesh->BoneNames = bone_names;
  if (entry.WeightData != nullptr && entry.WeightDataCount > 0) {
    mesh->WeightData.assign(entry.WeightData,
                            entry.WeightData + static_cast<size_t>(entry.WeightDataCount) * 4);
  }
  // Capture bind-pose bone transforms for skin-blend pipeline.
  mesh->BoneSlotIndices = bone_slot_indices;
  mesh->BindBoneTransforms.assign(static_cast<size_t>(bone_count) * 16, 0.0f);
  mesh->CurrentBoneTransforms.assign(static_cast<size_t>(bone_count) * 0x7C, 0);
  for (uint32_t b = 0; b < bone_count && b < bone_slot_indices.size(); ++b) {
    ModelComputeBoneWorldTransform(model, bone_slot_indices[b],
                                   &mesh->BindBoneTransforms[b * 16]);
  }
  // Pre-allocate channels: source points + matching polygons * 3.
  uint32_t poly_sum = 0;
  for (const OldRenderPass &pass : passes) {
    if (pass.SubObjectIndex == binding_index) {
      poly_sum += pass.PolygonCount;
    }
  }
  const uint32_t vector_count = child.PointCount + poly_sum * 3;
  mesh->Ch0Count = vector_count;
  mesh->Ch1Count = vector_count;
  mesh->Ch2Count = vector_count;
  mesh->Ch3Count = vector_count;
  mesh->Ch0.assign(vector_count * 3, 0.0f);
  mesh->Ch1.assign(vector_count * 3, 0.0f);
  mesh->Ch2.assign(vector_count * 3, 0.0f);
  mesh->Ch3.assign(vector_count * 3, 0.0f);

  // Triangle index buffer: source polygon count * 3 shorts.
  mesh->IndexCount = entry.PolyCount * 3;
  mesh->Indices.assign(entry.PolyCount * 3, 0);

  const char *mname = (model && model->FileName && model->FileName->Data) ? model->FileName->Data : ((model && model->Name && model->Name->Data) ? model->Name->Data : "<model>");
  const char *sub_name = (binding_index < bone_names.size() && !bone_names[binding_index].empty()) ? bone_names[binding_index].c_str() : "<submesh>";

  // Populate flat index buffer from polygon vertex indices.
  if (entry.PolyData != nullptr) {
    for (uint32_t p = 0; p < entry.PolyCount; ++p) {
      const uint8_t *poly = entry.PolyData + static_cast<size_t>(p) * 24;
      uint32_t v0 = 0, v1 = 0, v2 = 0;
      std::memcpy(&v0, poly + 0, 4);
      std::memcpy(&v1, poly + 4, 4);
      std::memcpy(&v2, poly + 8, 4);
      mesh->Indices[p * 3 + 0] = static_cast<uint16_t>(v0);
      mesh->Indices[p * 3 + 1] = static_cast<uint16_t>(v1);
      mesh->Indices[p * 3 + 2] = static_cast<uint16_t>(v2);
    }
  }

  // Vertex map: one dword per materialized slot (0xFFFFFFFE init).
  std::vector<uint32_t> map(vector_count, kMapEnd);
  uint32_t vertex_count = child.PointCount;
  // Initialize VertexSource with 0xFFFFFFFFu sentinel to track which slots are referenced by polygons.
  mesh->VertexSource.assign(vector_count, 0xFFFFFFFFu);

  // Skin-blend source snapshot: captured before dedup writes into Ch0/Ch1.
  if (child.PointCount > 0 && child.Points != nullptr) {
    const uint32_t n = child.PointCount;
    mesh->BindSourcePositions.assign(static_cast<size_t>(n) * 3, 0.0f);
    std::memcpy(mesh->BindSourcePositions.data(), child.Points,
               static_cast<size_t>(n) * 12);
  }
  if (child.NormalCount > 0 && child.Normals != nullptr) {
    const uint32_t n = child.NormalCount;
    mesh->BindSourceNormals.assign(static_cast<size_t>(n) * 3, 0.0f);
    std::memcpy(mesh->BindSourceNormals.data(), child.Normals,
               static_cast<size_t>(n) * 12);
  }
  mesh->VertexSource.assign(vector_count, 0xFFFFFFFFu);
  mesh->NormalSource.assign(vector_count, 0xFFFFFFFFu);

  // Dedup channels start zeroed; one pass slot per matching render pass.
  const float zero3[3] = {0.0f, 0.0f, 0.0f};
  uint32_t pass_count = 0;
  for (const OldRenderPass &pass : passes) {
    if (pass.SubObjectIndex == binding_index) {
      pass_count++;
    }
  }
  mesh->PassSlotCount = 0;
  mesh->PassSlots.resize(pass_count);
  // PassBoneIndices (+0x68 count, +0x6C data) initialized to zero for each render pass.
  mesh->PassBoneIndices.assign(passes.size(), 0u);

  uint32_t point_offset = 0;
  uint32_t normal_offset = 0;
  for (uint32_t c = 0; c < child_idx && c < entry.Children.size(); ++c) {
    point_offset += entry.Children[c].PointCount;
    normal_offset += entry.Children[c].NormalCount;
  }

  size_t slot = 0;
  for (const OldRenderPass &pass : passes) {
    if (pass.SubObjectIndex != binding_index) {
      continue;
    }
    if (slot < mesh->PassSlots.size()) {
      MaterializedMesh::PassSlot &pslot = mesh->PassSlots[slot];
      const uint32_t slot_tris =
          pass.PolygonCount > 0 ? pass.PolygonCount * 3 : mesh->IndexCount;
      pslot.TriIndices.assign(slot_tris, 0);
      pslot.MaterialId = pass.MaterialId;
      pslot.TextureKey = pass.TextureKey;
    }
    size_t tri_index = 0;
    for (uint32_t p = 0; p < pass.PolygonCount; ++p) {
      uint32_t poly = p;
      const uint32_t *quad = nullptr;
      if (pass.QuadData != nullptr) {
        quad = reinterpret_cast<const uint32_t *>(
            pass.QuadData + static_cast<size_t>(p) * pass.QuadStride * 4);
        std::memcpy(&poly, quad, 4);
      }
      if (poly >= entry.PolyCount) {
        continue;
      }
      const uint8_t *poly_data = entry.PolyData + static_cast<size_t>(poly) * 24;
      for (uint32_t v = 0; v < 3; ++v) {
        uint32_t vertex = 0;
        uint32_t normal = 0;
        std::memcpy(&vertex, poly_data + v * 4, 4);
        std::memcpy(&normal, poly_data + 12 + v * 4, 4);
        const float *position =
            vertex < child.PointCount
                ? reinterpret_cast<const float *>(child.Points +
                                                  static_cast<size_t>(vertex) * 12)
                : zero3;
        const float *normal_data =
            normal < child.NormalCount
                ? reinterpret_cast<const float *>(child.Normals +
                                                  static_cast<size_t>(normal) * 12)
                : zero3;
        const float *tex = zero3;
        const uint32_t texture_channel_count =
            pass.QuadStride > 1 ? (pass.QuadStride - 1) / 3 : 0;
        if (!child.TexBlocks.empty() && quad != nullptr &&
            texture_channel_count != 0) {
          size_t block_index = 0;
          if (pass.TextureBinding != 0 && texture_channel_count > 1 &&
              child.TexBlocks.size() > 1) {
            block_index = 1;
          }
          const OldMeshChild::TexBlock &block = child.TexBlocks[block_index];
          const uint32_t tex_vertex =
              quad[1 + v * texture_channel_count + block_index];
          if (tex_vertex < block.Count) {
            tex = reinterpret_cast<const float *>(
                block.Data + static_cast<size_t>(block.Stride) * tex_vertex * 4);
          }
        }
        const float scale111[3] = {1.0f, 1.0f, 1.0f};
        const float *ch2 = zero3;
        const float *chan4 = scale111;
        if (pass.TextureBinding != 0) {
          ch2 = tex;
        }
        if (pass.TextureTriple != 0) {
          chan4 = reinterpret_cast<const float *>(pass.TextureTriple);
        }
        const uint32_t idx = EmitVertex(*mesh, map, vertex_count, vertex, normal,
                                        position, normal_data, ch2, chan4);
        if (slot < mesh->PassSlots.size() &&
            tri_index < mesh->PassSlots[slot].TriIndices.size()) {
          mesh->PassSlots[slot].TriIndices[tri_index++] =
              static_cast<uint16_t>(idx);
        }
      }
    }
    if (slot < mesh->PassSlots.size()) {
      mesh->PassSlots[slot].IndexCount =
          static_cast<uint32_t>(mesh->PassSlots[slot].TriIndices.size());
      mesh->PassSlots[slot].IndexPtr =
          mesh->PassSlots[slot].TriIndices.empty()
              ? 0
              : reinterpret_cast<uint32_t>(
                    mesh->PassSlots[slot].TriIndices.data());
    }
    slot++;
  }
  mesh->PassSlotCount = static_cast<uint32_t>(mesh->PassSlots.size());
  // Resize channels to the dedup'd total (source points + new slots).
  const uint32_t final_count = vertex_count;
  mesh->Ch0Count = final_count;
  mesh->Ch1Count = final_count;
  mesh->Ch2Count = final_count;
  mesh->Ch3Count = final_count;
  mesh->Ch0.resize(static_cast<size_t>(final_count) * 3);
  mesh->Ch1.resize(static_cast<size_t>(final_count) * 3);
  mesh->Ch2.resize(static_cast<size_t>(final_count) * 3);
  mesh->Ch3.resize(static_cast<size_t>(final_count) * 3);
  mesh->VertexSource.resize(final_count, 0xFFFFFFFFu);
  mesh->NormalSource.resize(final_count, 0xFFFFFFFFu);
  mesh->BindZeroedNormal.assign(final_count, 0);

  // Unreferenced source vertices default to zero bind position.
  // position and normal. Skinning operates in source vertex space and gathers
  // through VertexSource; zero the bind entry of unreferenced source vertices.
  for (uint32_t i = 0; i < child.PointCount && i < final_count; ++i) {
    if (mesh->VertexSource[i] != 0xFFFFFFFFu) {
      continue;
    }
    if (static_cast<size_t>(i) * 3 + 2 < mesh->BindSourcePositions.size()) {
      mesh->BindSourcePositions[i * 3 + 0] = 0.0f;
      mesh->BindSourcePositions[i * 3 + 1] = 0.0f;
      mesh->BindSourcePositions[i * 3 + 2] = 0.0f;
    }
    // Mark emitted slot to keep normal zeroed (NormalSource indexes normal array).
    if (i < mesh->BindZeroedNormal.size()) {
      mesh->BindZeroedNormal[i] = 1;
    }
  }

  for (uint32_t i = 0; i < final_count; ++i) {
    if (mesh->VertexSource[i] == 0xFFFFFFFFu) {
      mesh->VertexSource[i] = (i < child.PointCount ? i : 0);
    }
    if (mesh->NormalSource[i] == 0xFFFFFFFFu) {
      mesh->NormalSource[i] = (i < child.NormalCount ? i : 0);
    }
  }
  granny::LoggerWrite("MESH EXIT emitted=%u passSlots=%u indices=%zu",
                      mesh->Ch0Count, mesh->PassSlotCount, mesh->Indices.size());
  MeshQueuePush(queue, mesh);

  // Append the 0x30 model mesh entry.
  const uint32_t mesh_index = model->MeshCount++;
  if (mesh_index >= model->MeshCapacity) {
    uint32_t cap = model->MeshCapacity == 0 ? 8 : model->MeshCapacity * 2;
    uint8_t *ptr = static_cast<uint8_t *>(
        std::realloc(model->Meshes, static_cast<size_t>(cap) * 0x30));
    if (ptr == nullptr) {
      model->MeshCount--;
      return mesh;
    }
    if (cap > model->MeshCapacity) {
      std::memset(ptr + static_cast<size_t>(model->MeshCapacity) * 0x30, 0,
                  static_cast<size_t>(cap - model->MeshCapacity) * 0x30);
    }
    model->Meshes = ptr;
    model->MeshCapacity = cap;
  }
  ModelMeshEntry *model_entry =
      reinterpret_cast<ModelMeshEntry *>(model->Meshes +
                                         static_cast<size_t>(mesh_index) * 0x30);
  model_entry->PassCount = pass_count;
  model_entry->Owner = mesh;
  model_entry->Ch0Count = mesh->Ch0Count;
  model_entry->Ch0Data = reinterpret_cast<const uint8_t *>(mesh->Ch0.data());
  model_entry->Ch1Count = mesh->Ch1Count;
  model_entry->Ch1Data = reinterpret_cast<const uint8_t *>(mesh->Ch1.data());
  model_entry->Ch2Count = mesh->Ch2Count;
  model_entry->Ch2Data = reinterpret_cast<const uint8_t *>(mesh->Ch2.data());
  return mesh;
}

// ---------------------------------------------------------------------------
// State fill
// ---------------------------------------------------------------------------

/**
 * @brief Fills the mesh state buffer for the lock-new-mesh export.
 *
 * Populates channel descriptors (type, component count, data pointer)
 * and the triangle block into the caller-provided state buffer.
 *
 * @param mesh The materialized mesh source.
 * @param consumed Index of the pass slot for the triangle block.
 * @param flags Bitmask of channel present flags.
 * @param state Output buffer (0xCC bytes).
 */
void FillMeshState(const MaterializedMesh &mesh, uint32_t consumed,
                   uint32_t flags, uint8_t *state) {
  uint32_t *dw = reinterpret_cast<uint32_t *>(state);
  const uint32_t present_bits[5] = {1, 4, 8, 0x10, 0x20};
  const struct {
    uint32_t count;
    const uint8_t *data;
  } channels[5] = {
      {mesh.Ch0Count, reinterpret_cast<const uint8_t *>(mesh.Ch0.data())},
      {mesh.Ch3Count, reinterpret_cast<const uint8_t *>(mesh.Ch3.data())},
      {mesh.Ch3Count, reinterpret_cast<const uint8_t *>(mesh.Ch3.data())},
      {mesh.Ch2Count, reinterpret_cast<const uint8_t *>(mesh.Ch2.data())},
      {mesh.Ch1Count, reinterpret_cast<const uint8_t *>(mesh.Ch1.data())},
  };
  for (int ch = 0; ch < 5; ch++) {
    const uint32_t base = 0x30 + static_cast<uint32_t>(ch) * 0x18;
    const uint32_t present_at =
        ch == 0 ? 0x2C : base + 0x14;
    dw[present_at / 4] = (flags & present_bits[ch]) != 0 ? 1 : 0; // present
    dw[base / 4] = 6;                 // type
    dw[(base + 4) / 4] = 3;           // comps
    dw[(base + 8) / 4] = channels[ch].count;
    dw[(base + 0xC) / 4] = 0;
    dw[(base + 0x10) / 4] =
        reinterpret_cast<uint32_t>(channels[ch].data);
  }
  // Triangle block: {type 3, comps 3, count/3, 0, data}.
  const MaterializedMesh::PassSlot *slot =
      consumed < mesh.PassSlots.size() ? &mesh.PassSlots[consumed] : nullptr;
  dw[0xA8 / 4] = 3;
  dw[0xAC / 4] = 3;
  dw[0xB0 / 4] = slot != nullptr ? slot->IndexCount / 3 : 0;
  dw[0xB4 / 4] = 0;
  dw[0xB8 / 4] = slot != nullptr ? slot->IndexPtr : 0;
}

} // namespace granny
