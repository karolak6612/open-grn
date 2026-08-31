/**
 * @file old_model.cpp
 * @brief Top-level model parsing and materialization from old-format GRN streams.
 */
#include "old_model.h"
#include "old_model_parser.h"
#include "skeleton_builder.h"
#include "logger.h"
#include "transform_math.h"
#include "skin_blend.h"
#include "old_parse.h"
#include <cstring>
#include <cmath>

namespace granny {

/** @copydoc OldParseModel */
bool OldParseModel(FileLocation &loc, Model *model, OldContext &ctx,
                   MeshQueue *mesh_queue) {
  bool processed = false;
  // Diagnostic breadcrumbs for asset loading progress.
  granny::LoggerWrite("PARSE_MODEL ENTER sections=%u", loc.SectionCount);
  for (uint32_t s = 0; s < loc.SectionCount; ++s) {
    const uint32_t tag = loc.SectionTable[s].Tag;
    if (tag != kSectionStrings && tag != kSectionObject) {
      continue;
    }
    if (!FileLocationLoadSection(&loc, s)) {
      continue;
    }
    OldStream stream = {loc.SectionData, loc.SectionSize, 0, 0};
    std::memcpy(&stream.total, loc.SectionData, 4);
    if (stream.total > (stream.section_size - 0x10) / 0xC) {
      continue;
    }
    while (OldHasMore(stream)) {
      const uint32_t chunk = OldTag(stream);
      switch (chunk) {
      case kChunkHeaderContainer: {
        OldStream sub = OldSubStream(stream);
        while (OldHasMore(sub)) {
          if (OldTag(sub) == 0xCA5E1001u) {
            ParseToolCoordinateSystem(sub, ctx);
          }
          OldAdvance(sub);
        }
        break;
      }
      case kChunkText:
        ParseStringTableChunk(
            ctx.Strings,
            ChunkStream{stream.base, stream.section_size, stream.index,
                        stream.total});
        break;
      case 0xCA5E0F03u:
        ParseContainer(stream, ctx.Types, ParseType);
        break;
      case 0xCA5E0B01u:
        ParseContainer(stream, ctx.Objects, ParseObject);
        break;
      case 0xCA5E0507u:
        ParseContainer(stream, ctx.Bones, ParseBoneList);
        break;
      case 0xCA5E0C01u:
        ParseContainer(stream, ctx.Forms, ParseForm);
        break;
      case 0xCA5E0E01u:
        ParseContainer(stream, ctx.Entries, ParseEntry);
        break;
      case 0xCA5E0602u:
        ParseMeshContainer(stream, ctx.Meshes, ctx.MeshContainerCount);
        break;
      case 0xCA5E0D01u:
        ParseContainer(stream, ctx.Materials, ParseMaterialEntry);
        ctx.MaterialContainerCount =
            static_cast<uint32_t>(ctx.Materials.size());
        break;
      case 0xCA5E0301u:
      case 0xCA5E0304u:
        ParseTextureContainer(stream, ctx.Textures);
        break;
      default:
        break;
      }
      OldAdvance(stream);
    }
    processed = true;
  }

  for (OldModelEntry &entry : ctx.Entries) {
    for (OldRenderPass &pass : entry.RenderPasses) {
      pass.TextureKey = UINT32_MAX;
      if (pass.MaterialId < ctx.Materials.size()) {
        pass.TextureBinding = ctx.Materials[pass.MaterialId].Data3Ptr;
        pass.TextureTriple = ctx.Materials[pass.MaterialId].Data0Ptr;
        if (pass.TextureBinding != 0) {
          const uint32_t obj_id = *reinterpret_cast<const uint32_t *>(
              reinterpret_cast<const uint8_t *>(pass.TextureBinding) + 4);
          if (obj_id >= 1) {
            pass.TextureKey = obj_id - 1;
          }
        }
      }
    }
  }

  if (!ctx.Entries.empty()) {
    const size_t entry_idx = (ctx.Entries.size() > 1) ? 1 : 0;
    const uint8_t *entry_data = ctx.Entries[entry_idx].Data;
    if (entry_data != nullptr) {
      uint32_t form_id = 0;
      std::memcpy(&form_id, entry_data, 4);
      if (form_id < ctx.Forms.size()) {
        const OldForm &form = ctx.Forms[form_id];
        if (!form.Subs.empty()) {
          const OldFormSub &sub_object = form.Subs[0];
          if (sub_object.Data != nullptr) {
            uint32_t bones_id = 0;
            std::memcpy(&bones_id, sub_object.Data, 4);
            if (bones_id < ctx.Bones.size()) {
              BuildModelFromContext(ctx, model, ctx.Bones[bones_id],
                                    sub_object);
            }
          }
        }
        uint32_t render_count = 0;
        for (uint32_t i = 0; i < form.RenderBindings.size(); ++i) {
          const uint32_t mesh_id = form.RenderBindings[i].MeshId;
          if (mesh_id >= ctx.MeshContainerCount) {
            continue;
          }
          uint32_t bound_passes = 0;
          for (const OldRenderPass &pass : ctx.Entries[entry_idx].RenderPasses) {
            if (pass.SubObjectIndex == i) {
              bound_passes++;
              render_count++;
            }
          }
          std::vector<std::string> bone_names;
          std::vector<uint32_t> model_slot_indices;
          if (!form.Subs.empty()) {
            const OldFormSub &sub_object = (i < form.Subs.size()) ? form.Subs[i] : form.Subs[0];
            for (uint32_t bidx : form.RenderBindings[i].BoneIndices) {
              const char *name_str = "";
              if (bidx < sub_object.ObjectMap.size()) {
                const uint32_t obj_id = sub_object.ObjectMap[bidx];
                const char *val = ResolveMemberValue(ctx, obj_id, kMemberObjectName);
                if (val != nullptr) name_str = val;
              }
              bone_names.emplace_back(name_str);
              uint32_t slot_idx = 0;
              if (name_str[0] != '\0' && ModelFindBoneByName(model, name_str, slot_idx)) {
                model_slot_indices.push_back(slot_idx);
              } else if (bidx < model->SlotCount) {
                model_slot_indices.push_back(bidx);
              } else {
                model_slot_indices.push_back(0);
              }
            }
          }
          // Accumulate referenced bone bounding volumes into model slots:
          //   slot[+0x0C]     = max(slot[+0x0C], record.radius)
          //   slot[+0x10 + i] = max(slot[+0x10 + i], |min[i]|, |max[i]|) for min[i] < max[i]
          {
            const OldRenderBinding &rb = form.RenderBindings[i];
            for (size_t b = 0; b < model_slot_indices.size(); ++b) {
              const uint32_t slot_idx = model_slot_indices[b];
              if (slot_idx >= model->SlotCount || model->Slots == nullptr) continue;
              uint8_t *slot = model->Slots + static_cast<size_t>(slot_idx) * 300;
              if (b < rb.BoneRadius.size()) {
                float cur = 0.0f;
                std::memcpy(&cur, slot + 0x0C, 4);
                if (rb.BoneRadius[b] > cur) {
                  std::memcpy(slot + 0x0C, &rb.BoneRadius[b], 4);
                }
              }
              if (b * 3 + 2 < rb.BoneBoxMin.size() &&
                  b * 3 + 2 < rb.BoneBoxMax.size()) {
                for (int c = 0; c < 3; ++c) {
                  const float lo = rb.BoneBoxMin[b * 3 + c];
                  const float hi = rb.BoneBoxMax[b * 3 + c];
                  if (!(lo < hi)) continue;
                  float cur = 0.0f;
                  std::memcpy(&cur, slot + 0x10 + c * 4, 4);
                  float v = std::fabs(lo) > cur ? std::fabs(lo) : cur;
                  if (v < std::fabs(hi)) v = std::fabs(hi);
                  std::memcpy(slot + 0x10 + c * 4, &v, 4);
                }
              }
            }
          }
          if (bound_passes > 0 && mesh_queue != nullptr &&
              mesh_id < ctx.Meshes.size()) {
            const OldMeshEntry &mesh_entry = ctx.Meshes[mesh_id];
            if (!mesh_entry.Children.empty()) {
              granny::LoggerWrite(
                  "MATERIALIZE binding=%u meshId=%u passes=%u bones=%u "
                  "children=%zu weightVerts=%u",
                  i, mesh_id, bound_passes,
                  form.RenderBindings[i].BoneCount, mesh_entry.Children.size(),
                  mesh_entry.WeightVertexCount);
              granny::MaterializeMesh(*mesh_queue, model, mesh_entry,
                                      ctx.Entries[entry_idx].RenderPasses, i,
                                      form.RenderBindings[i].BoneCount,
                                      model_slot_indices,
                                      bone_names);
            }
          }
        }
        model->RenderCount = render_count;
      }
    }
  }

  granny::LoggerWrite("MATERIALIZE_TEXTURES textures=%zu", ctx.Textures.size());
  MaterializeTextureSlots(ctx, model);
  granny::LoggerWrite("PARSE_MODEL EXIT processed=%d meshes=%u slots=%u",
                      (int)processed, model ? model->MeshCount : 0u,
                      model ? model->SlotCount : 0u);

  if (ctx.HasToolCS) {
    std::memcpy(model->ToolPosition, ctx.ToolPosition, 12);
    std::memcpy(model->ToolMatrix, ctx.ToolMatrix, 36);
  }
  return processed;
}

/** @copydoc OldBuildObjectContext */

} // namespace granny
