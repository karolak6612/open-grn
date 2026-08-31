/**
 * @file old_model_parser.cpp
 * @brief Old-format GRN model chunk and type system parsing implementations.
 */
#include "old_model_parser.h"
#include "granny_string.h"
#include "logger.h"
#include <cstring>
#include <vector>

namespace granny {

// ---------------------------------------------------------------------------
// Types (0xCA5E0F03 -> 0x0F00 -> 0x0F05 -> 0x0F01 -> 0x0F06 -> 0x0F02).
// ---------------------------------------------------------------------------

/**
 * @brief Parses a 0x0F01 member chunk.
 *
 * Reads the member name-id and collects value name-ids from 0x0F06/0x0F02
 * sub-chunks.
 *
 * @param member The output member to populate.
 * @param stream The stream positioned on the 0x0F01 chunk.
 */
void ParseMember(OldMember &member, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0F01u) {
    return;
  }
  const uint8_t *data = OldData(stream);
  if (data == nullptr) {
    return;
  }
  std::memcpy(&member.NameId, data, 4);
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == 0xCA5E0F06u) {
      const uint32_t vcount = OldSubStreamCount(sub);
      member.ValueNameIds.resize(vcount);
      OldStream values = OldSubStream(sub);
      size_t v = 0;
      while (OldHasMore(values)) {
        if (OldTag(values) == 0xCA5E0F02u) {
          const uint8_t *vdata = OldData(values);
          if (vdata != nullptr && v < vcount) {
            std::memcpy(&member.ValueNameIds[v], vdata + 4, 4);
            v++;
          }
        }
        OldAdvance(values);
      }
    }
    OldAdvance(sub);
  }
}

/**
 * @brief Parses a 0x0F00 type chunk.
 *
 * Reads the type name-id and collects members from the 0x0F05 container.
 *
 * @param type The output type to populate.
 * @param stream The stream positioned on the 0x0F00 chunk.
 */
void ParseType(OldType &type, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0F00u) {
    return;
  }
  const uint8_t *data = OldData(stream);
  if (data == nullptr) {
    return;
  }
  std::memcpy(&type.NameId, data, 4);
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == 0xCA5E0F05u) {
      const uint32_t mcount = OldSubStreamCount(sub);
      type.Members.resize(mcount);
      OldStream members = OldSubStream(sub);
      size_t m = 0;
      while (OldHasMore(members)) {
        if (m < mcount) {
          ParseMember(type.Members[m], members);
          m++;
        }
        OldAdvance(members);
      }
    }
    OldAdvance(sub);
  }
}

// ---------------------------------------------------------------------------
// Objects (0xCA5E0B01 -> 0x0B00 -> 0x0F04).
// ---------------------------------------------------------------------------

/**
 * @brief Parses a 0x0B00 object chunk.
 *
 * Reads the type-id array from the 0x0F04 sub-chunk.
 *
 * @param object The output object to populate.
 * @param stream The stream positioned on the 0x0B00 chunk.
 */
void ParseObject(OldObject &object, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0B00u) {
    return;
  }
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == 0xCA5E0F04u) {
      const uint8_t *data = OldData(sub);
      const uint32_t span = OldChunkSpan(sub);
      if (data == nullptr || span > 0x1000000u) {
        break;
      }
      object.TypeIds.resize(span / 4);
      if (!object.TypeIds.empty()) {
        std::memcpy(object.TypeIds.data(), data,
                    object.TypeIds.size() * sizeof(uint32_t));
      }
    }
    OldAdvance(sub);
  }
}

/**
 * @brief Parses a 0x0D00 material entry (8 bytes).
 *
 * The 0x0D00 chunk's sub-stream 0x0D02/0x0D03 children fill the data
 * pointers for the chan4 triple source and the textured presence flag.
 *
 * @param entry The output material entry to populate.
 * @param stream The stream positioned on the 0x0D00 chunk.
 */
