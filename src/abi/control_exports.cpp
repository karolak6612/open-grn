/**
 * @file control_exports.cpp
 * @brief Exports for the animation control subsystem.
 *
 * Provides functions to add animations to sequences and set control
 * priorities. Controls manage how animations are blended and evaluated
 * during playback.
 */

#include <windows.h>
#include <cstdlib>

#include <granny/abi/granny_types.h>

#include "control.h"
#include "cookie.h"
#include "file_object.h"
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
 * @brief Finds a control object by cookie.
 * @param session The session containing the control registry.
 * @param cookie The cookie identifying the control.
 * @return Pointer to the control, or nullptr if not found.
 */
granny::Control *FindControl(granny::Session *session, uint32_t cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Controls, cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Control *>(handle->Object);
}

/**
 * @brief 12-byte control handle structure.
 *
 * Returned to callers to reference a specific control within a session.
 */


} // namespace

extern "C" {

/**
 * @brief Internal implementation of GrannyAddAnimation.
 *
 * Creates an uncontrolled animation binding between a sequence and
 * animation. The binding is added to the file's control list but
 * no handle is returned to the caller.
 *
 * @param sequence Handle to the sequence.
 * @param animation Handle to the animation.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannyAddAnimation_Impl(granny_sequence sequence,
                                 granny_animation animation) {
  granny::ResultContextPush("GrannyAddAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAddAnimation@16");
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
  if (animation.FileCookie != sequence.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Animation *anim =
      FindAnimation(session, animation.ObjectCookie);
  if (anim == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Creates an uncontrolled animation binding. The control is appended
  // to the file's control list and marked expired from creation.
  granny::Control *control =
      granny::ControlCreate(anim, session->File, model, model);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::ControlSetParameter(control, 0, session->File->Duration);
  granny::ControlSetParameter(control, 1, anim->Duration);
  granny::ControlSetUncontrolled(control, true);
  if (granny::FileObjectList2Append(session->File, control) == nullptr) {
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

/**
 * @brief Internal implementation of GrannyAddControlledAnimation.
 *
 * Creates a controlled animation binding and returns a handle to
 * the caller for parameter access.
 *
 * @param sequence Handle to the sequence.
 * @param animation Handle to the animation.
 * @param out Pointer to receive the control handle.
 * @return Result code: 0 on success, error code on failure.
 */
extern "C" int GrannyAddControlledAnimation_Impl(granny_sequence sequence,
                                           granny_animation animation,
                                           ControlHandle *out) {
  granny::ResultContextPush("GrannyAddControlledAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAddControlledAnimation@20");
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
  if (animation.FileCookie != sequence.FileCookie) {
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
  granny::Animation *anim =
      FindAnimation(session, animation.ObjectCookie);
  if (anim == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  granny::Control *control =
      granny::ControlCreate(anim, session->File, model, model);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::ModelSetAccumulating(model, 1);
  if (model != nullptr && model->Slots != nullptr && model->RootSlotIndex < model->SlotCount) {
    const float *seq_pos = reinterpret_cast<const float *>(reinterpret_cast<const uint8_t *>(model) + 0x1C);
    const float *seq_quat = reinterpret_cast<const float *>(reinterpret_cast<const uint8_t *>(model) + 0x28);
    if (seq_pos[0] != 0.0f || seq_pos[1] != 0.0f || seq_pos[2] != 0.0f ||
        seq_quat[0] != 0.0f || seq_quat[1] != 0.0f || seq_quat[2] != 0.0f || seq_quat[3] != 1.0f) {
      uint8_t *root_slot = model->Slots + static_cast<size_t>(model->RootSlotIndex) * 300;
      float *root_pos = reinterpret_cast<float *>(root_slot + 0xAC);
      root_pos[0] = seq_pos[0]; root_pos[1] = seq_pos[1]; root_pos[2] = seq_pos[2];
      float *root_quat = reinterpret_cast<float *>(root_slot + 0xB8);
      root_quat[0] = seq_quat[0]; root_quat[1] = seq_quat[1]; root_quat[2] = seq_quat[2]; root_quat[3] = seq_quat[3];
    }
  }
  // Parameter 0 = file duration (start time), parameter 1 = expiry end time.
  granny::ControlSetParameter(control, 0, session->File->Duration);
  granny::ControlSetParameter(control, 1, session->File->Duration + anim->Duration);
  const char *aname = (anim && anim->FileName && anim->FileName->Data) ? anim->FileName->Data : ((anim && anim->Name && anim->Name->Data) ? anim->Name->Data : "<anim>");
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

  granny_handle_node *node = static_cast<granny_handle_node *>(
      std::calloc(1, sizeof(granny_handle_node)));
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
  out->FileCookie = sequence.FileCookie;
  out->SequenceCookie = sequence.ObjectCookie;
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

/**
 * @brief Internal implementation of GrannySetControlPriority.
 *
 * Sets the evaluation priority for a control, affecting blend ordering.
 *
 * @param handle Control handle obtained from GrannyAddControlledAnimation.
 * @param priority New priority value for the control.
 * @return Result code: 0 on success, error code on failure.
 */
static int GrannySetControlPriority_Impl(ControlHandle handle, float priority) {
  granny::ResultContextPush("GrannySetControlPriority");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetControlPriority@16");
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(handle.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control =
      FindControl(session, handle.ControlCookie);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::ControlSetPriority(control, priority);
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
 * @brief Adds an animation to a sequence without returning a control handle.
 *
 * Creates an uncontrolled animation binding that participates in
 * per-frame advancement but cannot be manipulated by the caller.
 *
 * @param sequence Handle to the sequence to animate.
 * @param animation Handle to the animation to apply.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyAddAnimation(granny_sequence sequence, granny_animation animation) {


  __try {
    return GrannyAddAnimation_Impl(sequence, animation);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Adds a controlled animation to a sequence.
 *
 * Creates a controlled animation binding and returns a handle for
 * parameter access and priority control.
 *
 * @param sequence Handle to the sequence to animate.
 * @param animation Handle to the animation to apply.
 * @param out Pointer to receive the 12-byte control handle.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannyAddControlledAnimation(granny_sequence sequence, granny_animation animation, ControlHandle *out) {


  __try {
    return GrannyAddControlledAnimation_Impl(sequence, animation, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Sets the evaluation priority of a control.
 *
 * Controls with higher priority are evaluated first during blending.
 *
 * @param handle Control handle obtained from GrannyAddControlledAnimation.
 * @param priority New priority value.
 * @return Result code: 0 on success, error code on failure.
 */
int __stdcall GrannySetControlPriority(ControlHandle handle, float priority) {


  __try {
    return GrannySetControlPriority_Impl(handle, priority);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
