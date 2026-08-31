/** @file pose.h
 *  @brief Pose object and handle-node tagging.
 *
 *  Per-bone transforms are 64 bytes: { position[3]@0 (0,0,0),
 *  orientation[4]@0xC (0,0,0,1), scale-shear 3x3@0x1C (identity) }.
 */
#ifndef GRANNY_RUNTIME_POSE_H
#define GRANNY_RUNTIME_POSE_H

#include <cstdint>

namespace granny {

/** @brief Pose object holding per-bone transforms and names.
 *
 *  0x18 bytes, layout recovered from Pose_Ctor / Pose_Release / Pose_Free.
 */
struct Pose {
  int32_t RefCount;      ///< +0x00 Tagged-release reference counter.
  uint8_t Flags;         ///< +0x04 Pose flags (1 = relative mode).
  uint8_t Pad05[3];
  int32_t BoneCount;     ///< +0x08 Number of bones.
  uint32_t *BoneNames;   ///< +0x0C Array of BoneCount retained-string refs.
  int32_t TransformCount;///< +0x10 Number of transforms (usually equals BoneCount).
  float *Transforms;     ///< +0x14 BoneCount * 64 bytes of transform data.
};

static_assert(sizeof(Pose) == 0x18, "pose is 0x18 bytes");

/** @brief Creates a pose with the specified number of bones.
 *  @param bone_count Number of bones to allocate transforms for.
 *  @return Pointer to the new pose, or nullptr on allocation failure.
 */
Pose *PoseCreate(uint32_t bone_count);

/** @brief Tagged release — decrements refcount and frees at zero.
 *  @param pose Pointer to the pose to release (may be nullptr).
 */
void PoseRelease(Pose *pose);

/** @brief Returns the transform count (bone count) of the pose.
 *  @param pose Pointer to the pose.
 *  @return Number of transforms in the pose.
 */
int32_t PoseTransformCount(const Pose *pose);

/** @brief Stores a retained bone name at the given index.
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param name Null-terminated bone name string.
 *  @return true on success, false if index is out of range or allocation fails.
 */
bool PoseSetBoneName(Pose *pose, uint32_t index, const char *name);

/** @brief Finds the first bone matching the given name.
 *  @param pose Pointer to the pose.
 *  @param name Null-terminated name to search for.
 *  @param out_index Receives the index of the matching bone.
 *  @return true if found, false otherwise.
 */
bool PoseFindBoneByName(const Pose *pose, const char *name,
                        uint32_t &out_index);

/** @brief Sets the relative flag byte on the pose.
 *  @param pose Pointer to the pose.
 *  @param relative true to enable relative mode, false to disable.
 */
void PoseSetRelative(Pose *pose, bool relative);

/** @brief Sets the bone position (3-component vector).
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param position Position vector [x, y, z].
 *  @param operation 0 = overwrite, 1 = additive.
 *  @return true on success, false if index is out of range.
 */
bool PoseSetPosition(Pose *pose, uint32_t index, const float position[3],
                     uint32_t operation);

/** @brief Sets the bone orientation (quaternion, auto-normalized).
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param quat Quaternion [x, y, z, w] to normalize and store.
 *  @param operation Reserved (unused).
 *  @return true on success, false if index is out of range.
 */
bool PoseSetOrientation(Pose *pose, uint32_t index, const float quat[4],
                        uint32_t operation);

/** @brief Sets the bone scale-shear matrix (3x3, column-major).
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param matrix 9-element scale-shear matrix.
 *  @param operation Reserved (unused).
 *  @return true on success, false if index is out of range.
 */
bool PoseSetScaleShear(Pose *pose, uint32_t index, const float matrix[9],
                       uint32_t operation);

/** @brief Checks whether a bone index is within bounds.
 *  @param pose Pointer to the pose.
 *  @param index Bone index to validate.
 *  @return true if index < TransformCount.
 */
bool PoseBoneInRange(const Pose *pose, uint32_t index);

/** @brief Returns a pointer to a user-data dword in the handle tag.
 *  @param tag Pointer to the 32-byte handle-node tag area.
 *  @param index User-data slot index (0-7).
 *  @return Pointer to the dword at tag + index * 4.
 */
inline uint32_t *PoseUserData(uint8_t *tag, uint32_t index) {
  return reinterpret_cast<uint32_t *>(tag + index * 4);
}

} // namespace granny

#endif /* GRANNY_RUNTIME_POSE_H */