void ParseMaterialEntry(OldMaterialEntry &entry, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0D00u) {
    return;
  }
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    const uint32_t tag = OldTag(sub);
    const uint8_t *data = OldData(sub);
    if (tag == 0xCA5E0D02u && data != nullptr) {
      entry.Data0Ptr = reinterpret_cast<uint32_t>(data);
    } else if (tag == 0xCA5E0D03u && data != nullptr) {
      entry.Data3Ptr = reinterpret_cast<uint32_t>(data);
    }
    OldAdvance(sub);
  }
}

// ---------------------------------------------------------------------------
// Bones (0xCA5E0507 -> 0x0505 -> 0x0508 -> 0x0506).
// ---------------------------------------------------------------------------

/**
 * @brief Parses a bone-list skeleton chunk.
 *
 * Reads the bone entries from the 0x0508/0x0506 nested containers.
 *
 * @param list The output bone list to populate.
 * @param stream The stream positioned on the 0x0505 chunk.
 */
void ParseBoneList(OldBoneList &list, OldStream &stream) {
  if (OldTag(stream) != kChunkSkeleton) {
    return;
  }
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == kChunkBoneList) {
      const uint32_t bcount = OldSubStreamCount(sub);
      list.Bones.resize(bcount);
      OldStream bones = OldSubStream(sub);
      size_t b = 0;
      while (OldHasMore(bones)) {
        if (OldTag(bones) == kChunkBone) {
          const uint8_t *data = OldData(bones);
          if (data != nullptr && b < bcount) {
            OldBone &bone = list.Bones[b];
            b++;
            std::memcpy(&bone.Parent, data, 4);
            std::memcpy(bone.Position, data + 4, 12);
            std::memcpy(bone.Quaternion, data + 0x10, 16);
            std::memcpy(bone.Matrix, data + 0x20, 36);
          }
        }
        OldAdvance(bones);
      }
    }
    OldAdvance(sub);
  }
}

// ---------------------------------------------------------------------------
// Forms (0xCA5E0C01 -> 0x0C00 -> 0x0C07 -> 0x0C08 -> 0x0C02, and the
// render bindings 0x0C00 -> 0x0C06 -> 0x0C03).
// ---------------------------------------------------------------------------

/**
 * @brief Parses a 0x0C03 render-binding chunk.
 *
 * The mesh id is data[0]; the 0x0C09/0x0C0A sub-chunks provide the
 * bone-reference array (count only needed here).
 *
 * @param binding The output render binding to populate.
 * @param stream The stream positioned on the 0x0C03 chunk.
 */
void ParseRenderBinding(OldRenderBinding &binding, OldStream &stream) {
  binding.BoneCount = 0;
  if (OldTag(stream) != 0xCA5E0C03u) {
    return;
  }
  const uint8_t *data = OldData(stream);
  if (data != nullptr) {
    std::memcpy(&binding.MeshId, data, 4);
  }
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == 0xCA5E0C09u) {
      OldStream bones = OldSubStream(sub);
      while (OldHasMore(bones)) {
        binding.BoneCount++;
        const uint8_t *bone_data = OldData(bones);
        uint32_t bone_index = 0;
        if (bone_data != nullptr) {
          std::memcpy(&bone_index, bone_data, 4);
        }
        binding.BoneIndices.push_back(bone_index);
        // The rest of the 0x0C0A record is the bone's bounding volume. It is
        // the ONLY source for the slot's +0x0C / +0x10 extents, and without it
        // GrannyGetBoneTreeState reports a zero radius and a degenerate box -
        // which makes a consumer that culls on those drop the whole model.
        float radius = 0.0f;
        float box_min[3] = {0.0f, 0.0f, 0.0f};
        float box_max[3] = {0.0f, 0.0f, 0.0f};
        if (bone_data != nullptr && OldChunkSpan(bones) >= 0x20u) {
          std::memcpy(&radius, bone_data + 4, 4);
          std::memcpy(box_min, bone_data + 8, 12);
          std::memcpy(box_max, bone_data + 0x14, 12);
        }
        if (binding.BoneIndices.size() == 1) {
          granny::LoggerWrite("BINDING meshId=%u firstBoneIdx=%u span=%u",
                              binding.MeshId, bone_index, OldChunkSpan(bones));
        }
        binding.BoneRadius.push_back(radius);
        binding.BoneBoxMin.insert(binding.BoneBoxMin.end(), box_min, box_min + 3);
        binding.BoneBoxMax.insert(binding.BoneBoxMax.end(), box_max, box_max + 3);
        OldAdvance(bones);
      }
    }
    OldAdvance(sub);
  }
}

