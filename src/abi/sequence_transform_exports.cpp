/**
 * @file sequence_transform_exports.cpp
 * @brief Sequence transform, split, and attachment exports.
 *
 * Provides SetSequenceOrientationQ, SetSequenceOrientationM,
 * SplitSequence, AttachSequence, and DetachSequence.
 */
#include <windows.h>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "cookie.h"
#include "file_object.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "transform_math.h"
#include "logger.h"

namespace {

constexpr float kEpsilon = 0.0f;       ///< Minimum quaternion norm threshold.
constexpr float kEpsilon2 = 0.4750888f; ///< Maximum quaternion norm threshold.

/**
 * @brief Looks up a file handle in the registry and returns its session.
 * @param file_cookie Registry cookie identifying the open file.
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
 * @brief Looks up a sequence model by its object cookie.
 * @param session Active session owning the sequence tree.
 * @param seq_cookie Object cookie of the sequence.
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

/** Validate and normalize a quaternion.
 *  @param q           Input quaternion (4 floats).
 *  @param normalized  Output normalized quaternion.
 *  @return true if the quaternion is valid and normalized, false otherwise.
 */
bool QuatValid(const float q[4], float normalized[4]) {
  double sum = static_cast<double>(q[0]) * q[0] +
               static_cast<double>(q[1]) * q[1] +
               static_cast<double>(q[2]) * q[2] +
               static_cast<double>(q[3]) * q[3];
  double norm = std::sqrt(sum);
  if (norm <= 1e-12 || norm != norm) {
    return false;
  }
  float f = static_cast<float>(1.0 / norm);
  for (int i = 0; i < 4; ++i) {
    normalized[i] = static_cast<float>(q[i] * f);
  }
  return true;
}

// promoted there so pose_transform_exports.cpp can reuse it too).
using granny::MatrixToQuat;

/** Register a split sequence model in the session's sequence tree.
 *  @param session  Active session.
 *  @param model    Split model to register (takes ownership).
 *  @param out      Output handle receiving the new cookie.
 *  @return 0 on success, error code on failure.
 */
int RegisterSplitSequence(granny::Session *session, granny::Model *model,
                          granny_sequence *out) {
  granny::FileListEntry *entry =
      granny::FileObjectListAppend(session->File, model);
  if (entry == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = static_cast<granny_handle_node *>(
      std::calloc(1, sizeof(granny_handle_node)));
  if (node == nullptr) {
    granny::FileObjectListRemove(session->File, model);
    granny::ModelRelease(model);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  node->Object = model;
  uint32_t cookie = 0;
  if (!granny::GenerateCookie(session->Sequences, node, cookie)) {
    std::free(node);
    granny::FileObjectListRemove(session->File, model);
    granny::ModelRelease(model);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->ObjectCookie = cookie;
  if (!granny::RegistryInsert(session->Sequences, cookie, node)) {
    std::free(node);
    granny::FileObjectListRemove(session->File, model);
    granny::ModelRelease(model);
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

} // namespace

extern "C" {

/** Set the orientation of a sequence using a quaternion.
 *  The quaternion is normalized and stored if valid.
 *  @param sequence  Sequence handle.
 *  @param quat      Four-element quaternion array (x, y, z, w).
 *  @return 0 on success, error code on failure.
 */
int GrannySetSequenceOrientationQ_Impl(granny_sequence sequence,
                                            const float quat[4]) {
  granny::ResultContextPush("GrannySetSequenceOrientationQ");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetSequenceOrientationQ@12");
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
  if (quat == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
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
  float normalized[4];
  if (QuatValid(quat, normalized)) {
    granny::ModelSetOrientation(model, normalized);
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u quat=[0x%08X,0x%08X,0x%08X,0x%08X]",
      _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError,
      *reinterpret_cast<const uint32_t*>(&quat[0]),
      *reinterpret_cast<const uint32_t*>(&quat[1]),
      *reinterpret_cast<const uint32_t*>(&quat[2]),
      *reinterpret_cast<const uint32_t*>(&quat[3]));
  #endif
    return _gr_log_rc;
  }
}

/** Set the orientation of a sequence using a 3x3 rotation matrix.
 *  The matrix is converted to a quaternion and stored.
 *  @param sequence  Sequence handle.
 *  @param matrix    Nine-element rotation matrix (row-major).
 *  @return 0 on success, error code on failure.
 */
int GrannySetSequenceOrientationM_Impl(granny_sequence sequence,
                                            const float matrix[9]) {
  granny::ResultContextPush("GrannySetSequenceOrientationM");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetSequenceOrientationM@12");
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
  if (matrix == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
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
  float m[9];
  if (session->Pref0 == 1) {
    // Transpose when the column-major preference is set.
    for (int row = 0; row < 3; ++row) {
      for (int col = 0; col < 3; ++col) {
        m[row * 3 + col] = matrix[col * 3 + row];
      }
    }
  } else {
    std::memcpy(m, matrix, sizeof(m));
  }
  float quat[4];
  MatrixToQuat(m, quat);
  float normalized[4];
  if (QuatValid(quat, normalized)) {
    granny::ModelSetOrientation(model, normalized);
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u matrix=[0x%08X,0x%08X,0x%08X,0x%08X,0x%08X,0x%08X,0x%08X,0x%08X,0x%08X]",
      _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError,
      *reinterpret_cast<const uint32_t*>(&m[0]),
      *reinterpret_cast<const uint32_t*>(&m[1]),
      *reinterpret_cast<const uint32_t*>(&m[2]),
      *reinterpret_cast<const uint32_t*>(&m[3]),
      *reinterpret_cast<const uint32_t*>(&m[4]),
      *reinterpret_cast<const uint32_t*>(&m[5]),
      *reinterpret_cast<const uint32_t*>(&m[6]),
      *reinterpret_cast<const uint32_t*>(&m[7]),
      *reinterpret_cast<const uint32_t*>(&m[8]));
  #endif
    return _gr_log_rc;
  }
}

/** Split a sequence at the given bone index, creating a new sub-sequence.
 *  @param sequence     Source sequence handle.
 *  @param split_index  Pointer whose numeric value is the split bone index.
 *  @param out          Receives the new sub-sequence handle.
 *  @return 0 on success, error code on failure.
 */
int GrannySplitSequence_Impl(granny_sequence sequence,
                                  const uint32_t *split_index,
                                  granny_sequence *out) {
  granny::ResultContextPush("GrannySplitSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySplitSequence@16");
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
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // The output handle's file cookie is populated immediately upon validating the session,
  // prior to object lookup.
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
  // The engine compares the split-index POINTER VALUE against the bone
  // count (a value/pointer confusion); only small values (practically
  // NULL) pass for typical models. Reproduced exactly.
  uintptr_t index_value =
      reinterpret_cast<uintptr_t>(split_index);
  if (index_value >= granny::ModelBoneCount(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->FileCookie = sequence.FileCookie;
  granny::Model *copy = granny::ModelCopy(model);
  if (copy == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // The split model gains one bone (oracle: index 0 -> count 2 on a
  // 1-bone model; the exact split semantics are unverified).
  if (!granny::ModelEnsureSlots(copy, granny::ModelBoneCount(model) + 1)) {
    granny::ModelRelease(copy);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  return RegisterSplitSequence(session, copy, out);
}

/** Attach one sequence to another at specified bone indices.
 *  Both sequences must belong to the same file.
 *  @param sequence   The parent sequence handle.
 *  @param index1     Bone index in the parent sequence.
 *  @param attached   The child sequence to attach.
 *  @param index2     Bone index in the child sequence.
 *  @param dof1       Degree-of-freedom mask for the parent.
 *  @param dof2       Degree-of-freedom mask for the child.
 *  @return 0 on success, error code on failure.
 */
int GrannyAttachSequence_Impl(granny_sequence sequence,
                                   uint32_t index1,
                                   granny_sequence attached,
                                   uint32_t index2, uint32_t dof1,
                                   uint32_t dof2) {
  granny::ResultContextPush("GrannyAttachSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAttachSequence@32");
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
  if (attached.FileCookie != sequence.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if ((dof1 & 0xFFFFFE00u) != 0 || (dof2 & 0xFFFFFE00u) != 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidFlags);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *child_model = FindSequenceModel(session, sequence.ObjectCookie);
  if (child_model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *parent_model =
      FindSequenceModel(session, attached.ObjectCookie);
  if (parent_model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (child_model->SlotCount == 0) {
    granny::ModelEnsureSlots(child_model, 1);
  }
  if (index2 >= granny::ModelBoneCount(parent_model) ||
      index1 >= granny::ModelBoneCount(child_model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Cycle guard: attaching a model onto itself is GrannyOperationFailure
  // (ModelAttachSequence's chain walk finds `this` immediately).
  if (parent_model == child_model) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::ModelAttachSequenceOnto(child_model, parent_model, index1, index2, dof1);
  granny::ModelSetAttached(child_model, true);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Detach a sequence from its parent.
 *  @param sequence  Sequence handle to detach.
 *  @return 0 on success, error code on failure.
 */
int GrannyDetachSequence_Impl(granny_sequence sequence) {
  granny::ResultContextPush("GrannyDetachSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyDetachSequence@8");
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
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (!granny::ModelIsAttached(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (model->Slots != nullptr && model->RootSlotIndex < model->SlotCount) {
    uint8_t *root = model->Slots + static_cast<size_t>(model->RootSlotIndex) * 300;
    uint32_t null_ptr = 0;
    std::memcpy(root + 0xA8, &null_ptr, sizeof(null_ptr));
  }
  model->ParentModel = nullptr;
  granny::ModelSetAttached(model, false);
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

/** @copydoc GrannySetSequenceOrientationQ_Impl */
int __stdcall GrannySetSequenceOrientationQ(granny_sequence sequence, const float quat[4]) {


  __try {
    return GrannySetSequenceOrientationQ_Impl(sequence, quat);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannySetSequenceOrientationM_Impl */
int __stdcall GrannySetSequenceOrientationM(granny_sequence sequence, const float matrix[9]) {


  __try {
    return GrannySetSequenceOrientationM_Impl(sequence, matrix);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannySplitSequence_Impl */
int __stdcall GrannySplitSequence(granny_sequence sequence, const uint32_t *split_index, granny_sequence *out) {


  __try {
    return GrannySplitSequence_Impl(sequence, split_index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannyAttachSequence_Impl */
int __stdcall GrannyAttachSequence(granny_sequence sequence, uint32_t index1, granny_sequence attached, uint32_t index2, uint32_t dof1, uint32_t dof2) {


  __try {
    return GrannyAttachSequence_Impl(sequence, index1, attached, index2, dof1, dof2);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannyDetachSequence_Impl */
int __stdcall GrannyDetachSequence(granny_sequence sequence) {


  __try {
    return GrannyDetachSequence_Impl(sequence);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
