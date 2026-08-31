/**
 * @file model.cpp
 * @brief Model object lifecycle, bone hierarchy evaluation, and wearing implementation.
 */
#include "model.h"

#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#include "mesh_geometry.h"
#include "transform_math.h"
#include "session.h"
#include "file_object.h"

namespace granny {
namespace {

/** Sets the 3x3 portion of @p dst to the identity matrix. */
void SetIdentityMatrix(uint8_t *dst) {
  std::memset(dst, 0, 9 * sizeof(float));
  reinterpret_cast<float *>(dst)[0] = 1.0f;
  reinterpret_cast<float *>(dst)[4] = 1.0f;
  reinterpret_cast<float *>(dst)[8] = 1.0f;
}

} // namespace

/** Creates a zero-initialized model with one default bone slot.
 *  @return Pointer to the new model, or nullptr on allocation failure.
 */
Model *ModelCreate() {
  Model *model = static_cast<Model *>(std::calloc(1, sizeof(Model)));
  if (model == nullptr) {
    return nullptr;
  }
  model->Slots = static_cast<uint8_t *>(std::calloc(1, 300));
  if (model->Slots == nullptr) {
    std::free(model);
    return nullptr;
  }
  model->SlotCount = 1;
  model->SlotCapacity = 1;
  model->Enabled = 1;
  model->Accumulating = 1;
  model->WearNext = reinterpret_cast<uint8_t *>(&model->WearNext);
  SetPosQuat(reinterpret_cast<uint8_t *>(model) + 0x1C);
  model->ToolMatrix[0] = 1.0f;
  model->ToolMatrix[4] = 1.0f;
  model->ToolMatrix[8] = 1.0f;
  if (model->Slots != nullptr) {
    uint8_t *s = model->Slots;
    for (int i = 0; i < 3; ++i) {
      GrannyString *str = StringCreate("");
      if (str != nullptr) {
        *reinterpret_cast<GrannyString **>(s + i * 4) = str;
      }
    }
    SetIdentityMatrix(s + 0x44);
    SetQuatPos(s + 0x68);
    SetPosQuat(s + 0xAC);
    SetQuatPos(s + 0xEC);
  }
  return model;
}

/** Releases a model and all owned resources.
 *  @param model  Model to destroy. Safe to pass nullptr.
 */
/**
 * @brief Releases a model and all owned resources.
 *
 * Frees all file-info strings, model slots, mesh data, and material slots.
 * Safe to call with nullptr (no-op).
 *
 * @param model The model to release.
 */
void ModelRelease(Model *model) {
  if (model == nullptr) {
    return;
  }
  StringRelease(model->Name);
  StringRelease(model->FileName);
  StringRelease(model->ExtendedName);
  std::free(model->Slots);
  if (model->Meshes != nullptr) {
    for (uint32_t i = 0; i < model->MeshCount; ++i) {
      ModelMeshEntry *entry = reinterpret_cast<ModelMeshEntry *>(
          model->Meshes + static_cast<size_t>(i) * 0x30);
      delete entry->WearBinding;
      entry->WearBinding = nullptr;
      if (entry->Pad08[0] != 0) {
        std::free(const_cast<uint8_t *>(entry->Ch0Data));
        std::free(const_cast<uint8_t *>(entry->Ch1Data));
        std::free(const_cast<uint8_t *>(entry->Ch2Data));
      }
    }
    std::free(model->Meshes);
  }
  std::free(model->MaterialSlots);
  std::free(model);
}

/** Sets a file-info string slot, releasing the previous value.
 *  @param model  Target model.
 *  @param slot   Slot index (0 = Name, 1 = FileName, else ExtendedName).
 *  @param str    New string to store (takes ownership).
 */
/**
 * @brief Sets a file-info string slot, releasing the previous value.
 * @param model Target model.
 * @param slot Slot index (0 = Name, 1 = FileName, else ExtendedName).
 * @param str New string to store (takes ownership).
 */
void ModelSetInfoString(Model *model, uint32_t slot, GrannyString *str) {
  GrannyString **target = nullptr;
  switch (slot) {
  case 0: target = &model->Name; break;
  case 1: target = &model->FileName; break;
  default: target = &model->ExtendedName; break;
  }
  StringRelease(*target);
  *target = str;
}

/** Ensures the slot vector holds at least @p count slots.
 *  Zeroes new tails; shrinks the count if @p count < current count.
 *  @return true on success, false on allocation failure.
 */
/**
 * @brief Ensures the slot vector holds at least @p count slots.
 *
 * If the current capacity is insufficient, the vector is reallocated.
 * New slots beyond the previous count are zeroed.
 *
 * @param model The model whose slots to resize.
 * @param count Minimum number of slots required.
 * @return true on success, false on allocation failure.
 */
bool ModelEnsureSlots(Model *model, uint32_t count) {
  if (count <= model->SlotCapacity) {
    if (count < model->SlotCount) {
      std::memset(model->Slots + static_cast<size_t>(count) * 300, 0,
                  static_cast<size_t>(model->SlotCount - count) * 300);
    }
    model->SlotCount = count;
    return true;
  }
  uint32_t capacity = model->SlotCapacity;
  if (capacity == 0) {
    capacity = 8;
  } else {
    capacity *= 2;
  }
  if (capacity < count) {
    capacity = count;
  }
  uint8_t *slots = static_cast<uint8_t *>(
      std::realloc(model->Slots, static_cast<size_t>(capacity) * 300));
  if (slots == nullptr) {
    return false;
  }
  for (uint32_t i = model->SlotCapacity; i < capacity; ++i) {
    uint8_t *slot = slots + static_cast<size_t>(i) * 300;
    std::memset(slot, 0, 300);
    float identity_sample[16];
    TransformSampleIdentity(identity_sample);
    std::memcpy(slot + 0x28, identity_sample, 16 * sizeof(float));
    std::memcpy(slot + 0xAC, identity_sample, 16 * sizeof(float));
    std::memcpy(slot + 0xEC, identity_sample, 16 * sizeof(float));
  }
  model->Slots = slots;
  model->SlotCapacity = capacity;
  model->SlotCount = count;
  return true;
}

/** Returns the number of bone slots in the model. */
uint32_t ModelBoneCount(const Model *model) { return model->SlotCount; }

/** Computes the world transform for a bone by walking the parent chain.
 *  @param model      Source model.
 *  @param bone_index Index of the bone slot to evaluate.
 *  @param world      Output 16-float transform (position[3], quat[4], matrix[9]).
 */
void ModelComputeBoneWorldTransform(const Model *model, uint32_t bone_index,
                                    float world[16]) {
  if (model == nullptr || model->Slots == nullptr ||
      bone_index >= model->SlotCount) {
    std::memset(world, 0, 16 * sizeof(float));
    world[6] = 1.0f;
    world[7] = 1.0f; world[11] = 1.0f; world[15] = 1.0f;
    return;
  }
  const uint8_t *slot = model->Slots + static_cast<size_t>(bone_index) * 300;
  std::memcpy(world, slot + 0xEC, 16 * sizeof(float));
}

bool ModelFindBoneByName(const Model *model, const char *name,
                         uint32_t &out_index) {
  for (uint32_t i = 0; i < model->SlotCount; ++i) {
    uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
    GrannyString *slot_name =
        *reinterpret_cast<GrannyString **>(slot);
    if (StringCompare(slot_name, name) == 0) {
      out_index = i;
      return true;
    }
  }
  return false;
}

/** Appends @p worn to the model's wearing relationship and rebinds bones.
 *  @return true on success.
 */
bool ModelWear(Model *model, Model *worn) {
  if (model == nullptr || worn == nullptr) {
    return false;
  }
//
  // wearer model pointer, then each mesh entry's wear binding is rebuilt.
  worn->WearNext = reinterpret_cast<uint8_t *>(model);

  // Rebuild the wearer-relative bone table in the per-entry wear binding.
  // leaving the mesh's own immutable BoneSlotIndices intact.
  for (uint32_t i = 0; i < worn->MeshCount; ++i) {
    ModelMeshEntry *mme = reinterpret_cast<ModelMeshEntry *>(
        worn->Meshes + static_cast<size_t>(i) * 0x30);
    if (mme == nullptr || mme->Owner == nullptr) continue;
    const MaterializedMesh *mesh = mme->Owner;

    // Reallocated on wear binding update.
    delete mme->WearBinding;
    mme->WearBinding = new (std::nothrow) MeshWearBinding();
    if (mme->WearBinding == nullptr) continue;
    mme->WearBinding->Wearer = model;
    mme->WearBinding->BoneSlotIndices.assign(mesh->BoneCount, 0u);

    for (size_t b = 0; b < mesh->BoneCount; ++b) {
      // Clear bone slot mapping default.
      // index BEFORE scanning, so a bone the wearer does not have binds to
      // slot 0 - it must not fall back to the mesh's own index, which would
      // mix wearer-space and self-space indices in one table.
      uint32_t wearer_slot = 0;
      if (b < mesh->BoneNames.size() && !mesh->BoneNames[b].empty()) {
        ModelFindBoneByName(model, mesh->BoneNames[b].c_str(), wearer_slot);
      }
      mme->WearBinding->BoneSlotIndices[b] = wearer_slot;
    }
  }
  return true;
}

/** Drops every per-mesh wear binding held by @p model. */
static void ModelClearWearBindings(Model *model) {
  if (model == nullptr || model->Meshes == nullptr) return;
  for (uint32_t i = 0; i < model->MeshCount; ++i) {
    ModelMeshEntry *entry = reinterpret_cast<ModelMeshEntry *>(
        model->Meshes + static_cast<size_t>(i) * 0x30);
    delete entry->WearBinding;
    entry->WearBinding = nullptr;
  }
}

const std::vector<uint32_t> *ModelWearBoneSlots(const Model *model,
                                                const MaterializedMesh *mesh) {
  if (model == nullptr || mesh == nullptr || model->Meshes == nullptr) {
    return nullptr;
  }
  for (uint32_t i = 0; i < model->MeshCount; ++i) {
    const ModelMeshEntry *entry = reinterpret_cast<const ModelMeshEntry *>(
        model->Meshes + static_cast<size_t>(i) * 0x30);
    if (entry->Owner == mesh && entry->WearBinding != nullptr) {
      return &entry->WearBinding->BoneSlotIndices;
    }
  }
  return nullptr;
}

/** Removes @p worn from any wearing relationship.
 *  @return true if found and removed, false otherwise.
 */
bool ModelStopWearing(Model *worn) {
  if (worn != nullptr) {
    worn->WearNext = nullptr;
    ModelClearWearBindings(worn);
    return true;
  }
  return false;
}

/** Unlinks any worn or attached references to target from other models in session. */
void ModelUnlinkReferences(Session *session, Model *target) {
  if (session == nullptr || session->File == nullptr || target == nullptr) {
    return;
  }
  FileListEntry *sentinel =
      reinterpret_cast<FileListEntry *>(&session->File->List1Head);
  FileListEntry *entry = session->File->List1Head;
  while (entry != sentinel && entry != nullptr) {
    Model *other = static_cast<Model *>(entry->Item);
    if (other != nullptr && other != target) {
      if (other->WearNext == reinterpret_cast<const uint8_t *>(target)) {
        other->WearNext = nullptr;
        ModelClearWearBindings(other);
      }
      if (other->ParentModel == target) {
        other->ParentModel = nullptr;
        if (other->Slots != nullptr && other->RootSlotIndex < other->SlotCount) {
          uint8_t *root = other->Slots + static_cast<size_t>(other->RootSlotIndex) * 300;
          uint32_t null_ptr = 0;
          std::memcpy(root + 0xA8, &null_ptr, sizeof(null_ptr));
        }
        ModelSetAttached(other, false);
      }
    }
    entry = entry->Next;
  }
}

/** Recomputes all bone slot world transforms in the hierarchy. */
namespace {
/** Global update-frame counter to prevent redundant recomputation within a frame. */
uint32_t g_updateFrame = 1;
} // namespace

void ModelBeginUpdateFrame() {
  ++g_updateFrame;
  if (g_updateFrame == 0) ++g_updateFrame;  // 0 means "never updated"
}

void ModelRecomputeHierarchyForFrame(Model *model) {
  if (model == nullptr) return;
  // Guard against redundant recomputation across attachments within the same frame.
  // multiple references per frame (e.g. character model referenced by multiple worn equipment pieces).
  if (model->Enabled == 0) return;
  if (model->UpdateStamp == g_updateFrame) return;
  model->UpdateStamp = g_updateFrame;
  if (model->ParentModel != nullptr) {
    ModelRecomputeHierarchyForFrame(model->ParentModel);
  }
  ModelRecomputeSlotsOnly(model);
}

void ModelRecomputeSlotsOnly(Model *model) {
  if (model == nullptr || model->SlotCount == 0 || model->Slots == nullptr) return;
  for (uint32_t i = 0; i < model->SlotCount; ++i) {
    uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
    float *world_trs = reinterpret_cast<float *>(slot + 0xEC);
    TransformRebuild(reinterpret_cast<const float *>(slot + 0xAC), world_trs);
    uint8_t *parent_slot = *reinterpret_cast<uint8_t **>(slot + 0xA8);
    if (parent_slot != nullptr) {
      TransformCompose(world_trs, reinterpret_cast<const float *>(parent_slot + 0xEC));
    }
  }
}

void ModelRecomputeHierarchy(Model *model) {
  if (model == nullptr) return;
  if (model->ParentModel != nullptr) {
    ModelRecomputeHierarchy(model->ParentModel);
  }
  ModelRecomputeSlotsOnly(model);
}

/** Writes the sequence position (model +0x1C and root slot +0xAC). */
void ModelSetPosition(Model *model, const float position[3]) {
  if (model == nullptr) return;
  float *dst = reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(model) + 0x1c);
  dst[0] = position[0];
  dst[1] = position[1];
  dst[2] = position[2];
  if (model->SlotCount != 0 && model->Slots != nullptr && model->RootSlotIndex < model->SlotCount) {
    uint8_t *root_slot = model->Slots + static_cast<size_t>(model->RootSlotIndex) * 300;
    float *slot_pos = reinterpret_cast<float *>(root_slot + 0xac);
    slot_pos[0] = position[0];
    slot_pos[1] = position[1];
    slot_pos[2] = position[2];
  }
}

