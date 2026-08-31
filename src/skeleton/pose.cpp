/** @file pose.cpp
 *  @brief Pose object implementation.
 *
 *  Transform layout and identity values follow Pose_Ctor: position zeros,
 *  orientation quaternion (0,0,0,1), scale-shear 3x3 identity.
 */
#include "pose.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "granny_string.h"

namespace granny {

namespace {

/** @brief Initializes a single bone transform to identity.
 *  @param t Pointer to 16 floats (position[3] + orientation[4] + scale-shear[9]).
 */
void InitTransform(float *t) {
  // position[3] = 0
  t[0] = 0.0f;
  t[1] = 0.0f;
  t[2] = 0.0f;
  // orientation[4] = (0,0,0,1)
  t[3] = 0.0f;
  t[4] = 0.0f;
  t[5] = 0.0f;
  t[6] = 1.0f;
  // scale-shear 3x3 = identity
  float *m = t + 7;
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      m[row * 3 + col] = (row == col) ? 1.0f : 0.0f;
    }
  }
}

} // namespace

/** @brief Creates a pose with the specified number of bones.
 *  @param bone_count Number of bones to allocate transforms for.
 *  @return Pointer to the new pose, or nullptr on allocation failure.
 */
Pose *PoseCreate(uint32_t bone_count) {
  Pose *pose = static_cast<Pose *>(std::calloc(1, sizeof(Pose)));
  if (pose == nullptr) {
    return nullptr;
  }
  pose->RefCount = 0;
  pose->Flags = 1;
  pose->BoneCount = 0;
  pose->BoneNames = nullptr;
  pose->TransformCount = 0;
  pose->Transforms = nullptr;

  if (bone_count != 0) {
    uint32_t *names = static_cast<uint32_t *>(
        std::calloc(bone_count, sizeof(uint32_t)));
    float *transforms = static_cast<float *>(
        std::malloc(static_cast<size_t>(bone_count) * 64u));
    if (names == nullptr || transforms == nullptr) {
      std::free(names);
      std::free(transforms);
      std::free(pose);
      return nullptr;
    }
    for (uint32_t i = 0; i < bone_count; ++i) {
      InitTransform(transforms + i * 16);
    }
    pose->BoneCount = static_cast<int32_t>(bone_count);
    pose->BoneNames = names;
    pose->TransformCount = static_cast<int32_t>(bone_count);
    pose->Transforms = transforms;
  }
  return pose;
}

/** @brief Tagged release — decrements refcount and frees at zero.
 *  @param pose Pointer to the pose to release (may be nullptr).
 */
/** @brief Tagged release — decrements refcount and frees at zero.
 *  @param pose Pointer to the pose to release (may be nullptr).
 */
void PoseRelease(Pose *pose) {
  if (pose == nullptr) {
    return;
  }
  pose->RefCount -= 1;
  if (pose->RefCount != 0) {
    return;
  }
  if (pose->BoneNames != nullptr) {
    for (int32_t i = 0; i < pose->BoneCount; ++i) {
      GrannyString *name =
          reinterpret_cast<GrannyString *>(pose->BoneNames[i]);
      StringRelease(name);
    }
    std::free(pose->BoneNames);
  }
  std::free(pose->Transforms);
  std::free(pose);
}

/** @brief Returns the transform count (bone count) of the pose.
 *  @param pose Pointer to the pose.
 *  @return Number of transforms in the pose.
 */
/** @brief Returns the transform count (bone count) of the pose.
 *  @param pose Pointer to the pose.
 *  @return Number of transforms in the pose.
 */
int32_t PoseTransformCount(const Pose *pose) { return pose->TransformCount; }

/** @brief Stores a retained bone name at the given index.
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param name Null-terminated bone name string.
 *  @return true on success, false if index is out of range or allocation fails.
 */
/** @brief Stores a retained bone name at the given index.
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param name Null-terminated bone name string.
 *  @return true on success, false if index is out of range or allocation fails.
 */
bool PoseSetBoneName(Pose *pose, uint32_t index, const char *name) {
  if (index >= static_cast<uint32_t>(pose->TransformCount)) {
    return false;
  }
  GrannyString *str = StringCreate(name);
  if (str == nullptr) {
    return false;
  }
  GrannyString *&slot =
      reinterpret_cast<GrannyString *&>(pose->BoneNames[index]);
  StringRelease(slot);
  slot = str;
  return true;
}

