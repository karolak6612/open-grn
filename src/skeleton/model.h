/**
 * @file model.h
 * @brief Model object, bone hierarchy, mesh binding, and equipment wearing management.
 */
#ifndef GRANNY_RUNTIME_MODEL_H
#define GRANNY_RUNTIME_MODEL_H

#include <cstdint>
#include <cstddef>
#include <vector>

#include "granny_string.h"

namespace granny {

/**
 * @struct Model
 * @brief 0xAC-byte (0xB0 padded) model object materialized from file parsing.
 *
 * Only fields touched by implemented parse paths are populated: file-info
 * strings at +0/+4/+8, the 300-byte model-slot vector at +0x10/+0x14/+0x18,
 * and the mesh vector at +0x60/+0x64/+0x68.
 */
struct Session;
struct MaterializedMesh;

struct Model {
  GrannyString *Name;        ///< +0x00, first file-info string.
  GrannyString *FileName;    ///< +0x04, second file-info string.
  GrannyString *ExtendedName;///< +0x08, third file-info string.
  uint32_t RootSlotIndex;    ///< +0x0C, cached root-bone slot index (computed at load).
  uint32_t SlotCount;        ///< +0x10, number of 300-byte model slots.
  uint32_t SlotCapacity;     ///< +0x14, current slot vector capacity.
  uint8_t *Slots;            ///< +0x18, heap-allocated 300-byte model slots.
  float Position[3];         ///< +0x1C, base sequence position.
  float Orientation[4];      ///< +0x28, base sequence orientation quaternion.
  float Matrix[9];           ///< +0x38, base sequence orientation/scale 3x3 matrix.
  uint32_t RenderCount;      ///< +0x5C, old-format render-pass/material-bound mesh count.
  uint32_t MeshCount;        ///< +0x60, number of mesh entries.
  uint32_t MeshCapacity;     ///< +0x64, mesh entry vector capacity.
  uint8_t *Meshes;           ///< +0x68, heap-allocated 0x30-byte mesh entries.
  uint8_t Enabled;           ///< +0x6C, sequence enabled flag (default 1).
  uint8_t Accumulating;      ///< +0x6D, sequence accumulating flag (default 1).
  uint16_t MaterialSlotCount; ///< +0x6E, Number of material texture slots.
  uint8_t *WearNext;         ///< +0x70, wearing list (self-ref when empty).
  Model *ParentModel;        ///< +0x74, parent model when attached (nullptr when unattached).