/**
 * @brief Parses a 0x0C08 form sub-object chunk.
 *
 * Captures the raw data pointer and the bone-to-object mapping from
 * the 0x0C02 sub-chunk.
 *
 * @param sub_entry The output form sub-object to populate.
 * @param stream The stream positioned on the 0x0C08 chunk.
 */
void ParseFormSub(OldFormSub &sub_entry, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0C08u) {
    return;
  }
  sub_entry.Data = OldData(stream);
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    const uint32_t tag = OldTag(sub);
    if (tag == 0xCA5E0C02u) {
      const uint8_t *data = OldData(sub);
      const uint32_t span = OldChunkSpan(sub);
      if (data != nullptr && span <= 0x1000000u) {
        sub_entry.ObjectMap.resize(span / 4);
        if (!sub_entry.ObjectMap.empty()) {
          std::memcpy(sub_entry.ObjectMap.data(), data,
                      sub_entry.ObjectMap.size() * sizeof(uint32_t));
        }
      }
    }
    OldAdvance(sub);
  }
}

/**
 * @brief Parses a 0x0C00 form entry chunk.
 *
 * Collects sub-objects from 0x0C07 and render bindings from 0x0C06.
 *
 * @param form The output form to populate.
 * @param stream The stream positioned on the 0x0C00 chunk.
 */
void ParseForm(OldForm &form, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0C00u) {
    return;
  }
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == 0xCA5E0C07u) {
      const uint32_t scount = OldSubStreamCount(sub);
      form.Subs.resize(scount);
      OldStream subs = OldSubStream(sub);
      size_t i = 0;
      while (OldHasMore(subs)) {
        if (i < scount) {
          ParseFormSub(form.Subs[i], subs);
          i++;
        }
        OldAdvance(subs);
      }
    }
    if (OldTag(sub) == 0xCA5E0C06u) {
      const uint32_t bcount = OldSubStreamCount(sub);
      form.RenderBindings.resize(bcount);
      OldStream binds = OldSubStream(sub);
      size_t i = 0;
      while (OldHasMore(binds)) {
        if (i < bcount) {
          ParseRenderBinding(form.RenderBindings[i], binds);
          i++;
        }
        OldAdvance(binds);
      }
    }
    OldAdvance(sub);
  }
}

// ---------------------------------------------------------------------------
// Entries (0xCA5E0E01 -> 0x0E00).
// ---------------------------------------------------------------------------

/**
 * @brief Parses a 0x0E02 render-pass chunk.
 *
 * The sub-object index and material id are the pass's own raw data[0]/data[1].
 * The 0x0E03 children feed the quad stride; the 0x0E06 data drives
 * polygon emission.
 *
 * @param pass The output render pass to populate.
 * @param stream The stream positioned on the 0x0E02 chunk.
 */
void ParseRenderPass(OldRenderPass &pass, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0E02u) {
    return;
  }
  const uint8_t *data = OldData(stream);
  if (data != nullptr) {
    std::memcpy(&pass.SubObjectIndex, data, 4);
    std::memcpy(&pass.MaterialId, data + 4, 4);
  }
  uint32_t data_less_children = 0;
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    const uint32_t tag = OldTag(sub);
    if (tag == 0xCA5E0E03u) {
      OldStream children = OldSubStream(sub);
      while (OldHasMore(children)) {
        const uint32_t ctag = OldTag(children);
        if (ctag == 0xCA5E0E04u ||
            (ctag == 0xCA5E0E05u && OldChunkSpan(children) == 0)) {
          data_less_children++;
        }
        OldAdvance(children);
      }
    } else if (tag == 0xCA5E0E06u) {
      const uint8_t *e06 = OldData(sub);
      if (e06 != nullptr) {
        std::memcpy(&pass.PolygonCount, e06, 4);
        pass.QuadData = e06 + 4;
      }
    }
    OldAdvance(sub);
  }
  pass.QuadStride = 1 + data_less_children * 3;
}

