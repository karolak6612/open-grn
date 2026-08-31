/**
 * @file skeleton_builder.cpp
 * @brief Bone slot initialization and hierarchy materialization implementation.
 */
#include "skeleton_builder.h"
#include "old_model_parser.h"
#include "granny_string.h"
#include "transform_math.h"
#include "logger.h"
#include <cstring>
#include <vector>

namespace granny {

void SetSlotString(uint8_t *slot_string_slot, const char *name) {
  GrannyString **slot = reinterpret_cast<GrannyString **>(slot_string_slot);
  GrannyString *old = *slot;
  if (old != nullptr) {
    StringRelease(old);
  }
  GrannyString *str = StringCreate(name == nullptr ? "" : name);
  *slot = str;
}

/**
 * @brief Builds the model from old-format context data.
 *
 * Fills bone slot transforms, parent linkage, and resolves object-member
 * names for each bone via the __Standard type chain.
 *
 * @param ctx The old-format parse context.
 * @param model The model to populate.
 * @param bones The bone list to materialize.
 * @param sub_object The form sub-object with the bone-to-object mapping.
 */
void BuildModelFromContext(OldContext &ctx, Model *model,
                           const OldBoneList &bones,
                           const OldFormSub &sub_object) {
  const uint32_t bone_count = static_cast<uint32_t>(bones.Bones.size());
#ifdef GRANNY_LOG
  granny::LoggerWrite("ModelCopy ENTER bones=%u subObjectMap=%zu headerTag=0x%08X",
                      bone_count, sub_object.ObjectMap.size(),
                      ctx.HasToolCS ? 0xCA5E1002u : 0u);
#endif
  if (bone_count == 0) {
    if (model->Slots != nullptr) {
      for (uint32_t s = 0; s < model->SlotCount; ++s) {
        uint8_t *slot = model->Slots + static_cast<size_t>(s) * 300;
        for (int str_idx = 0; str_idx < 3; ++str_idx) {
          GrannyString **str_ptr = reinterpret_cast<GrannyString **>(slot + str_idx * 4);
          if (*str_ptr != nullptr) {
            StringRelease(*str_ptr);
            *str_ptr = nullptr;
          }
        }
      }
      std::free(model->Slots);
      model->Slots = nullptr;
    }
    model->SlotCount = 0;
    model->SlotCapacity = 0;
    model->RootSlotIndex = 0xFFFFFFFF;
    return;
  }
  if (!ModelEnsureSlots(model, bone_count)) {
    return;
  }
  for (uint32_t i = 0; i < bone_count; ++i) {
    const OldBone &bone = bones.Bones[i];
    uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
    std::memcpy(slot + 0x28, bone.Position, 12);
    std::memcpy(slot + 0x34, bone.Quaternion, 16);
    std::memcpy(slot + 0x44, bone.Matrix, 36);
    uint32_t parent = bone.Parent;
    if (i == 0) {
      *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(model) +
                                    0xC) = 0;
      *reinterpret_cast<uint32_t *>(slot + 0x24) = 0;
      std::memcpy(slot + 0xAC, slot + 0x28, 16 * sizeof(float));
      std::memcpy(reinterpret_cast<uint8_t *>(model) + 0x1C, slot + 0x28, 16 * sizeof(float));
    } else {
      if (parent >= bone_count || parent == i) {
        parent = 0;
      }
      *reinterpret_cast<uint32_t *>(slot + 0x24) = parent;
      uint8_t *parent_slot = model->Slots + static_cast<size_t>(parent) * 300;
      uint32_t grandparent = 0;
      std::memcpy(&grandparent, parent_slot + 0x1C, 4);
      std::memcpy(slot + 0x20, &grandparent, 4);
      std::memcpy(parent_slot + 0x1C, &i, 4);
      *reinterpret_cast<uint32_t *>(slot + 0xA8) =
          static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parent_slot));
      std::memcpy(slot + 0xAC, slot + 0x28, 16 * sizeof(float));
    }
    uint32_t object_id = 0;
    if (i < sub_object.ObjectMap.size()) {
      object_id = sub_object.ObjectMap[i];
    }
    SetSlotString(slot + 0,
                  ResolveMemberValue(ctx, object_id, kMemberObjectName));
    SetSlotString(slot + 4,
                  ResolveMemberValue(ctx, object_id, kMemberFileName));
    SetSlotString(slot + 8,
                  ResolveMemberValue(ctx, object_id, kMemberDescription));
  }
  for (uint32_t i = 0; i < bone_count; ++i) {
    uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
    const uint32_t parent = *reinterpret_cast<const uint32_t *>(slot + 0x24);
    uint8_t *parent_slot = (parent < bone_count && parent != i)
                               ? (model->Slots + static_cast<size_t>(parent) * 300)
                               : nullptr;
    float *world_trs = reinterpret_cast<float *>(slot + 0xEC);
    TransformRebuild(reinterpret_cast<const float *>(slot + 0xAC), world_trs);
    if (parent_slot != nullptr) {
      TransformCompose(world_trs, reinterpret_cast<const float *>(parent_slot + 0xEC));
    }
    std::memcpy(slot + 0x68, world_trs, 16 * sizeof(float));
  }
#ifdef GRANNY_LOG
  granny::LoggerWrite("ModelCopy EXIT bones=%u modelSlots=%u", bone_count, model->SlotCount);
#endif
}

} // namespace granny
