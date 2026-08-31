/**
 * @file old_model.h
 * @brief Old-format legacy model parsing structures and functions.
 *
 * Provides container families (types, objects, bones, forms, entries)
 * and the model build with bone name resolution via the object-member
 * chain. The render-pass count (form/entry render bindings + materials
 * bounds) and full mesh geometry are handled separately.
 */

#ifndef GRANNY_RUNTIME_OLD_MODEL_H
#define GRANNY_RUNTIME_OLD_MODEL_H

#include <cstdint>
#include <vector>

#include "file_location.h"
#include "mesh_geometry.h"
#include "model.h"
#include "old_texture.h"

namespace granny {

/**
 * @brief One 0x0F01 member of a 0x0F00 type.
 *
 * Holds a name-id and a list of value name-ids.
 */
struct OldMember {
  uint32_t NameId; ///< String-table index for the member name.
  std::vector<uint32_t> ValueNameIds; ///< String-table indices for member values.
};

/**
 * @brief One 0x0F00 type entry.
 *
 * Contains a name-id and a list of member definitions.
 */
struct OldType {
  uint32_t NameId; ///< String-table index for the type name.
  std::vector<OldMember> Members; ///< Members belonging to this type.
};

/**
 * @brief One 0x0B00 object entry.
 *
 * The 0x0F04 type-id array identifies which types this object implements.
 */
struct OldObject {
  std::vector<uint32_t> TypeIds; ///< Type-id references for this object.
};

/**
 * @brief One 0x0506 bone entry.
 *
 * Contains parent index, local position, orientation quaternion,
 * and the 3x3 rotation matrix.
 */
struct OldBone {
  uint32_t Parent; ///< Parent bone index (self for root).
  float Position[3]; ///< Local position (x, y, z).
  float Quaternion[4]; ///< Orientation quaternion (x, y, z, w).
  float Matrix[9]; ///< 3x3 rotation matrix (row-major).
};

/**
 * @brief The 0x0507 -> 0505 -> 0508 -> 0506 bones nest (one entry).
 */
struct OldBoneList {
  std::vector<OldBone> Bones; ///< The bones in this skeleton.
};

/**
 * @brief One 0x0C08 form sub-object.
 *
 * Contains raw data and the bone-to-object mapping.
 */
struct OldFormSub {
  const uint8_t *Data; ///< Raw sub-object data pointer.
  std::vector<uint32_t> ObjectMap; ///< Bone-to-object-id mapping.
};

/**
 * @brief One 0x0C06 render binding (a 0x0C03-tagged entry).
 *
 * The mesh id is the 0x0C03 chunk's data[0]. The bone-reference count
 * feeds the materialized mesh's "unskinned" predicate.
 */
struct OldRenderBinding {
  uint32_t MeshId; ///< Mesh id from the 0x0C03 chunk.
  /// The 0x0C09 bone-reference count (fewer than 2 = "unskinned").
  uint32_t BoneCount;
  /// Per-mesh skin bone-index list (each is a slot index).
  std::vector<uint32_t> BoneIndices;
  // Per-bone-reference bounding data from 0x0C0A records.
  // Feeds bone slot +0x0C scalar extent and +0x10 per-axis bounding extents reported
  // by GrannyGetBoneTreeState.
  std::vector<float> BoneRadius;   ///< One per bone reference (0 when absent).
  std::vector<float> BoneBoxMin;   ///< 3 floats per bone reference.
  std::vector<float> BoneBoxMax;   ///< 3 floats per bone reference.
};

/**
 * @brief One 0x0C00 form entry.
 *
 * Contains sub-objects (bones) and render bindings (mesh ids).
 */
struct OldForm {
  std::vector<OldFormSub> Subs; ///< Sub-objects belonging to this form.
  std::vector<OldRenderBinding> RenderBindings; ///< Mesh render bindings.
};

/**
 * @brief One 0x0E02 render pass (from a model entry's 0x0E07 list).
 *
 * The bound sub-object index and material id are read from the chunk's
 * raw data. The 0x0E06 polygon data drives per-pass polygon emission.
 */
struct OldRenderPass {
  uint32_t SubObjectIndex; ///< Index into the form's sub-objects.
  uint32_t MaterialId; ///< Material index for this pass.
  uint32_t PolygonCount = 0;   ///< 0x0E06 data[0]: polygon count.
  const uint8_t *QuadData = nullptr; ///< 0x0E06 data + 4: quad stream.
  uint32_t QuadStride = 0;     ///< Stride in dwords per polygon.
  uint32_t TextureBinding = 0; ///< 0x0D03 DATA POINTER (TEXTURED flag).
  uint32_t TextureTriple = 0;  ///< 0x0D02 DATA POINTER (chan4 source).
  /// Texture slot key (binding[1] - 1), UINT32_MAX when binding absent.
  uint32_t TextureKey = UINT32_MAX;
};

/**
 * @brief One 0x0E00 model entry.
 *
 * data[0] is the form index; contains the 0x0E07 render-pass list.
 */
struct OldModelEntry {
  const uint8_t *Data; ///< Raw entry data (data[0] = form index).
  std::vector<OldRenderPass> RenderPasses; ///< Render passes for this entry.
};

/**
 * @brief One 0x0D01 material entry (8 bytes).
 *
 * The 0x0D02 data = the texture's Format/triple block (chan4 source);
 * the 0x0D03 PRESENCE = the textured flag.
 */
struct OldMaterialEntry {
  uint32_t Data0Ptr; ///< 0x0D02 data pointer (0 = absent).
  uint32_t Data3Ptr; ///< 0x0D03 data pointer (0 = absent).
};

/**
 * @brief The old-format parse context.
 *
 * All vectors keep a zeroed sentinel at index 0 (the standard's
 * append-1 pattern: container handlers fill entries [1..count)).
 */
struct OldContext {
  SectionContext Strings;             ///< The model section's 0200 table.
  std::vector<OldType> Types;         ///< Types indexed by type id.
  std::vector<OldObject> Objects;     ///< Objects indexed by object id.
  std::vector<OldBoneList> Bones;     ///< Bone lists indexed by bones id.
  std::vector<OldForm> Forms;         ///< Forms indexed by form id.
  std::vector<OldModelEntry> Entries; ///< Entries indexed by entry id.
  float ToolPosition[3]; ///< Tool coordinate system position.
  float ToolMatrix[9]; ///< Tool coordinate system rotation matrix.
  bool HasToolCS; ///< True if tool coordinate system was found.
  /// Mesh container entry count (bounds-only).
  uint32_t MeshContainerCount = 0;
  /// Material container entry count (bounds-only).
  uint32_t MaterialContainerCount = 0;
  /// Material entries indexed by material id (sentinel at index 0).
  std::vector<OldMaterialEntry> Materials;
  /// Mesh container entries indexed by mesh id (sentinel at index 0).
  std::vector<OldMeshEntry> Meshes;
  /// Texture section entries indexed by texture id.
  std::vector<OldTextureEntry> Textures;
};

/**
 * @brief Parses old-format sections and builds the model.
 *
 * Parses the 0102 strings + 0103 object sections into the context
 * and builds the model: bone transforms, object-member names, and
 * per-binding mesh materialization into the model's mesh vector and
 * session mesh queue.
 *
 * @param loc The file location to parse from.
 * @param model The model to populate.
 * @param ctx The old-format parse context to fill.
 * @param mesh_queue The mesh queue for materialized meshes.
 * @return True when at least one section was processed.
 */
bool OldParseModel(FileLocation &loc, Model *model, OldContext &ctx,
                   MeshQueue *mesh_queue);

/**
 * @brief Builds only the STRINGS/TYPES/OBJECTS containers from a section.
 *
 * Subset of OldParseModel's dispatch - matches the animation
 * context mask, which does not consume bones/forms/meshes/materials/textures.
 * Used to resolve animation channelId -> bone name.
 *
 * @param loc The file location to parse from.
 * @param ctx The old-format parse context to fill.
 * @return True if at least one section was processed.
 */
bool OldBuildObjectContext(FileLocation &loc, OldContext &ctx);

/**
 * @brief Resolves a DataExtension member value by type-id.
 *
 * The 0xCA5E0F03 container is the DataExtension section; a 0xCA5E0F04
 * value is a 1-based DataExtension REFERENCE. Textures reference their
 * name/filename this way, without going through an object.
 *
 * @param ctx The old-format parse context.
 * @param id The DataExtension reference id.
 * @return The resolved string, or nullptr if unresolvable.
 */
const char *OldResolveDataExtensionName(const OldContext &ctx, uint32_t id);

/**
 * @brief Resolves a DataExtension file-name by type-id.
 * @param ctx The old-format parse context.
 * @param id The DataExtension reference id.
 * @return The resolved string, or nullptr if unresolvable.
 */
const char *OldResolveDataExtensionFileName(const OldContext &ctx, uint32_t id);

/**
 * @brief Resolves a DataExtension description by type-id.
 * @param ctx The old-format parse context.
 * @param id The DataExtension reference id.
 * @return The resolved string, or nullptr if unresolvable.
 */
const char *OldResolveDataExtensionDescription(const OldContext &ctx, uint32_t id);

/**
 * @brief Resolves an object's __ObjectName member value.
 * @param ctx The old-format parse context.
 * @param object_id The object index.
 * @return The resolved name string, or nullptr if unresolvable.
 */
const char *OldResolveObjectName(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves an object's __FileName member value.
 * @param ctx The old-format parse context.
 * @param object_id The object index.
 * @return The resolved filename string, or nullptr if unresolvable.
 */
const char *OldResolveObjectFileName(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves an object's __Description member value.
 * @param ctx The old-format parse context.
 * @param object_id The object index.
 * @return The resolved description string, or nullptr if unresolvable.
 */
const char *OldResolveObjectDescription(const OldContext &ctx,
                                        uint32_t object_id);

} // namespace granny

#endif /* GRANNY_RUNTIME_OLD_MODEL_H */