/**
 * @brief Parses a 0x0E00 model-entry chunk.
 *
 * Captures raw data and collects render passes from the 0x0E07 container.
 *
 * @param entry The output model entry to populate.
 * @param stream The stream positioned on the 0x0E00 chunk.
 */
void ParseEntry(OldModelEntry &entry, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0E00u) {
    return;
  }
  entry.Data = OldData(stream);
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    if (OldTag(sub) == 0xCA5E0E07u) {
      const uint32_t pcount = OldSubStreamCount(sub);
      entry.RenderPasses.resize(pcount);
      OldStream passes = OldSubStream(sub);
      size_t i = 0;
      while (OldHasMore(passes)) {
        if (i < pcount) {
          ParseRenderPass(entry.RenderPasses[i], passes);
          i++;
        }
        OldAdvance(passes);
      }
    }
    OldAdvance(sub);
  }
}

// ---------------------------------------------------------------------------
// String section (0xCA5E0102): the file-info block + the tool CS.
// ---------------------------------------------------------------------------

/**
 * @brief Parses the tool coordinate system from a 0xCA5E1001 container.
 *
 * Reads the 0xCA5E1002 sub-chunk's position and matrix data into
 * the context's tool CS fields.
 *
 * @param container The stream positioned on the 0xCA5E1001 chunk.
 * @param ctx The context to receive the tool coordinate system.
 */
void ParseToolCoordinateSystem(OldStream &container, OldContext &ctx) {
  OldStream file_data = OldSubStream(container);
  while (OldHasMore(file_data)) {
    if (OldTag(file_data) == 0xCA5E1002u) {
      const uint8_t *data = OldData(file_data);
      if (data != nullptr) {
        std::memcpy(ctx.ToolPosition, data, 12);
        std::memcpy(ctx.ToolMatrix, data + 12, 36);
        ctx.HasToolCS = true;
      }
    }
    OldAdvance(file_data);
  }
}

/**
 * @brief Parses the file-info header block from a string section.
 *
 * Walks the 0xCA5E1003 header container to extract the tool coordinate
 * system.
 *
 * @param stream The section stream.
 * @param ctx The context to receive parsed data.
 * @return True if a header container was found.
 */
bool ParseFileInfo(OldStream &stream, OldContext &ctx) {
  bool saw_header = false;
  while (OldHasMore(stream)) {
    const uint32_t chunk = OldTag(stream);
    if (chunk == kChunkHeaderContainer) {
      OldStream sub = OldSubStream(stream);
      while (OldHasMore(sub)) {
        const uint32_t tag = OldTag(sub);
        if (tag == 0xCA5E1001u) {
          ParseToolCoordinateSystem(sub, ctx);
          saw_header = true;
        }
        OldAdvance(sub);
      }
    }
    OldAdvance(stream);
  }
  return saw_header;
}

// ---------------------------------------------------------------------------
// Model parsing and hierarchy construction.
// ---------------------------------------------------------------------------

const char *kTypeName = "__Standard";
const char *kMemberObjectName = "__ObjectName";
const char *kMemberFileName = "__FileName";
const char *kMemberDescription = "__Description";

/**
 * @brief Case-sensitive string comparison (NULL-safe).
 * @param actual The string to compare (may be nullptr).
 * @param expected The expected string.
 * @return True if the strings match.
 */
bool NameEquals(const char *actual, const char *expected) {
  if (actual == nullptr) {
    actual = "";
  }
  return std::strcmp(actual, expected) == 0;
}

/**
 * @brief Resolves a string-table entry by id.
 * @param ctx The old-format parse context.
 * @param id The string-table index.
 * @return The string pointer, or empty string if out of range.
 */
const char *LookupString(const OldContext &ctx, uint32_t id) {
  if (id < ctx.Strings.StringCount) {
    return ctx.Strings.StringPtrs[id];
  }
  return "";
}

