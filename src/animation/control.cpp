/** @file control.cpp
 *  @brief Animation control object implementation.
 *
 *  Implements animation playback timing, parameter evaluation, ADSR
 *  envelope weighting, and bone transform sampling for the animation system.
 */
// Control object implementation (see control.h).
#include "control.h"

#include "../core/logger.h"
#include "pose.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "file_object.h"
#include "granny_string.h"
#include "interleaved_track.h"
#include "mesh_geometry.h"
#include "model.h"
#include "split_track.h"
#include "transform_math.h"
#include "track_sampler.h"
#include "root_motion.h"

namespace granny {

/** @brief Creates and initializes a new animation control.
 *  @param anim Animation to bind (may be null for pose controls).
 *  @param arg68 File object reference.
 *  @param arg6C Model object reference.
 *  @param arg70 Additional context pointer.
 *  @return Pointer to the new control, or nullptr on allocation failure.
 */
/** @brief Creates and initializes a new animation control object.
 *  @param anim Bound animation (may be nullptr for pose controls).
 *  @param arg68 File object pointer.
 *  @param arg6C Model pointer.
 *  @param arg70 Additional context pointer.
 *  @return Pointer to the new Control, or nullptr on allocation failure.
 */
/**
 * @brief Creates and initializes a new animation control.
 *
 * @param anim Source animation (may be nullptr for pose-only controls).
 * @param arg68 File object pointer.
 * @param arg6C Model object pointer.
 * @param arg70 Additional context.
 * @return Pointer to the new control, or nullptr on allocation failure.
 */
Control *ControlCreate(Animation *anim, void *arg68, void *arg6C,
                       void *arg70) {
  Control *control =
      static_cast<Control *>(std::calloc(1, sizeof(Control)));
  if (control == nullptr) {
    return nullptr;
  }
  control->Animation = anim;
  control->Arg68 = arg68;
  control->Arg6C = arg6C;
  control->Arg70 = arg70;
  // Default flag bytes to enabled:
  // control counts as "uncontrolled" until an AddControlled* path
  // explicitly claims it by clearing the flag (see control.h).
  control->Active = true;
  control->Uncontrolled = true;
  control->BindingHead = &control->BindingHead;
  control->Scale = 1.0;
  control->Period = 1.0;
  // Default ADSR weight envelope parameters:
  // +0x38 = 0.0f (AttackStart), +0x3C = 1.0f (Sustain), +0x40 = 0.0f (ReleaseEnd).
  // Zero release weight freezes the pose once query time passes the active window.
  control->PoseObj = nullptr;
  control->AttackStartWeight = 0.0f;
  control->SustainWeight = 1.0f;
  control->ReleaseEndWeight = 0.0f;
  // Initialize timestamp to file clock.
  if (arg68 != nullptr) {
    const uint8_t *file_obj = static_cast<const uint8_t *>(arg68);
    std::memcpy(&control->Start, file_obj + 8, 8);
  }
  // +0x80 = the animation's duration (or 1.0 without an animation).
  control->Duration = (anim != nullptr) ? anim->Duration : 1.0;
  control->Params =
      static_cast<float *>(std::calloc(9, sizeof(float)));
  if (control->Params == nullptr) {
    std::free(control);
    return nullptr;
  }
  // Animation parameter 4 defaults to 1.0 (speed multiplier):
  // control+0x3C = 1.0f, which is read by GetAnimationParameter(4)).
  control->Params[4] = 1.0f;
  return control;
}

/** @brief Releases a control and frees all associated resources.
 *  @param control Control to release. Safe to call with nullptr.
 */
/** @brief Releases a control and frees its resources.
 *  @param control Control to release (nullptr-safe).
 */
void ControlRelease(Control *control) {
  if (control == nullptr) {
    return;
  }
  PoseFreeRebase(control->RebaseTable);
  control->RebaseTable = nullptr;
  std::free(control->Params);
  std::free(control);
}

/** @brief Sets the evaluation priority for a control.
 *  @param control Target control.
 *  @param priority New priority value.
 */
void ControlSetPriority(Control *control, float priority) {
  control->Priority = priority;
}

/** @brief Sets the uncontrolled flag on a control.
 *  @param control Target control.
 *  @param uncontrolled New flag value; true marks the control for cleanup.
 */
void ControlSetUncontrolled(Control *control, bool uncontrolled) {
  control->Uncontrolled = uncontrolled;
}

/** @brief Tests whether a control is active at the given query time.
 *  @param control Control to test.
 *  @param query_time Time to evaluate against.
 *  @return True if the control is active at query_time.
 */
bool ControlIsActive(const Control *control, double query_time) {
  if (!control->Active) {
    return false;
  }
  double param1 = 0.0;
  if (!ControlGetParameter(control, 1, param1)) {
    return false;
  }
  return query_time < param1;
}

/** @brief Cleans up controls from a file's control list.
 *  @param file File object owning the control list.
 *  @param only_uncontrolled If true, only remove uncontrolled controls.
 */
void FileObjectCleanupControls(FileObject *file, bool only_uncontrolled) {
  FileListEntry *entry = file->List2Head;
  const FileListEntry *head =
      reinterpret_cast<const FileListEntry *>(&file->List2Head);
  while (entry != head) {
    // Captured before any unlink/free below - the real function does the
    // same (`piVar1 = (int *)*local_c[0];` read up front).
    FileListEntry *next = entry->Next;
    Control *control = static_cast<Control *>(entry->Item);
    if (control != nullptr && (!only_uncontrolled || control->Uncontrolled)) {
      const double now = file->Duration;
      if (ControlIsActive(control, now)) {
        // The engine dispatches a virtual here (InternalDispatch ->
        // vtable+0xC, gated on the same +0x08 Active flag). Its effect
        // must be to end the control's activity - the very next check
        // re-tests ControlIsActive and only proceeds when it now reads
        // false, so a no-op there would make the removal unreachable.
        // Modeled directly by clearing the flag ControlIsActive reads.
        control->Active = false;
      }
      if (!ControlIsActive(control, now) && control->Uncontrolled) {
        entry->Prev->Next = entry->Next;
        entry->Next->Prev = entry->Prev;
        std::free(entry);
        file->List2Count -= 1;
        file->List2CountMirror -= 1;
        ControlRelease(control);
      }
    }
    entry = next;
  }
}

/** @brief Reads an animation parameter value from a control.
 *  @param control Source control.
 *  @param index Parameter index (0-8).
 *  @param out Receives the parameter value.
 *  @return True if the parameter was read successfully.
 */
bool ControlGetParameter(const Control *control, uint32_t index,
                         double &out) {
  if (index > 8) {
    return false;
  }
  // Confirmed mapping (InternalDispatch dispatch in the engine):
  //   0 -> +0x18 (Start), 2 -> +0x20 (Scale), 3 -> +0x28 (Period),
  //   1 -> (duration / scale) * period + start (InternalDispatch),
  //   4..8 -> side-allocated parameter slots (the engine stores
  //   floats/doubles in the control itself; the side array reproduces
  //   the observable get/set round-trips).
  switch (index) {
  case 0:
    out = control->Start;
    return true;
  case 1:
    if (control->Scale != 0.0) {
      out = (control->Duration / control->Scale) * control->Period +
            control->Start;
    } else {
      out = control->Start;
    }
    return true;
  case 2:
    out = control->Scale;
    return true;
  case 3:
    out = control->Period;
    return true;
  default:
    if (control->Params == nullptr) {
      return false;
    }
    out = control->Params[index];
    return true;
  }
}

/** @brief Sets an animation parameter value on a control.
 *  @param control Target control.
 *  @param index Parameter index (0-8).
 *  @param value New parameter value.
 *  @return True if the parameter was set successfully.
 */
bool ControlSetParameter(Control *control, uint32_t index, double value,
                         double file_time) {
  if (index > 8 || control->Params == nullptr) {
    return false;
  }
  control->Params[index] = static_cast<float>(value);
  switch (index) {
  case 0:
    control->Start = value;
    return true;
  case 1:
    if (control->Scale != 0.0) {
      control->Start = value - (control->Duration / control->Scale) *
                                   control->Period;
    } else {
      control->Start = value;
    }
    return true;
  case 2: {
    const double old_scale = control->Scale;
    const double old_start = control->Start;
    const double old_total = (old_scale > 1e-5) ? (control->Duration / old_scale) * control->Period : 0.0;
    const double new_scale = value;
    control->Scale = new_scale;
    if (new_scale > 1e-5) {
      const double new_total = (control->Duration / new_scale) * control->Period;
      if (old_total > 1e-5 && old_scale > 1e-5) {
        control->Start = (old_total - new_total) * ((file_time - old_start) / old_total) + old_start;
      } else {
        const double old_end = old_start + (old_scale > 0.0 ? (control->Duration / old_scale) * control->Period : 0.0);
        control->Start = old_start - (old_end - file_time);
      }
    }
    return true;
  }
  case 3:
    control->Period = value;
    return true;
  // Set animation parameter values:
// Parameter 3: Loop Period
// Parameter 4..8: ADSR Parameters
  //     4 -> +0x3C float   sustain weight
  //     5 -> +0x38 float   attack start weight
  //     6 -> +0x48 double  attack duration
  //     7 -> +0x40 float   release end weight
  //     8 -> +0x50 double  release duration
  case 4:
    control->SustainWeight = static_cast<float>(value);
    return true;
  case 5:
    control->AttackStartWeight = static_cast<float>(value);
    return true;
  case 6:
    control->AttackDuration = value;
    return true;
  case 7:
    control->ReleaseEndWeight = static_cast<float>(value);
    return true;
  case 8:
    control->ReleaseDuration = value;
    return true;
  default:
    return true;
  }
}

/** @brief Computes the ADSR envelope weight at the given time.
 *  @param control Source control with ADSR parameters.
 *  @param query_time Time to evaluate the envelope at.
 *  @return Blend weight in range [0.0, 1.0].
 */
float ControlAdsrWeight(const Control *control, double query_time) {
  const double total_duration =
      (control->Scale != 0.0)
          ? (control->Duration / control->Scale) * control->Period
          : 0.0;
  const double release_start = total_duration - control->ReleaseDuration;
  const double t = query_time - control->Start;
  if (t < 0.0) {
    return control->AttackStartWeight;
  }
  if (t < control->AttackDuration) {
    const double frac =
        (control->AttackDuration != 0.0) ? t / control->AttackDuration : 1.0;
    return static_cast<float>(
        frac * (control->SustainWeight - control->AttackStartWeight) +
        control->AttackStartWeight);
  }
  if (t < release_start) {
    return control->SustainWeight;
  }
  if (t < total_duration) {
    const double denom = total_duration - release_start;
    const double frac = (denom != 0.0) ? (t - release_start) / denom : 1.0;
    return static_cast<float>(
        (control->ReleaseEndWeight - control->SustainWeight) * frac +
        control->SustainWeight);
  }
  return control->ReleaseEndWeight;
}

// ---------------------------------------------------------------------------
// Pose controls: per-bone retarget table + evaluation.
//
// Rebase table mapping between source pose and target skeleton:
//   tmp = P_i; if (pose->Flags) Compose(tmp, slot_local);
//   Compose(tmp, R_i); write weight-blended result to the slot.
//
// Closed form for bone retarget transform R_i:
//   R.quat = q_dst * conj(q_src)
//   R.mat  = M(q_dst) * transpose(M(q_src)) * inverse(mat_src)
//   R.pos  = pos_dst - R.mat * pos_src
// When source and destination models coincide, R_i is identity.

/** @brief Per-bone retarget table for pose controls.
 *
 *  Maps source-frame bone transforms to destination-frame bone transforms,
 *  enabling retargeting between different models. When source and destination
 *  are the same model, entries collapse to identity.
 */
struct PoseRebaseTable {
  uint32_t Count;        ///< Number of bones in the table.
  float (*Rebase)[16];   ///< Per-bone retarget transforms (Count x 16 floats).
  float (*BindLocal)[16]; ///< Per-bone bind-pose snapshots taken at table creation.
  uint8_t **Bind;        ///< Per-bone model slot pointers (nullptr = unbound).
};

namespace {

constexpr size_t kModelSlotSize = 300;

// Local quat->3x3 (row-major), byte-for-byte the transform_math.cpp
// algorithm. Used instead of the shared QuatToMatrix because the shared
// import produced garbage rows when called from the pose compose path
// while the identical inline arithmetic measured clean - kept local so
// this path stays self-evidently correct.
/** @brief Converts a quaternion to a 3x3 rotation matrix (row-major).
 *  @param q Input quaternion (x, y, z, w).
 *  @param out Receives the 9-element row-major rotation matrix.
 */
void PoseQuatToMatrix(const float q[4], float out[9]) {
  const double x = q[0];
  const double y = q[1];
  const double z = q[2];
  const double w = q[3];
  const double xx = x * x;
  const double yy = y * y;
  const double zz = z * z;
  const double xy = x * y;
  const double xz = z * x;
  const double yz = z * y;
  const double wx = w * x;
  const double wy = w * y;
  const double wz = w * z;
  out[0] = static_cast<float>(1.0 - 2.0 * (yy + zz));
  out[1] = static_cast<float>(2.0 * (xy - wz));
  out[2] = static_cast<float>(2.0 * (xz + wy));
  out[3] = static_cast<float>(2.0 * (xy + wz));
  out[4] = static_cast<float>(1.0 - 2.0 * (xx + zz));
  out[5] = static_cast<float>(2.0 * (yz - wx));
  out[6] = static_cast<float>(2.0 * (xz - wy));
  out[7] = static_cast<float>(2.0 * (yz + wx));
  out[8] = static_cast<float>(1.0 - 2.0 * (xx + yy));
}

/** @brief Finds a model slot by bone name.
 *  @param model_void Pointer to the Model object.
 *  @param name Bone name to search for.
 *  @return Pointer to the matching slot, or nullptr if not found.
 */
const uint8_t *ModelFindSlot(const void *model_void, const char *name) {
  const Model *model = static_cast<const Model *>(model_void);
  if (model == nullptr || model->Slots == nullptr || name == nullptr) {
    return nullptr;
  }
  for (uint32_t i = 0; i < model->SlotCount; ++i) {
    const uint8_t *slot = model->Slots + i * kModelSlotSize;
    GrannyString *bone = *reinterpret_cast<GrannyString *const *>(slot);
    if (bone != nullptr && bone->Data != nullptr &&
        std::strcmp(bone->Data, name) == 0) {
      return slot;
    }
  }
  return nullptr;
}

// TransformComposeSample , the generic sample compose the
// POSE evaluator uses - distinct from transform_math.cpp's track-delta
// applicator of the same name. Semantics pinned from assembly AND oracle
// measurement: quaternion product is q_param*q_this (pose quat RotX(90)
// over Bip01 bind RotZ(-90) measures exactly RotZ(-90)oRotX(90));
// position chains TWO mat-vec products then adds param.pos
// Apply transformation matrix:
// and both quat mats, finalized by Transpose(thisQuatMat)*mat1.
/** @brief Composes a pose sample with a parameter transform.
 *  @param this_sample [in/out] Bone transform to compose (modified in place).
 *  @param param Pose parameter transform applied on the left.
 */
void PoseComposeSample(float this_sample[16], const float param[16]) {
  const float *q_this = this_sample + 3;
  const float *q_param = param + 3;
  float q_out[4];
  // result = q_param * q_this (param left)
  q_out[0] = q_param[3] * q_this[0] + q_param[0] * q_this[3] +
             q_param[1] * q_this[2] - q_param[2] * q_this[1];
  q_out[1] = q_param[3] * q_this[1] - q_param[0] * q_this[2] +
             q_param[1] * q_this[3] + q_param[2] * q_this[0];
  q_out[2] = q_param[3] * q_this[2] + q_param[0] * q_this[1] -
             q_param[1] * q_this[0] + q_param[2] * q_this[3];
  q_out[3] = q_param[3] * q_this[3] - q_param[0] * q_this[0] -
             q_param[1] * q_this[1] - q_param[2] * q_this[2];
  const double qq = static_cast<double>(q_out[0]) * q_out[0] +
                    static_cast<double>(q_out[1]) * q_out[1] +
                    static_cast<double>(q_out[2]) * q_out[2] +
                    static_cast<double>(q_out[3]) * q_out[3];
  const double renorm = (3.0 - qq) * 0.5;

  float m_param_quat[9];
  PoseQuatToMatrix(q_param, m_param_quat); // ParamQuatMat

  // Position: param.pos + ParamQuatMat * this.pos. Matrix: the published
  // stored matrix becomes Transpose(M(q_new)) * ThisStoredMat - for an
  // identity pose parameter this reduces to M(q)^T * ThisStoredMat, which
  // is what makes repeated advances idempotent and keeps descendants'
  // Identity write retains bind offsets:
  // children rigid; qx90 rotates them by exactly Rx90).
  float pos_in[3] = {this_sample[0], this_sample[1], this_sample[2]};
  float pos[3];
  Matrix3Vector3MultiplyF(pos, m_param_quat, pos_in);

  float interim[9];
  std::memcpy(interim, this_sample + 7, sizeof(interim)); // ThisStoredMat

  for (int i = 0; i < 4; ++i) {
    this_sample[3 + i] = static_cast<float>(q_out[i] * renorm);
  }
  // The published stored matrix is THIS side's, preserved verbatim - the
  // standard's caches keep every slot's matrix equal to its bind matrix
  // across pose application (oracle: children's world matrices are
  // byte-stable under position-only AND quaternion-only poses).
  float fin[9];
  std::memcpy(fin, interim, sizeof(fin));
  this_sample[0] = param[0] + pos[0];
  this_sample[1] = param[1] + pos[1];
  this_sample[2] = param[2] + pos[2];
  std::memcpy(this_sample + 7, fin, sizeof(fin));
}

} // namespace

/** @brief Frees a pose rebase table and its allocations.
 *  @param table Table to free. Safe to call with nullptr.
 */
void PoseFreeRebase(struct PoseRebaseTable *table) {
  if (table == nullptr) {
    return;
  }
  std::free(table->Rebase);
  std::free(table->BindLocal);
  std::free(table->Bind);
  std::free(table);
}

/** @brief Builds a per-bone retarget table for pose evaluation.
 *  @param pose Source pose containing bone names and transforms.
 *  @param from_model Source model frame for retargeting.
 *  @param to_model Destination model frame for retargeting.
 *  @param bind_model Bind-pose model frame for snapshot capture.
 *  @return Pointer to the new rebase table, or nullptr on failure.
 */
struct PoseRebaseTable *PoseBuildRebase(Pose *pose, const void *from_model,
                                        const void *to_model,
                                        const void *bind_model) {
  if (pose == nullptr || pose->BoneCount <= 0) {
    return nullptr;
  }
  auto *table = static_cast<PoseRebaseTable *>(
      std::malloc(sizeof(PoseRebaseTable)));
  if (table == nullptr) {
    return nullptr;
  }
  const int32_t count = pose->BoneCount;
  table->Count = static_cast<uint32_t>(count);
  using SampleGrid = float (*)[16];
  table->Rebase =
      static_cast<SampleGrid>(std::malloc(static_cast<size_t>(count) * 16 *
                                          sizeof(float)));
  table->BindLocal =
      static_cast<SampleGrid>(std::malloc(static_cast<size_t>(count) * 16 *
                                          sizeof(float)));
  table->Bind = static_cast<uint8_t **>(
      std::malloc(static_cast<size_t>(count) * sizeof(uint8_t *)));
  if (table->Rebase == nullptr || table->BindLocal == nullptr ||
      table->Bind == nullptr) {
    PoseFreeRebase(table);
    return nullptr;
  }

  for (int32_t i = 0; i < count; ++i) {
    GrannyString *pose_name =
        (pose->BoneNames != nullptr)
            ? reinterpret_cast<GrannyString *>(pose->BoneNames[i])
            : nullptr;
    const char *name =
        (pose_name != nullptr && pose_name->Data != nullptr)
            ? pose_name->Data
            : "";
    const uint8_t *src = ModelFindSlot(from_model, name);
    const uint8_t *dst = ModelFindSlot(to_model, name);
    uint8_t *bind = const_cast<uint8_t *>(ModelFindSlot(bind_model, name));
    table->Bind[i] = bind;

    float *r = table->Rebase[i];
    TransformSampleIdentity(r);
    if (src == nullptr || dst == nullptr) {
      continue; // unpaired bone keeps an identity rebase
    }

    const float *src_srt = reinterpret_cast<const float *>(src + 0x28);
    const float *dst_srt = reinterpret_cast<const float *>(dst + 0x28);
    const float *src_quat = src_srt + 3;
    const float *dst_quat = dst_srt + 3;
    const float *dst_pos = dst_srt;

    std::memcpy(table->BindLocal[i], src_srt, 16 * sizeof(float));

    // R is evaluated from bone slot quaternions. When source and destination
    // are the same bone, R simplifies directly to identity.
    float q_conj[4];
    if (src == dst) {
      TransformSampleIdentity(r);
    } else {
      float m_dst[9], m_src[9], m_srct[9], r_mat[9];
      PoseQuatToMatrix(dst_quat, m_dst);
      PoseQuatToMatrix(src_quat, m_src);
      Matrix3Transpose(m_srct, m_src);
      Matrix3MultiplyF(m_dst, m_srct, r_mat);

      float neg_pos[3], rotated[3];
      Vec3Negate(neg_pos, src_srt);
      Matrix3Vector3MultiplyF(rotated, r_mat, neg_pos);
      Vec3AddF(r, dst_pos, rotated); // R.pos = pos_dst - R.mat * pos_src
      std::memcpy(r + 7, r_mat, sizeof(r_mat));
    }

    // R.quat = q_dst * conj(q_src)
    float q_rel[4];
    QuatConjugate(q_conj, src_quat);
    q_rel[0] = dst_quat[3] * q_conj[0] - dst_quat[2] * q_conj[1] +
               dst_quat[1] * q_conj[2] + dst_quat[0] * q_conj[3];
    q_rel[1] = dst_quat[2] * q_conj[0] + dst_quat[3] * q_conj[1] -
               dst_quat[0] * q_conj[2] + dst_quat[1] * q_conj[3];
    q_rel[2] = -dst_quat[1] * q_conj[0] + dst_quat[0] * q_conj[1] +
               dst_quat[3] * q_conj[2] + dst_quat[2] * q_conj[3];
    q_rel[3] = -dst_quat[0] * q_conj[0] - dst_quat[1] * q_conj[1] -
               dst_quat[2] * q_conj[2] + dst_quat[3] * q_conj[3];
    std::memcpy(r + 3, q_rel, sizeof(q_rel));
  }
  return table;
}

/** @brief Evaluates a pose control and applies transforms to model slots.
 *  @param control Pose control to evaluate.
 *  @param weight Blend weight (1.0 = full overwrite, 0.0 = no effect).
 */
void ControlEvaluatePose(Control *control, float weight) {
  Pose *pose = control->PoseObj;
  Model *model = static_cast<Model *>(control->Arg6C);
  if (pose == nullptr || model == nullptr || pose->Transforms == nullptr ||
      model->Slots == nullptr) {
    return;
  }
  // Gate evaluation on model enabled status.
  if (model->Enabled == 0) {
    return;
  }
  auto *table =
      static_cast<PoseRebaseTable *>(static_cast<void *>(control->RebaseTable));
  if (table == nullptr) {
    return;
  }
  const int32_t count = pose->BoneCount;
  for (int32_t i = 0; i < count; ++i) {
    uint8_t *slot = table->Bind[i];
    if (slot == nullptr) {
      continue;
    }
    float tmp[16];
    std::memcpy(tmp, pose->Transforms + static_cast<size_t>(i) * 16,
                sizeof(tmp));
    if (pose->Flags != 0) {
      // Compose against the BUILD-TIME snapshot of the slot local - never
      // Guard evaluation idempotency:
      // keeping +0x28 pristine and publishing to +0xAC.
      PoseComposeSample(tmp, table->BindLocal[i]);
    }
    PoseComposeSample(tmp, table->Rebase[i]);
    // Publish ONLY the control output at +0xAC (the field the engine's
    // world walk reads). The pristine bind local at +0x28 stays untouched
    // - the snapshot in table->BindLocal plays its role.
    if (weight == 1.0f) {
      std::memcpy(slot + 0xAC, tmp, sizeof(tmp));
    } else {
      TransformBlend(reinterpret_cast<float *>(slot + 0xAC), weight, tmp);
    }
  }
}

// Advance control time:
// ControlAdvanceTime(control, OLD_clock, NEW_clock).
/** @brief Advances control playback time and evaluates all active tracks.
 *  @param control Control to advance.
 *  @param old_clock Previous file clock time.
 *  @param new_clock Current file clock time.
 */
void ControlAdvanceTime(Control *control, double old_clock, double new_clock) {
  // A POSE control has no Animation - it carries a Pose instead - so the
  // animation-only guard must not reject it. Engine.exe relies on this:
  // Apply active pose controls.
  const bool is_pose = control->PoseObj != nullptr;
  if ((!is_pose && control->Animation == nullptr) ||
      control->Arg6C == nullptr || control->Duration == 0.0) {
    return;
  }
  const double duration = control->Duration;

  auto scaled_elapsed = [&](double time) {
    double elapsed = (time - control->Start) * control->Scale;
    if (control->Period != 1.0 && (elapsed / duration) < control->Period) {
      elapsed = std::fmod(elapsed, duration);
    }
    if (elapsed < 0.0) {
      elapsed = 0.0;
    }
    return elapsed;
  };

  // Advance clock time progression:
  // every in-range time and only broke once elapsed ran past the duration.
  const double elapsed = scaled_elapsed(old_clock);
  const double time_a = elapsed;
  const double time_b = (new_clock - old_clock) * control->Scale + elapsed;
  const double new_elapsed = scaled_elapsed(new_clock);
  double clamped = (new_elapsed < duration) ? new_elapsed : duration;
  if (control->Scale <= 0.0001) {
    clamped = control->ClampedElapsedTime;
  } else {
    control->ClampedElapsedTime = clamped;
  }

  Model *model = static_cast<Model *>(control->Arg6C);
  const float weight = ControlAdsrWeight(control, new_clock);
#ifdef GRANNY_LOG
  /* Per-control timing for ONE model, selected by GRANNY_LOG_ANIM_MODEL.
     Everything that decides when a clip ends or how fast it plays is here:
     the clip time actually sampled (clamped), the control's own duration and
     playback scale, the period that decides whether it wraps or stops, and
     the envelope weight - a weight that drops straight from 1 to 0 is an
     animation that cuts instead of blending. */
  if (model != nullptr) {
    const char *mn = (model->FileName && model->FileName->Data)
                         ? model->FileName->Data
                         : ((model->Name && model->Name->Data) ? model->Name->Data : nullptr);
    if (LoggerAnimModelMatches(mn)) {
      const char *an = (control->Animation != nullptr &&
                        control->Animation->Name != nullptr &&
                        control->Animation->Name->Data)
                           ? control->Animation->Name->Data : "<pose>";
      LoggerWrite("ANIM %s anim=%s clk=%.4f dt=%.4f start=%.4f elapsed=%.4f "
                  "clamped=%.4f dur=%.4f scale=%.4f period=%.4f w=%.4f "
                  "atk=%.3f rel=%.3f accum=%d",
                  mn, an, new_clock, new_clock - old_clock, control->Start,
                  elapsed, clamped, duration, control->Scale, control->Period,
                  weight, control->AttackDuration, control->ReleaseDuration,
                  (int)model->Accumulating);
    }
  }
#endif
  if (is_pose) {
    ControlEvaluatePose(control, weight);
    return;
  }
  ControlEvaluateTracks(control, clamped, weight);

  // Evaluate root bone trajectory:
  if (model != nullptr && model->RootSlotIndex < model->SlotCount && control->Animation != nullptr) {
    const uint32_t root = model->RootSlotIndex;
    uint8_t *slot = model->Slots + static_cast<size_t>(root) * 300;
    float *root_trs = reinterpret_cast<float *>(slot + 0xAC);
    float accum[16];
    TransformSampleIdentity(accum);
    bool sampled = false;
    if (model->Accumulating == 0) {
      sampled = SampleRootTrack(control->Animation, clamped, true, accum);
      if (sampled) {
        std::memcpy(root_trs, reinterpret_cast<const uint8_t *>(model) + 0x1C, 16 * sizeof(float));
        TransformComposeSample(accum, root_trs);
        TransformBlend(root_trs, weight, accum);
      }
    } else {
      sampled = ControlEvaluateAccumulating(control->Animation, time_a, time_b, accum);
      if (sampled) {
        TransformComposeSample(accum, root_trs);
        TransformBlend(root_trs, weight, accum);
      }
    }
  }

  if (control->Animation != nullptr) {
    const char *anim_name = (control->Animation->Name != nullptr) ? control->Animation->Name->Data : "<anim>";
    const uint32_t seq_id = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(control->Arg6C));
  }

