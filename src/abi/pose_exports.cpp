/** @file pose_exports.cpp
 *  @brief Pose handle lifecycle and per-pose user data exports.
 *
 *  Provides OpenPose, ClosePose, GetPoseUserData, and SetPoseUserData
 *  for managing pose objects and their per-handle data slots.
 */

#include <windows.h>
#include <cstdlib>

#include <granny/abi/granny_types.h>

#include "cookie.h"
#include "pose.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/** @brief Look up a session by its file cookie.
 *  @param file_cookie File registry cookie.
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

/** @brief Look up the pose handle node for a given pose cookie.
 *  @param session Session that owns the pose.
 *  @param pose_cookie Pose registry cookie.
 *  @return Pointer to the 0x24-byte handle node, or nullptr if not found.
 */
granny_handle_node *FindPoseHandleNode(granny::Session *session,
                                       uint32_t pose_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Poses, pose_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny_handle_node *>(node->Value);
}

} // namespace

extern "C" {

/** @brief Create a new pose object with the specified bone count.
 *  @param file File handle cookie.
 *  @param bone_count Number of bones in the pose.
 *  @param[out] out Pointer to receive the pose handle (file cookie + object cookie).
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyInvalidPointer, GrannyOutOfMemory, GrannyOutOfHandles).
 */
static int GrannyOpenPose_Impl(uint32_t file, uint32_t bone_count,
                             granny_pose *out) {
  granny::ResultContextPush("GrannyOpenPose");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyOpenPose@12 file=0x%08X bone_count=%u", file, bone_count);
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
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->FileCookie = file;

  granny::Pose *pose = granny::PoseCreate(bone_count);
  granny_handle_node *node = static_cast<granny_handle_node *>(
      std::calloc(1, sizeof(granny_handle_node)));
  if (node == nullptr) {
    if (pose != nullptr) {
      granny::PoseRelease(pose);
    }
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  node->Object = pose;

  uint32_t cookie = 0;
  if (!granny::GenerateCookie(session->Poses, node, cookie)) {
    std::free(node);
    if (pose != nullptr) {
      granny::PoseRelease(pose);
    }
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->ObjectCookie = cookie;
  if (!granny::RegistryInsert(session->Poses, cookie, node)) {
    std::free(node);
    if (pose != nullptr) {
      granny::PoseRelease(pose);
    }
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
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

/** @brief Close and release a previously opened pose.
 *  @param handle Pose handle to close (file cookie + object cookie).
 *  @return GrannyOK on success, or GrannyInvalidHandle if the pose is not registered.
 */
static int GrannyClosePose_Impl(granny_pose handle) {
  granny::ResultContextPush("GrannyClosePose");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyClosePose@8");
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
  granny_registry_node *entry = nullptr;
  if (!granny::RegistryRemove(session->Poses, handle.ObjectCookie, &entry)) {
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
    granny::PoseRelease(static_cast<granny::Pose *>(node->Object));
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

/** @brief Read a user data slot from a pose handle.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param index Slot index (0-7).
 *  @param[out] out Pointer to receive the slot value.
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyInvalidIndex, GrannyInvalidPointer).
 */
static int GrannyGetPoseUserData_Impl(granny_pose handle, uint32_t index,
                                    uint32_t *out) {
  granny::ResultContextPush("GrannyGetPoseUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetPoseUserData@16");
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
  if (index > 7) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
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
  granny_handle_node *node =
      FindPoseHandleNode(session, handle.ObjectCookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = *granny::PoseUserData(node->Tag, index);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Write to a user data slot on a pose handle.
 *
 *  Note: The standard implementation is a validated no-op — the slot is
 *  not actually written by the legacy code.
 *
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param index Slot index (0-7).
 *  @param value Value to store (ignored in the standard implementation).
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyInvalidIndex).
 */
static int GrannySetPoseUserData_Impl(granny_pose handle, uint32_t index,
                                    uint32_t value) {
  (void)value;
  granny::ResultContextPush("GrannySetPoseUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseUserData@16");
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
  if (index > 7) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node =
      FindPoseHandleNode(session, handle.ObjectCookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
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

/** @brief SEH-guarded wrapper: each exported symbol catches structured
 *  exceptions and returns GrannyUnknownError instead of faulting.
 */

/** @brief Create a new pose.
 *  @param file File handle cookie.
 *  @param bone_count Number of bones in the pose.
 *  @param[out] out Pointer to receive the pose handle.
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannyOpenPose(uint32_t file, uint32_t bone_count, granny_pose *out) {


  __try {
    return GrannyOpenPose_Impl(file, bone_count, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Close and release a pose.
 *  @param handle Pose handle to close.
 *  @return GrannyOK on success, or GrannyInvalidHandle.
 */
int __stdcall GrannyClosePose(granny_pose handle) {


  __try {
    return GrannyClosePose_Impl(handle);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Read a user data slot from a pose.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param index Slot index (0-7).
 *  @param[out] out Pointer to receive the slot value.
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannyGetPoseUserData(granny_pose handle, uint32_t index, uint32_t *out) {


  __try {
    return GrannyGetPoseUserData_Impl(handle, index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Write to a user data slot on a pose (validated no-op).
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param index Slot index (0-7).
 *  @param value Value to store (ignored by the standard implementation).
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannySetPoseUserData(granny_pose handle, uint32_t index, uint32_t value) {


  __try {
    return GrannySetPoseUserData_Impl(handle, index, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