/**
 * @brief Resolves a member value from an object's __Standard type.
 *
 * Walks the object's type-ids, finds the first __Standard type,
 * and returns the first matching member's first value.
 *
 * @param ctx The old-format parse context.
 * @param object_id The object index.
 * @param member_name The member name to look up.
 * @return The resolved string, or nullptr if not found.
 */
const char *ResolveMemberValue(const OldContext &ctx, uint32_t object_id,
                               const char *member_name) {
  if (object_id >= ctx.Objects.size()) {
    return nullptr;
  }
  const OldObject &object = ctx.Objects[object_id];
  for (uint32_t type_id : object.TypeIds) {
    if (type_id == 0 || type_id >= ctx.Types.size()) {
      continue;
    }
    const OldType &type = ctx.Types[type_id];
    if (!NameEquals(LookupString(ctx, type.NameId), kTypeName)) {
      continue;
    }
    for (const OldMember &member : type.Members) {
      if (!NameEquals(LookupString(ctx, member.NameId), member_name)) {
        continue;
      }
      if (!member.ValueNameIds.empty()) {
        return LookupString(ctx, member.ValueNameIds[0]);
      }
      return "";
    }
  }
  return nullptr;
}

/**
 * @brief Stores a retained copy of a name into a slot string.
 *
 * Releases the old value; NULL becomes an empty string.
 *
 * @param slot_string_slot Pointer to the GrannyString* slot.
 * @param name The name to store (may be nullptr).
 */

bool OldBuildObjectContext(FileLocation &loc, OldContext &ctx) {
  bool processed = false;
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
      default:
        break;
      }
      OldAdvance(stream);
    }
    processed = true;
  }
  return processed;
}

/**
 * @brief Resolves a member value from a DataExtension entry.
 *
 * The 0xCA5E0F03 container stores DataExtension entries; 0xCA5E0F04
 * values are 1-based DataExtension references (not type ids).
 *
 * @param ctx The old-format parse context.
 * @param type_id The DataExtension reference id.
 * @param member_name The member name to look up.
 * @return The resolved string, or nullptr if not found.
 */
const char *ResolveTypeMemberValue(const OldContext &ctx, uint32_t type_id,
                                   const char *member_name) {
  if (type_id == 0 || type_id >= ctx.Types.size()) {
    return nullptr;
  }
  const OldType &type = ctx.Types[type_id];
  if (!NameEquals(LookupString(ctx, type.NameId), kTypeName)) {
    return nullptr;
  }
  for (const OldMember &member : type.Members) {
    if (!NameEquals(LookupString(ctx, member.NameId), member_name)) {
      continue;
    }
    return member.ValueNameIds.empty()
               ? ""
               : LookupString(ctx, member.ValueNameIds[0]);
  }
  return nullptr;
}

/** @copydoc OldResolveDataExtensionName */
const char *OldResolveDataExtensionName(const OldContext &ctx, uint32_t id) {
  return ResolveTypeMemberValue(ctx, id, kMemberObjectName);
}

/** @copydoc OldResolveDataExtensionFileName */
const char *OldResolveDataExtensionFileName(const OldContext &ctx, uint32_t id) {
  return ResolveTypeMemberValue(ctx, id, kMemberFileName);
}

/** @copydoc OldResolveDataExtensionDescription */
const char *OldResolveDataExtensionDescription(const OldContext &ctx,
                                               uint32_t id) {
  return ResolveTypeMemberValue(ctx, id, kMemberDescription);
}

/** @copydoc OldResolveObjectName */
const char *OldResolveObjectName(const OldContext &ctx, uint32_t object_id) {
  return ResolveMemberValue(ctx, object_id, kMemberObjectName);
}

/** @copydoc OldResolveObjectFileName */
const char *OldResolveObjectFileName(const OldContext &ctx,
                                     uint32_t object_id) {
  return ResolveMemberValue(ctx, object_id, kMemberFileName);
}

/** @copydoc OldResolveObjectDescription */
const char *OldResolveObjectDescription(const OldContext &ctx,
                                        uint32_t object_id) {
  return ResolveMemberValue(ctx, object_id, kMemberDescription);
}

} // namespace granny
