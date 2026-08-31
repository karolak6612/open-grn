/**
 * @file control_create_exports.cpp
 * @brief Exports for control creation and texture handler registration.
 *
 * Provides functions to create pose, rebased animation, and IK controls,
 * as well as register texture conversion handlers.
 */

#include <windows.h>
#include <cstdlib>

#include <granny/abi/granny_types.h>

#include "control.h"
#include "cookie.h"
#include "file_object.h"
#include "model.h"
#include "pose.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/**
 * @brief Finds a session by file cookie.
 * @param file_cookie The cookie identifying the file session.
 * @return Pointer to the session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/**
 * @brief Finds a model object by sequence cookie.
 * @param session The session containing the sequence registry.
 * @param seq_cookie The cookie identifying the sequence/model.
 * @return Pointer to the model, or nullptr if not found.
 */
granny::Model *FindSequenceModel(granny::Session *session,
                                 uint32_t seq_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Sequences, seq_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Model *>(handle->Object);
}

/**
 * @brief Finds a pose object within a session.
 * @param session The session containing the pose registry.
 * @param pose_cookie The cookie identifying the pose.
 * @return Pointer to the pose, or nullptr if not found.
 */
granny::Pose *FindPose(granny::Session *session, uint32_t pose_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Poses, pose_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Pose *>(handle->Object);
}

/**
 * @brief Finds an animation object within a session.
 * @param session The session containing the animation registry.
 * @param anim_cookie The cookie identifying the animation.
 * @return Pointer to the animation, or nullptr if not found.
 */
granny::Animation *FindAnimation(granny::Session *session,
                                 uint32_t anim_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Animations, anim_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Animation *>(handle->Object);
}

/**
 * @brief Finds a model object by model cookie.
 * @param session The session containing the model registry.
 * @param model_cookie The cookie identifying the model.
 * @return Pointer to the model, or nullptr if not found.
 */
granny::Model *FindModel(granny::Session *session, uint32_t model_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Models, model_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Model *>(handle->Object);
}

/**
 * @brief 12-byte control handle structure.
 *
 * Returned to callers to reference a specific control within a session.
 */