/** @brief Finds the first bone matching the given name.
 *  @param pose Pointer to the pose.
 *  @param name Null-terminated name to search for.
 *  @param out_index Receives the index of the matching bone.
 *  @return true if found, false otherwise.
 */
/** @brief Finds the first bone matching the given name.
 *  @param pose Pointer to the pose.
 *  @param name Null-terminated name to search for.
 *  @param out_index Receives the index of the matching bone.
 *  @return true if found, false otherwise.
 */
bool PoseFindBoneByName(const Pose *pose, const char *name,
                        uint32_t &out_index) {
  for (int32_t i = 0; i < pose->TransformCount; ++i) {
    GrannyString *slot =
        reinterpret_cast<GrannyString *>(pose->BoneNames[i]);
    const char *slot_name =
        (slot != nullptr && slot->Data != nullptr) ? slot->Data : "";
    if (name != nullptr && std::strcmp(slot_name, name) == 0) {
      out_index = static_cast<uint32_t>(i);
      return true;
    }
  }
  return false;
}

/** @brief Sets the relative flag byte on the pose.
 *  @param pose Pointer to the pose.
 *  @param relative true to enable relative mode, false to disable.
 */
void PoseSetRelative(Pose *pose, bool relative) {
  pose->Flags = relative ? 1 : 0;
}

/** @brief Returns a pointer to a bone's transform data.
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @return Pointer to 16 floats, or nullptr if index is out of range.
 */
float *PoseTransformAt(Pose *pose, uint32_t index) {
  if (index >= static_cast<uint32_t>(pose->TransformCount)) {
    return nullptr;
  }
  return pose->Transforms + static_cast<size_t>(index) * 16;
}

/** @brief Sets the bone position (3-component vector).
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param position Position vector [x, y, z].
 *  @param operation 0 = overwrite, 1 = additive.
 *  @return true on success, false if index is out of range.
 */
bool PoseSetPosition(Pose *pose, uint32_t index, const float position[3],
                     uint32_t operation) {
  float *t = PoseTransformAt(pose, index);
  if (t == nullptr) {
    return false;
  }
  if (operation == 1) {
    t[0] += position[0];
    t[1] += position[1];
    t[2] += position[2];
  } else {
    t[0] = position[0];
    t[1] = position[1];
    t[2] = position[2];
  }
  return true;
}

/** @brief Sets the bone orientation (quaternion, auto-normalized).
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param quat Quaternion [x, y, z, w] to normalize and store.
 *  @param operation Reserved (unused).
 *  @return true on success, false if index is out of range.
 */
bool PoseSetOrientation(Pose *pose, uint32_t index, const float quat[4],
                        uint32_t operation) {
  (void)operation;
  float *t = PoseTransformAt(pose, index);
  if (t == nullptr) {
    return false;
  }
  double sum = 0.0;
  for (int i = 0; i < 4; ++i) {
    sum += static_cast<double>(quat[i]) * quat[i];
  }
  double norm = std::sqrt(sum);
  if (!(norm > 0.0)) {
    return true; // outside the gate: no write, still success
  }
  float *o = t + 3;
  for (int i = 0; i < 4; ++i) {
    o[i] = static_cast<float>(quat[i] / norm);
  }
  return true;
}

/** @brief Sets the bone scale-shear matrix (3x3, column-major).
 *  @param pose Pointer to the pose.
 *  @param index Bone index (0-based).
 *  @param matrix 9-element scale-shear matrix.
 *  @param operation Reserved (unused).
 *  @return true on success, false if index is out of range.
 */
bool PoseSetScaleShear(Pose *pose, uint32_t index, const float matrix[9],
                       uint32_t operation) {
  (void)operation;
  float *t = PoseTransformAt(pose, index);
  if (t == nullptr) {
    return false;
  }
  std::memcpy(t + 7, matrix, 9 * sizeof(float));
  return true;
}

/** @brief Checks whether a bone index is within bounds.
 *  @param pose Pointer to the pose.
 *  @param index Bone index to validate.
 *  @return true if index < TransformCount.
 */
bool PoseBoneInRange(const Pose *pose, uint32_t index) {
  return index < static_cast<uint32_t>(pose->TransformCount);
}

} // namespace granny