/** Returns the sequence enabled flag, normalized to 0 or 1. */
uint32_t ModelGetEnabled(const Model *model) { return model->Enabled; }

/** Sets the sequence enabled flag (nonzero -> 1, zero -> 0). */
void ModelSetEnabled(Model *model, int enabled) {
  model->Enabled = (enabled != 0) ? 1 : 0;
}

/** Returns the sequence accumulating flag, normalized to 0 or 1. */
uint32_t ModelGetAccumulating(const Model *model) {
  return model->Accumulating;
}

/** Sets the sequence accumulating flag (nonzero -> 1, zero -> 0). */
void ModelSetAccumulating(Model *model, int accumulating) {
  model->Accumulating = (accumulating != 0) ? 1 : 0;
}

/** Writes the sequence orientation quaternion to model +0x28 and root slot +0xB8. */
void ModelSetOrientation(Model *model, const float quat[4]) {
  if (model == nullptr) return;
  model->Orientation[0] = quat[0];
  model->Orientation[1] = quat[1];
  model->Orientation[2] = quat[2];
  model->Orientation[3] = quat[3];
  if (model->SlotCount != 0 && model->Slots != nullptr && model->RootSlotIndex < model->SlotCount) {
    uint8_t *root_slot = model->Slots + static_cast<size_t>(model->RootSlotIndex) * 300;
    float *slot_quat = reinterpret_cast<float *>(root_slot + 0xb8);
    slot_quat[0] = quat[0];
    slot_quat[1] = quat[1];
    slot_quat[2] = quat[2];
    slot_quat[3] = quat[3];
  }
}