/**
 * @brief Registers a control in the session's control registry.
 *
 * Adds the control to the file list, allocates a handle node,
 * generates a cookie, and populates the output handle.
 *
 * @param session The session to register the control in.
 * @param file File cookie for the handle.
 * @param control The control to register.
 * @param sequence_cookie Sequence cookie for the handle.
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
int RegisterControl(granny::Session *session, uint32_t file,
                    granny::Control *control, uint32_t sequence_cookie,
                    ControlHandle *out) {
  // Clears the uncontrolled flag - the caller gets a real handle.
  granny::ControlSetUncontrolled(control, false);
  granny::FileListEntry *entry =
      granny::FileObjectList2Append(session->File, control);
  if (entry == nullptr) {
    granny::ControlRelease(control);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node =
      static_cast<granny_handle_node *>(std::calloc(1, sizeof(granny_handle_node)));
  if (node == nullptr) {
    granny::FileObjectList2Remove(session->File, control);
    granny::ControlRelease(control);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  node->Object = control;
  uint32_t cookie = 0;
  if (!granny::GenerateCookie(session->Controls, node, cookie)) {
    std::free(node);
    granny::FileObjectList2Remove(session->File, control);
    granny::ControlRelease(control);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->FileCookie = file;
  out->SequenceCookie = sequence_cookie;
  out->ControlCookie = cookie;
  if (!granny::RegistryInsert(session->Controls, cookie, node)) {
    std::free(node);
    granny::FileObjectList2Remove(session->File, control);
    granny::ControlRelease(control);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

} // namespace

extern "C" {

/**
 * @brief Internal implementation of GrannyAddControlledPose.
 *
 * Creates a pose control with the specified duration. The pose is
 * evaluated at the given time during playback.
 *
 * @param sequence Handle to the sequence.
 * @param pose Handle to the pose.
 * @param time Duration in seconds for the pose control.
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannyAddControlledPose_Impl(granny_sequence sequence,
                                      granny_pose pose, double time,
                                      ControlHandle *out) {
  granny::ResultContextPush("GrannyAddControlledPose");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAddControlledPose@28");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(sequence.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (pose.FileCookie != sequence.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Writes file cookie immediately, before any object lookup.
  out->FileCookie = sequence.FileCookie;

  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Pose *pose_obj = FindPose(session, pose.ObjectCookie);
  if (pose_obj == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control =
      granny::ControlCreate(nullptr, session->File, model, model);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Carries the pose and uses `time` as the control duration.
  control->PoseObj = pose_obj;
  control->Duration = time;
  // Builds the per-bone rebase table for evaluation.
  control->RebaseTable = granny::PoseBuildRebase(
      pose_obj, model, model, model);

  // Parameter 0 = file duration, parameter 1 = expiry time.
  granny::ControlSetParameter(control, 0, session->File->Duration);
  granny::ControlSetParameter(control, 1,
                              session->File->Duration + time);
  return RegisterControl(session, sequence.FileCookie, control,
                         sequence.ObjectCookie, out);
}

/**
 * @brief Internal implementation of GrannyAddControlledRebasedAnimation.
 *
 * Creates a rebased animation control that blends an animation
 * relative to a reference model pose.
 *
 * @param sequence Handle to the sequence.
 * @param animation Handle to the animation.
 * @param model1 Handle to the source model.
 * @param model2 Handle to the target model for rebasing.
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannyAddControlledRebasedAnimation_Impl(
    granny_sequence sequence, granny_animation animation, granny_model model1,
    granny_model model2, ControlHandle *out) {
  granny::ResultContextPush("GrannyAddControlledRebasedAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAddControlledRebasedAnimation@36");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(sequence.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (animation.FileCookie != sequence.FileCookie ||
      model1.FileCookie != sequence.FileCookie ||
      model2.FileCookie != sequence.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Writes file cookie immediately, before any object lookup.
  out->FileCookie = sequence.FileCookie;

  granny::Model *seq_model = FindSequenceModel(session, sequence.ObjectCookie);
  if (seq_model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Animation *anim = FindAnimation(session, animation.ObjectCookie);
  if (anim == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *m1 = FindModel(session, model1.ObjectCookie);
  if (m1 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *m2 = FindModel(session, model2.ObjectCookie);
  if (m2 == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control =
      granny::ControlCreate(anim, session->File, seq_model, m2);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Parameter 0 = file duration (start time), parameter 1 = expiry end time.
  granny::ControlSetParameter(control, 0, session->File->Duration);
  granny::ControlSetParameter(control, 1, session->File->Duration + anim->Duration);
  return RegisterControl(session, sequence.FileCookie, control,
                         sequence.ObjectCookie, out);
}

/**
 * @brief Internal implementation of GrannyAddControlledIK.
 *
 * Creates an inverse kinematics control that constrains bone positions
 * between two sequences.
 *
 * @param sequence Handle to the source sequence.
 * @param bone1 Index of the first bone in the source model.
 * @param bone2 Index of the second bone in the source model.
 * @param target Handle to the target sequence.
 * @param target_bone Index of the bone in the target model.
 * @param weight IK blending weight (0.0 to 1.0).
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannyAddControlledIK_Impl(granny_sequence sequence,
                                    uint32_t bone1, uint32_t bone2,
                                    granny_sequence target,
                                    uint32_t target_bone, double weight,
                                    ControlHandle *out) {
  granny::ResultContextPush("GrannyAddControlledIK");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAddControlledIK@40");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(sequence.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (target.FileCookie != sequence.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Writes file cookie immediately, before any object lookup.
  out->FileCookie = sequence.FileCookie;

  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *target_model =
      FindSequenceModel(session, target.ObjectCookie);
  if (target_model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (bone1 >= granny::ModelBoneCount(model) ||
      bone2 >= granny::ModelBoneCount(model) ||
      target_bone >= granny::ModelBoneCount(target_model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control =
      granny::ControlCreate(nullptr, session->File, model, target_model);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Stores the IK weight as the control duration for parameter access.
  control->Duration = weight;
  granny::ControlSetParameter(control, 0, session->File->Duration);
  return RegisterControl(session, sequence.FileCookie, control,
                         sequence.ObjectCookie, out);
}

/**
 * @brief Internal implementation of GrannyRegisterTextureConverter.
 *
 * Registers a texture converter callback for a file session.
 *
 * @param file File cookie identifying the session.
 * @param converter Pointer to the texture converter callback.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannyRegisterTextureConverter_Impl(uint32_t file, void *converter) {
  granny::ResultContextPush("GrannyRegisterTextureConverter");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyRegisterTextureConverter@8");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (converter == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  session->TextureConverter = converter;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Internal implementation of GrannyRegisterTextureHandler.
 *
 * Registers a texture handler callback for a file session.
 *
 * @param file File cookie identifying the session.
 * @param handler Pointer to the texture handler callback.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannyRegisterTextureHandler_Impl(uint32_t file, void *handler) {
  granny::ResultContextPush("GrannyRegisterTextureHandler");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyRegisterTextureHandler@8");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (handler == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  session->TextureHandler = handler;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

// SEH exception handling: The specification installs an MSVC __try/__except
// frame in each exported function to convert memory faults into GrannyUnknownError (1)
// rather than terminating the host process on invalid input pointers.
//
// Each body is compiled as a plain <Name>_Impl and the exported symbol is a
// thin guarded wrapper without C++ unwinding frames.

/**
 * @brief Adds a controlled pose to a sequence.
 *
 * Creates a pose control with the specified duration for blending
 * a static pose into the animation.
 *
 * @param sequence Handle to the sequence.
 * @param pose Handle to the pose to apply.
 * @param time Duration in seconds for the pose control.
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyAddControlledPose(granny_sequence sequence, granny_pose pose, double time, ControlHandle *out) {


  __try {
    return GrannyAddControlledPose_Impl(sequence, pose, time, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Adds a controlled rebased animation to a sequence.
 *
 * Creates a rebased animation control that blends an animation
 * relative to a reference model pose.
 *
 * @param sequence Handle to the sequence.
 * @param animation Handle to the animation.
 * @param model1 Handle to the source model.
 * @param model2 Handle to the target model for rebasing.
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyAddControlledRebasedAnimation(granny_sequence sequence, granny_animation animation, granny_model model1, granny_model model2, ControlHandle *out) {


  __try {
    return GrannyAddControlledRebasedAnimation_Impl(sequence, animation, model1, model2, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Adds a controlled IK constraint to a sequence.
 *
 * Creates an inverse kinematics control that constrains bone positions
 * between two sequences based on blending weight.
 *
 * @param sequence Handle to the source sequence.
 * @param bone1 Index of the first bone in the source model.
 * @param bone2 Index of the second bone in the source model.
 * @param target Handle to the target sequence.
 * @param target_bone Index of the bone in the target model.
 * @param weight IK blending weight (0.0 to 1.0).
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyAddControlledIK(granny_sequence sequence, uint32_t bone1, uint32_t bone2, granny_sequence target, uint32_t target_bone, double weight, ControlHandle *out) {


  __try {
    return GrannyAddControlledIK_Impl(sequence, bone1, bone2, target, target_bone, weight, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Registers a texture converter for a file session.
 *
 * Sets the callback used to convert textures during loading.
 *
 * @param file File cookie identifying the session.
 * @param converter Pointer to the texture converter callback.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyRegisterTextureConverter(uint32_t file, void *converter) {


  __try {
    return GrannyRegisterTextureConverter_Impl(file, converter);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Registers a texture handler for a file session.
 *
 * Sets the callback used to handle texture operations during playback.
 *
 * @param file File cookie identifying the session.
 * @param handler Pointer to the texture handler callback.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyRegisterTextureHandler(uint32_t file, void *handler) {


  __try {
    return GrannyRegisterTextureHandler_Impl(file, handler);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
