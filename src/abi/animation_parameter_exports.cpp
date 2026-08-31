/** @file animation_parameter_exports.cpp
 *  @brief Animation parameter and control lifecycle exports.
 *
 *  Provides exports for querying/setting animation parameters,
 *  checking control expiration, and releasing or removing
 *  controlled animations from a session.
 */

#include <windows.h>
#include <cstdlib>

#include <granny/abi/granny_types.h>

#include "control.h"
#include "file_object.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/** @brief Find the session associated with a file cookie.
 *  @param file_cookie Cookie identifying the opened file.
 *  @return Pointer to the Session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/** @brief 12-byte control handle layout. */


/** @brief Find a control by cookie within a session.
 *  @param session  Session that owns the control registry.
 *  @param cookie   Control cookie to look up.
 *  @return Pointer to the Control, or nullptr if not found.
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

} // namespace

extern "C" {

/** @brief Internal implementation of GrannyGetAnimationParameter.
 *  @param handle    12-byte control handle.
 *  @param parameter Parameter index (0..8).
 *  @param out       Receives the parameter value on success.
 *  @return Result code: GrannyOK (0) on success.
 */
static int GrannyGetAnimationParameter_Impl(ControlHandle handle,
                                           uint32_t parameter, double *out) {
  granny::ResultContextPush("GrannyGetAnimationParameter");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetAnimationParameter@20");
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
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (parameter > 8) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control = FindControl(session, handle.ControlCookie);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  double value = 0;
  if (!granny::ControlGetParameter(control, parameter, value)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = value;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannySetAnimationParameter.
 *  @param handle    12-byte control handle.
 *  @param parameter Parameter index (0..8).
 *  @param value     New value to assign.
 *  @return Result code: GrannyOK (0) on success.
 */
static int GrannySetAnimationParameter_Impl(ControlHandle handle,
                                           uint32_t parameter, double value) {
  granny::ResultContextPush("GrannySetAnimationParameter");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetAnimationParameter@24");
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
  if (parameter > 8) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control = FindControl(session, handle.ControlCookie);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  const double file_time = granny::FileObjectDuration(session->File);
  if (!granny::ControlSetParameter(control, parameter, value, file_time)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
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

/** @brief Internal implementation of GrannyHasControlExpired.
 *
 *  Checks whether the control's end time (parameter 1) is strictly
 *  less than the file's current duration.
 *
 *  @param handle  12-byte control handle.
 *  @param out     Receives 1 if expired, 0 otherwise.
 *  @return Result code: GrannyOK (0) on success.
 */
static int GrannyHasControlExpired_Impl(ControlHandle handle, uint32_t *out) {
  granny::ResultContextPush("GrannyHasControlExpired");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyHasControlExpired@16");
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
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Control *control = FindControl(session, handle.ControlCookie);
  if (control == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  double time = 0;
  granny::ControlGetParameter(control, 1, time);
  *out = (time < session->File->Duration) ? 1u : 0u;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyReleaseControlledAnimation.
 *
 *  Removes the control from the session registry, detaches it from
 *  the file's control list, and releases all associated resources.
 *
 *  @param handle  12-byte control handle.
 *  @return Result code: GrannyOK (0) on success.
 */
static int GrannyReleaseControlledAnimation_Impl(ControlHandle handle) {
  granny::ResultContextPush("GrannyReleaseControlledAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyReleaseControlledAnimation@12");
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
  granny_registry_node *entry = nullptr;
  if (!granny::RegistryRemove(session->Controls, handle.ControlCookie,
                              &entry)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node =
      static_cast<granny_handle_node *>(entry->Value);
  if (node != nullptr) {
    granny::Control *control =
        static_cast<granny::Control *>(node->Object);
    if (control != nullptr) {
      granny::ControlSetUncontrolled(control, true);
    }
    std::free(node);
  }
  std::free(entry);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyRemoveControlledAnimation.
 *
 *  Validates both the sequence and control cookies, then removes
 *  and releases the control from the session.
 *
 *  @param handle  12-byte control handle (file, sequence, control).
 *  @return Result code: GrannyOK (0) on success.
 */
static int GrannyRemoveControlledAnimation_Impl(ControlHandle handle) {
  granny::ResultContextPush("GrannyRemoveControlledAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyRemoveControlledAnimation@12");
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
  granny_registry_node *seq =
      granny::RegistryFind(session->Sequences, handle.SequenceCookie);
  if (seq == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_registry_node *entry = nullptr;
  if (!granny::RegistryRemove(session->Controls, handle.ControlCookie,
                              &entry)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node =
      static_cast<granny_handle_node *>(entry->Value);
  if (node != nullptr) {
    granny::Control *control =
        static_cast<granny::Control *>(node->Object);
    granny::FileObjectList2Remove(session->File, control);
    granny::ControlRelease(control);
    std::free(node);
  }
  std::free(entry);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyRemoveUncontrolledAnimations.
 *
 *  Walks the file's control list and releases every control that is
 *  not associated with any active sequence.
 *
 *  @param sequence  Sequence handle identifying the session.
 *  @return Result code: GrannyOK (0) on success.
 */
static int GrannyRemoveUncontrolledAnimations_Impl(granny_sequence sequence) {
  granny::ResultContextPush("GrannyRemoveUncontrolledAnimations");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyRemoveUncontrolledAnimations@8");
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
  granny_registry_node *seq =
      granny::RegistryFind(session->Sequences, sequence.ObjectCookie);
  if (seq == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::FileObjectCleanupControls(session->File, true);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Get an animation parameter value from a control.
 *
 *  Retrieves the value of a specific parameter (0..8) from the
 *  specified animation control.
 *
 *  @param handle    12-byte control handle {file, sequence, control}.
 *  @param parameter Parameter index (0..8).
 *  @param out       Receives the current parameter value.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyGetAnimationParameter(ControlHandle handle, uint32_t parameter, double *out) {


  __try {
    return GrannyGetAnimationParameter_Impl(handle, parameter, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Set an animation parameter value on a control.
 *
 *  Stores a new value for the specified parameter (0..8) in the
 *  animation control.
 *
 *  @param handle    12-byte control handle {file, sequence, control}.
 *  @param parameter Parameter index (0..8).
 *  @param value     New value to assign.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannySetAnimationParameter(ControlHandle handle, uint32_t parameter, double value) {


  __try {
    return GrannySetAnimationParameter_Impl(handle, parameter, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Check whether a control has expired.
 *
 *  A control is expired when its end time (parameter 1) is strictly
 *  less than the file's current duration.
 *
 *  @param handle  12-byte control handle {file, sequence, control}.
 *  @param out     Receives 1 if expired, 0 otherwise.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyHasControlExpired(ControlHandle handle, uint32_t *out) {


  __try {
    return GrannyHasControlExpired_Impl(handle, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Release a controlled animation.
 *
 *  Removes the control from the session and file control lists,
 *  then releases all associated resources.
 *
 *  @param handle  12-byte control handle {file, sequence, control}.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyReleaseControlledAnimation(ControlHandle handle) {


  __try {
    return GrannyReleaseControlledAnimation_Impl(handle);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Remove a controlled animation by sequence and control cookies.
 *
 *  Validates both cookies against the session registries before
 *  removing and releasing the control.
 *
 *  @param handle  12-byte control handle {file, sequence, control}.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyRemoveControlledAnimation(ControlHandle handle) {


  __try {
    return GrannyRemoveControlledAnimation_Impl(handle);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Remove all uncontrolled animations from a sequence's file.
 *
 *  Walks the file's control list and releases every control not
 *  associated with an active sequence.
 *
 *  @param sequence  Sequence handle identifying the session.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyRemoveUncontrolledAnimations(granny_sequence sequence) {


  __try {
    return GrannyRemoveUncontrolledAnimations_Impl(sequence);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