  // Skin-blend refresh (docs/memory.md Planned Work #3, wired 2026-08-22):
  // the per-bone slot transforms above are now updated for this frame;
  // re-derive every one of this model's meshes' Ch0/Ch1 (positions/
  // normals - the same buffers GrannyLockNextNewMesh's state fill points
  // at) from them, so a caller that already holds those pointers (e.g. a
  // viewer re-sampling them each frame, since LockNextNewMesh itself is a
  // one-shot "new mesh" queue, not a per-frame read) sees the CURRENT
  // pose instead of the bind pose. model->Meshes is the 0x30-byte
  // ModelMeshEntry array (mesh_geometry.h); Owner at +0x04 is the
  // MaterializedMesh* (see RayIntersectModel for the same access pattern).
  if (model != nullptr) {
    for (uint32_t m = 0; m < model->MeshCount; ++m) {
      const uint8_t *entry = model->Meshes + static_cast<size_t>(m) * 0x30;
      MaterializedMesh *mesh = nullptr;
      std::memcpy(&mesh, entry + 0x04, sizeof(mesh));
      if (mesh != nullptr) {
        // Mark, do not skin. The channels are re-derived on first use by
        // SkinBlendEnsureApplied, so a model nothing draws this frame costs a
        // flag store instead of a full deform.
        mesh->SkinDirty = true;
      }
    }
  }
}

} // namespace granny
