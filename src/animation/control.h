/** @file control.h
 *  @brief Animation control object and evaluation functions.
 *
 *  The control object (0x88 bytes) created by AddControlledAnimation.
 *  Controls manage animation playback timing, parameter evaluation,
 *  and bone transform sampling for the animation system.
 */
#ifndef GRANNY_RUNTIME_CONTROL_H
#define GRANNY_RUNTIME_CONTROL_H

#include <cstdint>

#include "animation.h"

#pragma pack(push, 4)

namespace granny {

struct Pose;

struct FileObject;

/** @brief Animation control state governing playback and evaluation.
 *
 *  Created by AddControlledAnimation and related functions. Manages
 *  playback timing, ADSR envelope, animation parameters, and binding
 *  to a model for bone transform evaluation.
 */
struct Control {
  uint8_t Pad00[0x08];
  bool Active;          ///< Active flag. Controls computation gating.
  uint8_t Pad09[0x10 - 0x09];
  bool Uncontrolled;    ///< Uncontrolled flag. Determines cleanup eligibility.
  uint8_t Pad11[0x18 - 0x11];
  double Start;         ///< Start time offset.
  double Scale;         ///< Playback speed scale (default 1.0).
  double Period;        ///< Loop period (default 1.0).
  uint8_t Pad30[0x40 - 0x30];
  float Priority;       ///< Evaluation priority.
  uint8_t Pad44[0x60 - 0x44];
  Animation *Animation; ///< Bound animation object.
  uint8_t Pad64[0x68 - 0x64];
  void *Arg68;          ///< File object reference.
  void *Arg6C;          ///< Model object reference.
  void *Arg70;          ///< Additional context pointer.
  void *BindingHead;    ///< Animation-binding list head (self-referential).
  /** Cached slot -> track index for this control's (animation, model) pair.
   *
   *  SampleTracksIntoModel matched every model slot against every animation
   *  name with a string compare, EVERY FRAME - for Daemonia that is 74 bones x
   *  73 names, ~5400 string compares per control per frame, and the answer
   *  never changes for the life of a control. Built once on first sample.
   *  0xFFFFFFFF means "no track for this slot".
   *
   *  Raw array, not a std::vector: Control is calloc'd and free'd as a POD, so
   *  a member with a constructor would never be constructed or destroyed.
   */
  uint32_t *SlotTrackBinding;
  uint32_t SlotTrackBindingCount;
  float *Params;        ///< Side allocation of 9 animation parameters.
  double Duration;      ///< Animation duration for playback window.
  uint8_t Pad88[4];     ///< Size padding to 0x88.

  double ClampedElapsedTime; ///< Clamped elapsed time for playback.
  float AttackStartWeight;   ///< ADSR attack start weight.
  float SustainWeight;       ///< ADSR sustain weight.
  float ReleaseEndWeight;    ///< ADSR release end weight.
  double AttackDuration;     ///< ADSR attack phase duration.
  double ReleaseDuration;    ///< ADSR release phase duration.

  Pose *PoseObj;             ///< Pose object for pose controls.

  struct PoseRebaseTable *RebaseTable; ///< Per-bone retarget table for pose controls.
};

/** @brief Creates a new control bound to the given animation.
 *  @param anim Animation to bind (may be null for pose controls).
 *  @param arg68 File object reference.
 *  @param arg6C Model object reference.
 *  @param arg70 Additional context pointer.
 *  @return Pointer to the new control, or nullptr on allocation failure.
 */
Control *ControlCreate(Animation *anim, void *arg68, void *arg6C,
                       void *arg70);

/** @brief Releases a control and frees its resources.
 *  @param control Control to release (null-safe).
 */
void ControlRelease(Control *control);

/** @brief Sets the control's evaluation priority.
 *  @param control Target control.
 *  @param priority New priority value.
 */
void ControlSetPriority(Control *control, float priority);

/** @brief Sets the uncontrolled flag on a control.
 *  @param control Target control.
 *  @param uncontrolled New uncontrolled flag value.
 */
void ControlSetUncontrolled(Control *control, bool uncontrolled);

/** @brief Tests whether a control is active at the given time.
 *  @param control Control to test.
 *  @param query_time Time to test against.
 *  @return True if the control is active at the query time.
 */
bool ControlIsActive(const Control *control, double query_time);

/** @brief Cleans up controls from a file's control list.
 *  @param file File object owning the control list.
 *  @param only_uncontrolled If true, only remove uncontrolled controls.
 */
void FileObjectCleanupControls(FileObject *file, bool only_uncontrolled);

/** @brief Reads an animation parameter value.
 *  @param control Source control.
 *  @param index Parameter index (0-8).
 *  @param out Receives the parameter value.
 *  @return True if the parameter was read successfully.
 */
bool ControlGetParameter(const Control *control, uint32_t index, double &out);

/** @brief Sets an animation parameter value.
 *  @param control Target control.
 *  @param index Parameter index (0-8).
 *  @param value New parameter value.
 *  @return True if the parameter was set successfully.
 */
bool ControlSetParameter(Control *control, uint32_t index, double value,
                         double file_time = 0.0);

/** @brief Computes the ADSR envelope weight at the given time.
 *  @param control Source control.
 *  @param query_time Time to evaluate.
 *  @return Envelope weight (0.0 to 1.0).
 */
float ControlAdsrWeight(const Control *control, double query_time);

/** @brief Advances the control's playback time and evaluates tracks.
 *  @param control Control to advance.
 *  @param old_clock Previous file time.
 *  @param new_clock Current file time.
 */
void ControlAdvanceTime(Control *control, double old_clock, double new_clock);

/** @brief Evaluates a pose control and applies it to the model.
 *  @param control Pose control to evaluate.
 *  @param weight Blend weight (1.0 = full overwrite).
 */
void ControlEvaluatePose(Control *control, float weight);

/** @brief Builds the per-bone retarget table for a pose control.
 *  @param pose Source pose.
 *  @param from_model Source model frame.
 *  @param to_model Destination model frame.
 *  @param bind_model Bind pose model frame.
 *  @return Pointer to the new rebase table, or nullptr on failure.
 */
struct PoseRebaseTable *PoseBuildRebase(Pose *pose, const void *from_model,
                                        const void *to_model,
                                        const void *bind_model);

/** @brief Frees a pose rebase table.
 *  @param table Table to free (null-safe).
 */
void PoseFreeRebase(struct PoseRebaseTable *table);

/** @brief Evaluates root-motion delta between two time samples.
 *  @param anim Source animation.
 *  @param time_a Start time.
 *  @param time_b End time.
 *  @param inout [in/out] Transform accumulator (identity for fresh evaluation).
 *  @return True if evaluation succeeded.
 */
bool ControlEvaluateAccumulating(Animation *anim, double time_a,
                                 double time_b, float inout[16]);

} // namespace granny

#pragma pack(pop)

#endif /* GRANNY_RUNTIME_CONTROL_H */
