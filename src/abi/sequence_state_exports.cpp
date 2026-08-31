/**
 * @file sequence_state_exports.cpp
 * @brief Sequence state query and control exports.
 *
 * Provides functions to attach sequences, query and set enabled/
 * accumulating state, set world-space position, and read playback time.
 */
#include <windows.h>
#include <cstdlib>

#include <granny/abi/granny_types.h>

#include "file_object.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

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

} // namespace

extern "C" {

/** Attach one sequence to another so it is worn during evaluation.
 *  Both sequences must belong to the same file.
 *  @param sequence  The sequence to attach onto.
 *  @param worn      The sequence to be worn.
 *  @return 0 on success, error code on failure.
 */
static int GrannyWearSequence_Impl(granny_sequence sequence,
                                 granny_sequence worn) {
  granny::ResultContextPush("GrannyWearSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyWearSequence@16");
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
  if (worn.FileCookie != sequence.FileCookie) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *worn_item = FindSequenceModel(session, sequence.ObjectCookie);
  if (worn_item == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *host_character = FindSequenceModel(session, worn.ObjectCookie);
  if (host_character == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (!granny::ModelWear(host_character, worn_item)) {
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

/** Stop wearing a sequence (no-op if not worn).
 *  @param sequence  The sequence to stop wearing.
 *  @return 0 on success.
 */
static int GrannyStopWearingSequence_Impl(granny_sequence sequence) {
  granny::ResultContextPush("GrannyStopWearingSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyStopWearingSequence@8");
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
  granny::ModelStopWearing(model);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Query whether a sequence is enabled.
 *  @param sequence  Sequence handle.
 *  @param out       Receives 1 if enabled, 0 otherwise.
 *  @return 0 on success, error code on failure.
 */
static int GrannyGetSequenceEnabled_Impl(granny_sequence sequence,
                                       uint32_t *out) {
  granny::ResultContextPush("GrannyGetSequenceEnabled");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetSequenceEnabled@12");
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
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = granny::ModelGetEnabled(model);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Enable or disable a sequence.
 *  @param sequence  Sequence handle.
 *  @param enabled   Nonzero to enable, zero to disable.
 *  @return 0 on success, error code on failure.
 */
static int GrannySetSequenceEnabled_Impl(granny_sequence sequence,
                                       int enabled) {
  granny::ResultContextPush("GrannySetSequenceEnabled");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetSequenceEnabled@12");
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
  granny::ModelSetEnabled(model, enabled);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Query whether a sequence is accumulating time.
 *  @param sequence  Sequence handle.
 *  @param out       Receives 1 if accumulating, 0 otherwise.
 *  @return 0 on success, error code on failure.
 */
static int GrannyGetSequenceAccumulating_Impl(granny_sequence sequence,
                                            uint32_t *out) {
  granny::ResultContextPush("GrannyGetSequenceAccumulating");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetSequenceAccumulating@12");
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
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = granny::ModelGetAccumulating(model);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Enable or disable time accumulation for a sequence.
 *  @param sequence      Sequence handle.
 *  @param accumulating  Nonzero to accumulate, zero to reset.
 *  @return 0 on success, error code on failure.
 */
static int GrannySetSequenceAccumulating_Impl(granny_sequence sequence,
                                            int accumulating) {
  granny::ResultContextPush("GrannySetSequenceAccumulating");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetSequenceAccumulating@12");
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
  granny::ModelSetAccumulating(model, accumulating);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Set the world-space position of a sequence.
 *  @param sequence  Sequence handle.
 *  @param position  Three-element position array (x, y, z).
 *  @return 0 on success, error code on failure.
 */
int GrannySetSequencePosition_Impl(granny_sequence sequence,
                                       const float position[3]) {
  granny::ResultContextPush("GrannySetSequencePosition");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetSequencePosition@12");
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
  if (position == nullptr) {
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
  granny::ModelSetPosition(model, position);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u position=[0x%08X,0x%08X,0x%08X]",
      _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError,
      *reinterpret_cast<const uint32_t*>(&position[0]),
      *reinterpret_cast<const uint32_t*>(&position[1]),
      *reinterpret_cast<const uint32_t*>(&position[2]));
  #endif
    return _gr_log_rc;
  }
}

/** Get the current playback time for a file.
 *  @param file  File cookie.
 *  @param out   Receives the current time in seconds.
 *  @return 0 on success, error code on failure.
 */
static int GrannyGetCurrentTime_Impl(uint32_t file, double *out) {
  granny::ResultContextPush("GrannyGetCurrentTime");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetCurrentTime@8");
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
  *out = granny::FileObjectDuration(session->File);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/* SEH-guarded wrappers. Each exported symbol delegates to its _Impl body
   inside a __try/__except that converts faults into GrannyUnknownError. */

/**
 * @brief Attach one sequence to another so it is worn during evaluation.
 * @param sequence The sequence to attach onto.
 * @param worn The sequence to be worn.
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannyWearSequence(granny_sequence sequence, granny_sequence worn) {


  __try {
    return GrannyWearSequence_Impl(sequence, worn);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Stop wearing a sequence (no-op if not worn).
 * @param sequence The sequence to stop wearing.
 * @return 0 on success.
 */
int __stdcall GrannyStopWearingSequence(granny_sequence sequence) {


  __try {
    return GrannyStopWearingSequence_Impl(sequence);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Query whether a sequence is enabled.
 * @param sequence Sequence handle.
 * @param out Receives 1 if enabled, 0 otherwise.
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannyGetSequenceEnabled(granny_sequence sequence, uint32_t *out) {


  __try {
    return GrannyGetSequenceEnabled_Impl(sequence, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Enable or disable a sequence.
 * @param sequence Sequence handle.
 * @param enabled Nonzero to enable, zero to disable.
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannySetSequenceEnabled(granny_sequence sequence, int enabled) {


  __try {
    return GrannySetSequenceEnabled_Impl(sequence, enabled);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Query whether a sequence is accumulating time.
 * @param sequence Sequence handle.
 * @param out Receives 1 if accumulating, 0 otherwise.
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannyGetSequenceAccumulating(granny_sequence sequence, uint32_t *out) {


  __try {
    return GrannyGetSequenceAccumulating_Impl(sequence, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Enable or disable time accumulation for a sequence.
 * @param sequence Sequence handle.
 * @param accumulating Nonzero to accumulate, zero to reset.
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannySetSequenceAccumulating(granny_sequence sequence, int accumulating) {


  __try {
    return GrannySetSequenceAccumulating_Impl(sequence, accumulating);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Set the world-space position of a sequence.
 * @param sequence Sequence handle.
 * @param position Three-element position array (x, y, z).
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannySetSequencePosition(granny_sequence sequence, const float position[3]) {


  __try {
    return GrannySetSequencePosition_Impl(sequence, position);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Get the current playback time for a file.
 * @param file File cookie.
 * @param out Receives the current time in seconds.
 * @return 0 on success, error code on failure.
 */
int __stdcall GrannyGetCurrentTime(uint32_t file, double *out) {


  __try {
    return GrannyGetCurrentTime_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
