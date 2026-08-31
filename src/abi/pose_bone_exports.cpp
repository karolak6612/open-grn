/** @file
 * @brief Pose bone naming and relative-transform exports.
 *
 * Provides exported functions for assigning names to pose bones,
 * looking up bone indices by name, and toggling relative-transform mode.
 */
#include <windows.h>
#include <granny/abi/granny_types.h>

#include "pose.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/** @brief Look up a session by its file cookie.
 *  @param file_cookie The file registry key.
 *  @return Pointer to the session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/** @brief Look up a pose by its object cookie within a session.
 *  @param session  Active session owning the pose registry.
 *  @param pose_cookie Pose registry key.
 *  @return Pointer to the pose, or nullptr if not found.
 */
granny::Pose *FindPose(granny::Session *session, uint32_t pose_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Poses, pose_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle_node =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Pose *>(handle_node->Object);
}

} // namespace

extern "C" {

/** @brief Internal implementation of GrannySetPoseBoneName.
 *
 *  @param handle     Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to name.
 *  @param name       Null-terminated name string.
 *  @return Result code.
 */
/** @brief Internal implementation of GrannySetPoseBoneName.
 *  @param handle    Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to name.
 *  @param name      Null-terminated string to assign.
 *  @return Result code.
 */
static int GrannySetPoseBoneName_Impl(granny_pose handle, uint32_t bone_index,
                                    const char *name) {
  granny::ResultContextPush("GrannySetPoseBoneName");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseBoneName@16");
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
  if (name == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Pose *pose = FindPose(session, handle.ObjectCookie);
  if (pose == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (!granny::PoseSetBoneName(pose, bone_index, name)) {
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

/** @brief Internal implementation of GrannyGetPoseBoneIndexFromName.
 *
 *  @param handle    Pose handle (file cookie + object cookie).
 *  @param name      Null-terminated name to search for.
 *  @param out_index Receives the matching bone index on success.
 *  @return Result code.
 */
/** @brief Internal implementation of GrannyGetPoseBoneIndexFromName.
 *  @param handle    Pose handle (file cookie + object cookie).
 *  @param name      Null-terminated string to search for.
 *  @param out_index Receives the matching bone index on success.
 *  @return Result code.
 */
static int GrannyGetPoseBoneIndexFromName_Impl(granny_pose handle,
                                             const char *name,
                                             uint32_t *out_index) {
  granny::ResultContextPush("GrannyGetPoseBoneIndexFromName");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetPoseBoneIndexFromName@16");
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
  if (name == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out_index == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Pose *pose = FindPose(session, handle.ObjectCookie);
  if (pose == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  uint32_t index = 0;
  if (!granny::PoseFindBoneByName(pose, name, index)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidString);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out_index = index;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannySetPoseRelative.
 *
 *  @param handle   Pose handle (file cookie + object cookie).
 *  @param relative Non-zero to enable relative mode.
 *  @return Result code.
 */
/** @brief Internal implementation of GrannySetPoseRelative.
 *  @param handle   Pose handle (file cookie + object cookie).
 *  @param relative Non-zero to enable relative mode.
 *  @return Result code.
 */
static int GrannySetPoseRelative_Impl(granny_pose handle, int relative) {
  granny::ResultContextPush("GrannySetPoseRelative");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseRelative@12");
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
  granny::Pose *pose = FindPose(session, handle.ObjectCookie);
  if (pose == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::PoseSetRelative(pose, relative != 0);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief SEH guard wrapper.
 *
 *  The standard installs an MSVC __try/__except frame in each exported
 *  function and converts a fault into a result code rather than letting
 *  it escape. Each body is compiled as a plain Impl function and the
 *  exported symbol is a thin guarded wrapper.
 */

/** @brief Assigns a name to a bone in a pose.
 *
 * @param handle The pose handle (file cookie + object cookie).
 * @param bone_index Index of the bone to name.
 * @param name Null-terminated string to assign as the bone name.
 * @return GrannyOK on success, or an error code for invalid handles,
 *         null pointers, or out-of-range bone indices.
 */
int __stdcall GrannySetPoseBoneName(granny_pose handle, uint32_t bone_index, const char *name) {


  __try {
    return GrannySetPoseBoneName_Impl(handle, bone_index, name);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Looks up a bone index by its name within a pose.
 *
 * @param handle The pose handle (file cookie + object cookie).
 * @param name Null-terminated string to search for.
 * @param out_index Receives the index of the matching bone on success.
 * @return GrannyOK on success, GrannyInvalidString if the name was not
 *         found, or an error code for invalid handles or null pointers.
 */
int __stdcall GrannyGetPoseBoneIndexFromName(granny_pose handle, const char *name, uint32_t *out_index) {


  __try {
    return GrannyGetPoseBoneIndexFromName_Impl(handle, name, out_index);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Sets whether a pose uses relative (local) transforms.
 *
 * @param handle The pose handle (file cookie + object cookie).
 * @param relative Non-zero to enable relative mode, zero to disable.
 * @return GrannyOK on success, or an error code for invalid handles.
 */
int __stdcall GrannySetPoseRelative(granny_pose handle, int relative) {


  __try {
    return GrannySetPoseRelative_Impl(handle, relative);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