/** Returns true if the model has an active attach binding. */
bool ModelIsAttached(const Model *model) {
  return model != nullptr && model->ParentModel != nullptr;
}

/** Sets the attach/detach state. */
void ModelSetAttached(Model *model, bool attached) {
  if (model != nullptr && !attached) {
    model->ParentModel = nullptr;
  }
}

/** Deep-copies a model (info strings, slots, meshes, material slots).
 *  @param source Model to copy.
 *  @return New model on success, nullptr on OOM.
 */
Model *ModelCopy(const Model *source) {
  Model *copy = ModelCreate();
  if (copy == nullptr) {
    return nullptr;
  }
  GrannyString *names[3] = {source->Name, source->FileName,
                            source->ExtendedName};
  for (uint32_t i = 0; i < 3; ++i) {
    GrannyString *str = nullptr;
    if (names[i] != nullptr) {
      str = StringCreate(names[i]->Data);
      if (str == nullptr) {
        ModelRelease(copy);
        return nullptr;
      }
    }
    ModelSetInfoString(copy, i, str);
  }
  if (source->SlotCount != 0) {
    if (!ModelEnsureSlots(copy, source->SlotCount)) {
      ModelRelease(copy);
      return nullptr;
    }
    for (uint32_t i = 0; i < source->SlotCount; ++i) {
      const uint8_t *src = source->Slots + static_cast<size_t>(i) * 300;
      uint8_t *dst = copy->Slots + static_cast<size_t>(i) * 300;
      std::memcpy(dst, src, 300);
      for (uint32_t s = 0; s < 3; ++s) {
        GrannyString *slot_name =
            *reinterpret_cast<GrannyString *const *>(src + s * 4);
        if (slot_name != nullptr) {
          GrannyString *str = StringCreate(slot_name->Data);
          if (str == nullptr) {
            ModelRelease(copy);
            return nullptr;
          }
          *reinterpret_cast<GrannyString **>(dst + s * 4) = str;
        }
      }
    }
    for (uint32_t i = 0; i < copy->SlotCount; ++i) {
      uint8_t *slot = copy->Slots + static_cast<size_t>(i) * 300;
      uint32_t parent_ptr =
          *reinterpret_cast<const uint32_t *>(slot + 0xA8);
      if (parent_ptr != 0) {
        uint32_t parent_index =
            *reinterpret_cast<const uint32_t *>(slot + 0x24);
        uint8_t *parent_slot = copy->Slots +
            static_cast<size_t>(parent_index) * 300;
        std::memcpy(slot + 0xA8, &parent_slot, sizeof(parent_slot));
      }
    }
    copy->RootSlotIndex = 0;
    for (uint32_t i = 0; i < copy->SlotCount; ++i) {
      uint8_t *slot = copy->Slots + static_cast<size_t>(i) * 300;
      if (*reinterpret_cast<const uint32_t *>(slot + 0xA8) == 0) {
        copy->RootSlotIndex = i;
        break;
      }
    }
  }
  std::memcpy(copy->ToolPosition, source->ToolPosition,
              sizeof(copy->ToolPosition));
  std::memcpy(copy->ToolMatrix, source->ToolMatrix,
              sizeof(copy->ToolMatrix));
  copy->Enabled = source->Enabled;
  copy->Accumulating = source->Accumulating;
  std::memcpy(copy->Position, source->Position, sizeof(copy->Position));
  std::memcpy(copy->Orientation, source->Orientation, sizeof(copy->Orientation));
  std::memcpy(copy->Matrix, source->Matrix, sizeof(copy->Matrix));
  copy->WearNext = reinterpret_cast<uint8_t*>(&copy->WearNext);
  copy->RootSlotIndex = source->RootSlotIndex;
  copy->RenderCount = source->RenderCount;
  if (source->MeshCount != 0) {
    copy->MeshCount = source->MeshCount;
    copy->MeshCapacity = source->MeshCount;
    copy->Meshes = static_cast<uint8_t *>(
        std::malloc(static_cast<size_t>(source->MeshCount) * 0x30));
    if (copy->Meshes == nullptr) {
      ModelRelease(copy);
      return nullptr;
    }
    std::memset(copy->Meshes, 0,
                static_cast<size_t>(source->MeshCount) * 0x30);
    for (uint32_t i = 0; i < source->MeshCount; ++i) {
      const uint8_t *src =
          source->Meshes + static_cast<size_t>(i) * 0x30;
      uint8_t *dst =
          copy->Meshes + static_cast<size_t>(i) * 0x30;
      ModelMeshEntry *me = reinterpret_cast<ModelMeshEntry *>(dst);
      const ModelMeshEntry *src_me =
          reinterpret_cast<const ModelMeshEntry *>(src);
      std::memcpy(dst, src, 0x18);
      // The 0x18 copy carries the +0x14 wear-binding pointer with it; a fresh
      // copy is not worn, and sharing it would double-free.
      me->WearBinding = nullptr;
      me->Ch0Count = src_me->Ch0Count;
      me->Ch0Data = nullptr;
      if (src_me->Ch0Count != 0) {
        auto *buf = static_cast<uint8_t *>(
            std::malloc(static_cast<size_t>(src_me->Ch0Count) * 12));
        if (buf == nullptr) {
          ModelRelease(copy);
          return nullptr;
        }
        std::memcpy(buf, src_me->Ch0Data,
                    static_cast<size_t>(src_me->Ch0Count) * 12);
        me->Ch0Data = buf;
      }
      me->Ch1Count = src_me->Ch1Count;
      me->Ch1Data = nullptr;
      if (src_me->Ch1Count != 0) {
        auto *buf = static_cast<uint8_t *>(
            std::malloc(static_cast<size_t>(src_me->Ch1Count) * 12));
        if (buf == nullptr) {
          ModelRelease(copy);
          return nullptr;
        }
        std::memcpy(buf, src_me->Ch1Data,
                    static_cast<size_t>(src_me->Ch1Count) * 12);
        me->Ch1Data = buf;
      }
      me->Ch2Count = src_me->Ch2Count;
      me->Ch2Data = nullptr;
      if (src_me->Ch2Count != 0) {
        auto *buf = static_cast<uint8_t *>(
            std::malloc(static_cast<size_t>(src_me->Ch2Count) * 12));
        if (buf == nullptr) {
          ModelRelease(copy);
          return nullptr;
        }
        std::memcpy(buf, src_me->Ch2Data,
                    static_cast<size_t>(src_me->Ch2Count) * 12);
        me->Ch2Data = buf;
      }
      me->Pad08[0] = 1;
    }
  }
  if (source->MaterialSlots != nullptr && source->MaterialSlotCount != 0) {
    copy->MaterialSlots = static_cast<Model::MaterialTexSlot *>(
        std::malloc(static_cast<size_t>(source->MaterialSlotCount) *
                    sizeof(Model::MaterialTexSlot)));
    if (copy->MaterialSlots == nullptr) {
      ModelRelease(copy);
      return nullptr;
    }
    std::memcpy(copy->MaterialSlots, source->MaterialSlots,
                static_cast<size_t>(source->MaterialSlotCount) *
                    sizeof(Model::MaterialTexSlot));
    copy->MaterialSlotCount = source->MaterialSlotCount;
  }
  return copy;
}

