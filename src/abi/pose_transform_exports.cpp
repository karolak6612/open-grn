/** @file pose_transform_exports.cpp
 *  @brief Pose bone transform manipulation and copy-from-sequence exports.
 *
 *  Provides SetPoseBonePosition, SetPoseBoneOrientationQ,
 *  SetPoseBoneOrientationM, SetPoseBoneScaleShearM,
 *  CopyPoseBoneFromSequence, and CopyPoseBonesFromSequence.
 */

#include <windows.h>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "model.h"
#include "pose.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "transform_math.h"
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

/** @brief Look up a pose object by its cookie within a session.
 *  @param session Session that owns the pose.
 *  @param pose_cookie Pose registry cookie.
 *  @return Pointer to the Pose, or nullptr if not found.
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

/** @brief Look up a sequence model by its cookie within a session.
 *  @param session Session that owns the sequence.
 *  @param seq_cookie Sequence registry cookie.
 *  @return Pointer to the Model, or nullptr if not found.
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

/** @brief Copy bone local transform (position/orientation/scale-shear) from a model slot to a pose bone.
 *  @param model Source model containing bone slot data.
 *  @param src Source bone index within the model.
 *  @param pose Destination pose to receive the transform.
 *  @param dst Destination bone index within the pose.
 */
void CopyBoneLocalTransform(const granny::Model *model, uint32_t src,
                            granny::Pose *pose, uint32_t dst) {
  const float *local =
      reinterpret_cast<const float *>(model->Slots + static_cast<size_t>(src) * 300 + 0x28);
  granny::PoseSetPosition(pose, dst, local, 0);
  granny::PoseSetOrientation(pose, dst, local + 3, 0);
  granny::PoseSetScaleShear(pose, dst, local + 7, 0);
}

/** @brief Validate a composition operation code.
 *  @param operation Operation code to validate (must be 0-2).
 *  @return -1 if valid, or GrannyInvalidIndex if out of range.
 */
int ValidateOperation(uint32_t operation) {
  if (operation > 2) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  return -1;
}

} // namespace