  /** Per-material texture cookie/flag slot (the W object).
   *
   *  Stores format fields and the texture cookie/flag written by
   *  UnlockRenderingStateTexture. Multiple render passes that share the same
   *  material id share the same slot.
   */
  struct MaterialTexSlot {
    uint32_t MaterialId;     ///< Material identifier.
    uint32_t Format0;        ///< W+0xC, fill tx[5] masked.
    uint32_t Format1;        ///< W+0x10, fill tx[6].
    uint32_t Format13;       ///< W+0x40, polygon-mode block.
    uint8_t HasTextureSet;   ///< W+0x60, non-zero selects format-match branch.
    uint32_t Cookie;         ///< W+0x64, texture cookie.
    uint8_t Flag;            ///< W+0x68, texture flag.
  };
  MaterialTexSlot *MaterialSlots; ///< +0x78, heap-allocated material slot table.
  float ToolPosition[3];     ///< +0x7C, tool coordinate-system position (zeroed).
  float ToolMatrix[9];       ///< +0x88, tool coordinate-system 3x3 matrix (identity).
  /**
   * @brief Frame stamp for the once-per-frame hierarchy recompute.
   *
   * Tested against the global frame counter in SequenceUpdate  so a model
   * bone hierarchy is recomputed at most once per frame.
   */
  uint32_t UpdateStamp;
};

// Model internal structure layout size assertion:
static_assert(sizeof(Model) == 0xB0, "Model struct is 0xB0 bytes");
static_assert(offsetof(Model, ToolMatrix) == 0x88, "recovered layout intact");
constexpr size_t kModelSlotSize = 300;
static_assert(kModelSlotSize == 300, "Model slot is 300 bytes");

/** Creates a zero-initialized model.  Returns nullptr on OOM. */
Model *ModelCreate();

/** Begins a new update frame: the next ModelRecomputeHierarchyForFrame call
 *  per model will do work, later ones in the same frame will not. */
void ModelBeginUpdateFrame();

/** Recomputes @p model's hierarchy at most once per update frame, and only
 *  when it is enabled - the two guards SequenceUpdate  applies. */
void ModelRecomputeHierarchyForFrame(Model *model);

/** Recomputes only this model's own slots, no parent walk, no guards. */
void ModelRecomputeSlotsOnly(Model *model);

/** Releases a model and all owned resources (strings, slots, meshes). */
void ModelRelease(Model *model);

/** Sets a file-info string slot, releasing the previous value.
 *  @param model  Target model.
 *  @param slot   Slot index (0 = Name, 1 = FileName, else ExtendedName).
 *  @param str    New string to store (takes ownership).
 */
void ModelSetInfoString(Model *model, uint32_t slot, GrannyString *str);

/** Ensures the slot vector holds at least @p count slots, zeroing new tails.
 *  @return true on success, false on allocation failure.
 */
bool ModelEnsureSlots(Model *model, uint32_t count);

/** Returns the bone count (equal to the model slot count). */
uint32_t ModelBoneCount(const Model *model);

/** Computes the world transform for a bone by walking the parent chain.
 *  @param model      Source model.
 *  @param bone_index Index of the bone slot to evaluate.
 *  @param world      Output 16-float transform (position[3], quat[4], matrix[9]).
 */
void ModelComputeBoneWorldTransform(const Model *model, uint32_t bone_index,
                                    float world[16]);

/** Recomputes all bone slot world transforms in the hierarchy. */
void ModelRecomputeHierarchy(Model *model);

/** Finds a bone by slot name (case-sensitive).
 *  @param model    Source model.
 *  @param name     Slot name to search for.
 *  @param out_index Receives the matching index on success.
 *  @return true if found, false otherwise (out_index untouched).
 */
bool ModelFindBoneByName(const Model *model, const char *name,
                         uint32_t &out_index);

/** Appends @p worn to the model's wearing list.
 *  @return false on allocation failure.
 */
bool ModelWear(Model *model, Model *worn);

/** Returns @p model's wearer-relative bone slot table for @p mesh, or nullptr
 *  when the model is not worn.
 *
 *  Callers that resolve bones against a wearer's skeleton must use this in
 *  place of the mesh's own BoneSlotIndices, which stay in the mesh's own
 *  slot space for the whole life of the model.
 */
const std::vector<uint32_t> *ModelWearBoneSlots(const Model *model,
                                                const MaterializedMesh *mesh);

/** Removes @p worn from the model's wearing list.
 *  @return true if found and removed, false otherwise.
 */
bool ModelStopWearing(Model *worn);

/** Unlinks any worn or attached references to target from other models in session. */
void ModelUnlinkReferences(Session *session, Model *target);

/** Attaches a bone of @p moved to a bone of @p parentModel.
 *
 *  Computes the dof-masked inverse of @p movedBone's world transform,
 *  publishes the result to the root slot and model post-transform, grafts
 *  the root parent pointer, and recomposes the local-copy world.
 *
 *  @param moved       Model being attached.
 *  @param parentModel Model being attached to.
 *  @param movedBone   Bone index in @p moved.
 *  @param parentBone  Bone index in @p parentModel.
 *  @param dof         9-bit channel mask controlling which axes are transferred.
 */
void ModelAttachSequenceOnto(Model *moved, const Model *parentModel,
                             uint32_t movedBone, uint32_t parentBone,
                             uint32_t dof);

/** Writes the sequence position (model +0x24). */
void ModelSetPosition(Model *model, const float position[3]);

/** Returns the sequence enabled flag (+0x6C, normalized to 0 or 1). */
uint32_t ModelGetEnabled(const Model *model);

/** Sets the sequence enabled flag (nonzero -> 1, zero -> 0). */
void ModelSetEnabled(Model *model, int enabled);

/** Returns the sequence accumulating flag (+0x6D, normalized to 0 or 1). */
uint32_t ModelGetAccumulating(const Model *model);

/** Sets the sequence accumulating flag (nonzero -> 1, zero -> 0). */
void ModelSetAccumulating(Model *model, int accumulating);

/** Writes the sequence orientation quaternion (model +0x28 and root slot +0xB8). */
void ModelSetOrientation(Model *model, const float quat[4]);

/** Returns true if the model has an active attach binding (model +0x74). */
bool ModelIsAttached(const Model *model);

/** Sets the attach/detach state (model +0x74). */
void ModelSetAttached(Model *model, bool attached);

/** Deep-copies a model (info strings, slots, meshes, material slots).
 *  @return New model on success, nullptr on OOM.
 */
Model *ModelCopy(const Model *source);

/** Finds or inserts a material texture slot by material id.
 *  @param model       Target model.
 *  @param material_id Material id to look up.
 *  @return Pointer to the slot, or nullptr on allocation failure.
 */
Model::MaterialTexSlot *ModelMaterialSlot(Model *model, uint32_t material_id);

} // namespace granny

#endif /* GRANNY_RUNTIME_MODEL_H */