/** Finds or inserts a material texture slot by material id.
 *  @param model       Target model.
 *  @param material_id Material id to look up.
 *  @return Pointer to the existing or newly created slot, or nullptr on OOM.
 */
Model::MaterialTexSlot *ModelMaterialSlot(Model *model,
                                          uint32_t material_id) {
  if (model->MaterialSlots != nullptr) {
    for (uint32_t i = 0; i < model->MaterialSlotCount; ++i) {
      if (model->MaterialSlots[i].MaterialId == material_id) {
        return &model->MaterialSlots[i];
      }
    }
  }
  uint32_t count = model->MaterialSlotCount + 1;
  Model::MaterialTexSlot *table = static_cast<Model::MaterialTexSlot *>(
      std::realloc(model->MaterialSlots,
                   static_cast<size_t>(count) *
                       sizeof(Model::MaterialTexSlot)));
  if (table == nullptr) {
    return nullptr;
  }
  model->MaterialSlots = table;
  model->MaterialSlotCount = static_cast<uint16_t>(count);
  Model::MaterialTexSlot &slot = table[count - 1];
  slot.MaterialId = material_id;
  slot.Format0 = 0;
  slot.Format1 = 0;
  // Slot formatting for material render pass.
  // to select rendering-state dwords 0x2F/0x30.
  slot.Format13 = 0;
  slot.HasTextureSet = 0;
  slot.Cookie = 0;
  slot.Flag = 0;
  return &slot;
}

} // namespace granny