extern "C" {

/** @brief Set the position of a bone in a pose.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param position Float[3] position vector.
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyInvalidPointer, GrannyInvalidIndex).
 */
static int GrannySetPoseBonePosition_Impl(granny_pose handle,
                                        uint32_t bone_index,
                                        const float position[3],
                                        uint32_t operation) {
  granny::ResultContextPush("GrannySetPoseBonePosition");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseBonePosition@20");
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
  if (position == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (ValidateOperation(operation) >= 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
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
  if (!granny::PoseSetPosition(pose, bone_index, position, operation)) {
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

/** @brief Set the orientation of a bone in a pose using a quaternion.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param quat Float[4] quaternion (x, y, z, w). Invalid quaternions are rejected.
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
static int GrannySetPoseBoneOrientationQ_Impl(granny_pose handle,
                                            uint32_t bone_index,
                                            const float quat[4],
                                            uint32_t operation) {
  granny::ResultContextPush("GrannySetPoseBoneOrientationQ");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseBoneOrientationQ@20");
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
  if (quat == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (ValidateOperation(operation) >= 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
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
  if (!granny::PoseSetOrientation(pose, bone_index, quat, operation)) {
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

/** @brief Set the orientation of a bone in a pose using a rotation matrix.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param matrix Float[9] 3x3 rotation matrix (row-major).
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
static int GrannySetPoseBoneOrientationM_Impl(granny_pose handle,
                                            uint32_t bone_index,
                                            const float matrix[9],
                                            uint32_t operation) {
  granny::ResultContextPush("GrannySetPoseBoneOrientationM");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseBoneOrientationM@20");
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
  if (matrix == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (ValidateOperation(operation) >= 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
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
  float quat[4];
  granny::MatrixToQuat(matrix, quat);
  if (!granny::PoseSetOrientation(pose, bone_index, quat, operation)) {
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

/** @brief Set the scale-shear matrix of a bone in a pose.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param matrix Float[9] 3x3 scale-shear matrix (row-major).
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
static int GrannySetPoseBoneScaleShearM_Impl(granny_pose handle,
                                           uint32_t bone_index,
                                           const float matrix[9],
                                           uint32_t operation) {
  granny::ResultContextPush("GrannySetPoseBoneScaleShearM");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPoseBoneScaleShearM@20");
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
  if (matrix == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (ValidateOperation(operation) >= 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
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
  if (!granny::PoseSetScaleShear(pose, bone_index, matrix, operation)) {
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

/** @brief Copy a single bone's local transform from a sequence to a pose.
 *
 *  The copy is name-based: the pose bone's name must match a bone in
 *  the sequence model.
 *
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param sequence Sequence handle (file cookie + object cookie).
 *  @param bone_index Index of the pose bone to copy into.
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyMismatchedHandles, GrannyInvalidString, GrannyUnknownError).
 */
static int GrannyCopyPoseBoneFromSequence_Impl(granny_pose handle,
                                             granny_sequence sequence,
                                             uint32_t bone_index) {
  granny::ResultContextPush("GrannyCopyPoseBoneFromSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyCopyPoseBoneFromSequence@20");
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
  if (sequence.FileCookie != handle.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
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
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (!granny::PoseBoneInRange(pose, bone_index) ||
      bone_index >= granny::ModelBoneCount(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnknownError);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  uint32_t src = 0;
  granny::GrannyString *pose_name =
      reinterpret_cast<granny::GrannyString *>(pose->BoneNames[bone_index]);
  const char *name =
      (pose_name != nullptr) ? pose_name->Data : "";
  if (!granny::ModelFindBoneByName(model, name, src)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidString);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  CopyBoneLocalTransform(model, src, pose, bone_index);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Copy all matching bones' local transforms from a sequence to a pose.
 *
 *  Iterates over every bone in the pose, finds the matching bone by name
 *  in the sequence model, and copies its local transform.
 *
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param sequence Sequence handle (file cookie + object cookie).
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyMismatchedHandles, GrannyInvalidString).
 */
static int GrannyCopyPoseBonesFromSequence_Impl(granny_pose handle,
                                              granny_sequence sequence) {
  granny::ResultContextPush("GrannyCopyPoseBonesFromSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyCopyPoseBonesFromSequence@16");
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
  if (sequence.FileCookie != handle.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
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
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  for (uint32_t i = 0; i < static_cast<uint32_t>(pose->TransformCount); ++i) {
    uint32_t src = 0;
    granny::GrannyString *pose_name =
        reinterpret_cast<granny::GrannyString *>(pose->BoneNames[i]);
    const char *name =
        (pose_name != nullptr) ? pose_name->Data : "";
    if (!granny::ModelFindBoneByName(model, name, src)) {
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidString);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    CopyBoneLocalTransform(model, src, pose, i);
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

/** @brief Set bone position with a composition operation.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param position Float[3] position vector.
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannySetPoseBonePosition(granny_pose handle, uint32_t bone_index, const float position[3], uint32_t operation) {


  __try {
    return GrannySetPoseBonePosition_Impl(handle, bone_index, position, operation);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Set bone orientation from a quaternion.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param quat Float[4] quaternion (x, y, z, w).
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannySetPoseBoneOrientationQ(granny_pose handle, uint32_t bone_index, const float quat[4], uint32_t operation) {


  __try {
    return GrannySetPoseBoneOrientationQ_Impl(handle, bone_index, quat, operation);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Set bone orientation from a rotation matrix.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param matrix Float[9] 3x3 rotation matrix (row-major).
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannySetPoseBoneOrientationM(granny_pose handle, uint32_t bone_index, const float matrix[9], uint32_t operation) {


  __try {
    return GrannySetPoseBoneOrientationM_Impl(handle, bone_index, matrix, operation);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Set bone scale-shear matrix with a composition operation.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param bone_index Index of the bone to modify.
 *  @param matrix Float[9] 3x3 scale-shear matrix (row-major).
 *  @param operation Composition operation (0 = replace).
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannySetPoseBoneScaleShearM(granny_pose handle, uint32_t bone_index, const float matrix[9], uint32_t operation) {


  __try {
    return GrannySetPoseBoneScaleShearM_Impl(handle, bone_index, matrix, operation);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Copy a single bone transform from a sequence to a pose (name-based).
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param sequence Sequence handle (file cookie + object cookie).
 *  @param bone_index Index of the pose bone to copy into.
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannyCopyPoseBoneFromSequence(granny_pose handle, granny_sequence sequence, uint32_t bone_index) {


  __try {
    return GrannyCopyPoseBoneFromSequence_Impl(handle, sequence, bone_index);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Copy all matching bone transforms from a sequence to a pose.
 *  @param handle Pose handle (file cookie + object cookie).
 *  @param sequence Sequence handle (file cookie + object cookie).
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannyCopyPoseBonesFromSequence(granny_pose handle, granny_sequence sequence) {


  __try {
    return GrannyCopyPoseBonesFromSequence_Impl(handle, sequence);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