/** Applies a 9-bit dof mask to a 16-float transform.
 *
 *  Bits 0..2 gate translation XYZ, bits 3..5 gate quaternion xyz,
 *  bits 6..8 force per-axis identity columns on the matrix portion.
 *  Unselected channels are zeroed; the quaternion is renormalized.
 */
static void AttachRebuildChannels(float s[16], uint32_t dof) {
  float pos[3] = {s[0], s[1], s[2]};
  float quat[4] = {s[3], s[4], s[5], s[6]};
  float mat[9];
  std::memcpy(mat, s + 7, sizeof(mat));
  for (int u = 0; u < 3; ++u) {
    if ((dof & (1u << u)) == 0) {
      pos[u] = 0.0f;
    }
    if ((dof & (8u << u)) == 0) {
      quat[u] = 0.0f;
    }
    if ((dof & (0x40u << u)) == 0) {
      float axis[3] = {0.0f, 0.0f, 0.0f};
      axis[u] = 1.0f;
      mat[0 * 3 + u] = axis[0];
      mat[1 * 3 + u] = axis[1];
      mat[2 * 3 + u] = axis[2];
    }
  }
  const double dot = static_cast<double>(quat[0]) * quat[0] +
                     static_cast<double>(quat[1]) * quat[1] +
                     static_cast<double>(quat[2]) * quat[2] +
                     static_cast<double>(quat[3]) * quat[3];
  if (dot > 0.0) {
    const double inv_len = 1.0 / std::sqrt(dot);
    for (int i = 0; i < 4; ++i) {
      quat[i] = static_cast<float>(inv_len * quat[i]);
    }
  } else {
    quat[0] = quat[1] = quat[2] = 0.0f;
    quat[3] = 1.0f;
  }
  s[0] = pos[0]; s[1] = pos[1]; s[2] = pos[2];
  s[3] = quat[0]; s[4] = quat[1]; s[5] = quat[2]; s[6] = quat[3];
  std::memcpy(s + 7, mat, sizeof(mat));
}

/** Attaches a bone of @p moved to a bone of @p parentModel.
 *
 *  Computes the dof-masked inverse of movedBone's world transform,
 *  publishes the result to the root slot and model post-transform,
 *  grafts the root parent pointer, and recomposes the local-copy world.
 *
 *  @param moved       Model being attached.
 *  @param parentModel Model being attached to.
 *  @param movedBone   Bone index in @p moved.
 *  @param parentBone  Bone index in @p parentModel.
 *  @param dof         9-bit channel mask controlling which axes are transferred.
 */
void granny::ModelAttachSequenceOnto(granny::Model *moved, const granny::Model *parentModel,
                             uint32_t movedBone, uint32_t parentBone,
                             uint32_t dof) {
  if (moved == nullptr) {
    return;
  }
  if (moved->SlotCount == 0 || moved->Slots == nullptr) {
    ModelEnsureSlots(moved, 1);
  }
  if (moved->RootSlotIndex >= moved->SlotCount) {
    moved->RootSlotIndex = 0;
  }
  if (parentModel == nullptr || parentModel->Slots == nullptr ||
      parentBone >= parentModel->SlotCount) {
    return;
  }
  if (moved == parentModel) {
    return;
  }
  uint8_t *root = moved->Slots + static_cast<size_t>(moved->RootSlotIndex) * 300;
  uint8_t *parent_slot = parentModel->Slots + static_cast<size_t>(parentBone) * 300;
  if (root == parent_slot) {
    return;
  }

  // Set root slot local transform to Identity before evaluating movedBone
  float identity_sample[16];
  TransformSampleIdentity(identity_sample);
  std::memcpy(root + 0xAC, identity_sample, 16 * sizeof(float));

  // Compose bone transform chain from target bone to root.
  float local_e8[16];
  TransformSampleIdentity(local_e8);
  if (movedBone < moved->SlotCount) {
    uint8_t *slot = moved->Slots + static_cast<size_t>(movedBone) * 300;
    std::memcpy(local_e8, slot + 0xAC, 16 * sizeof(float));
    for (uint8_t *p = *reinterpret_cast<uint8_t **>(slot + 0xA8);
         p != nullptr && p != root;
         p = *reinterpret_cast<uint8_t **>(p + 0xA8)) {
      TransformComposeSample(local_e8, reinterpret_cast<float *>(p + 0xAC));
    }
  }
  AttachRebuildChannels(local_e8, dof);

  const float *moved_pos = local_e8 + 0;
  const float *moved_quat = local_e8 + 3;
  const float *moved_mat = local_e8 + 7;

  float conj[4] = {-moved_quat[0], -moved_quat[1], -moved_quat[2], moved_quat[3]};
  float rot_mat[9];
  QuatToMatrix(conj, rot_mat);

  float scale_inv[9];
  Matrix3InverseF(moved_mat, scale_inv);

  float rot_trans[9];
  Matrix3Transpose(rot_trans, rot_mat);

  float local_128[9];
  Matrix3x3Multiply(scale_inv, rot_trans, local_128);

  float local_78[9];
  Matrix3x3Multiply(local_128, rot_mat, local_78);

  float neg_pos[3] = {-moved_pos[0], -moved_pos[1], -moved_pos[2]};
  float local_84[3];
  Matrix3Vector3MultiplyF(local_84, local_78, neg_pos);

  float local_134[3];
  Matrix3Vector3MultiplyF(local_134, rot_mat, local_84);

  float out[16];
  out[0] = local_134[0];
  out[1] = local_134[1];
  out[2] = local_134[2];
  out[3] = conj[0];
  out[4] = conj[1];
  out[5] = conj[2];
  out[6] = conj[3];
  std::memcpy(out + 7, local_78, sizeof(local_78));

  std::memcpy(root + 0xAC, out, 16 * sizeof(float));
  std::memcpy(reinterpret_cast<uint8_t *>(moved) + 0x1C, out, 16 * sizeof(float));
  std::memcpy(root + 0xA8, &parent_slot, sizeof(parent_slot));
  moved->ParentModel = const_cast<granny::Model *>(parentModel);
}
