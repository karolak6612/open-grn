/**
 * @file userdata_exports.cpp
 * @brief File-level user-data slot get/set exports.
 *
 * Provides the public API for reading and writing per-file user-data
 * slots (8 DWORD values stored in the session).
 */
#include <windows.h>
#include <granny/abi/granny_types.h>

#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/**
 * @brief Looks up a file handle in the registry and returns its session.
 *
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

} // namespace

extern "C" {

/**
 * @brief Internal implementation of GrannyGetUserData.
 *
 * @param[in]  file  Registry cookie of the open file.
 * @param[in]  index User-data slot index (0-7).
 * @param[out] out   Receives the slot value.
 * @return Result code: 0 on success, 6 for invalid handle, 7 for invalid
 *         index, or 5 for null output pointer.
 */
static int GrannyGetUserData_Impl(uint32_t file, uint32_t index, uint32_t *out) {
  granny::ResultContextPush("GrannyGetUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetUserData@12");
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
  *out = session->UserData[index];
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Internal implementation of GrannySetUserData.
 *
 * @param[in] file  Registry cookie of the open file.
 * @param[in] index User-data slot index (0-7).
 * @param[in] value New value to store in the slot.
 * @return Result code: 0 on success, 6 for invalid handle, or 7 for
 *         invalid index.
 */
static int GrannySetUserData_Impl(uint32_t file, uint32_t index, uint32_t value) {
  granny::ResultContextPush("GrannySetUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetUserData@12");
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
  if (index > 7) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  session->UserData[index] = value;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @name SEH-guarded export wrappers
 *  @{
 *  Each exported function wraps its _Impl body in a __try/__except frame
 *  that converts faults into result codes, so callers survive access
 *  violations on bad pointers.
 */

/**
 * @brief SEH-guarded wrapper for reading a user-data slot value.
 *
 * @param[in]  file  Registry cookie of the open file.
 * @param[in]  index User-data slot index (0-7).
 * @param[out] out   Receives the slot value.
 * @return Result code: 0 on success, or GrannyUnknownError on exception.
 */
int __stdcall GrannyGetUserData(uint32_t file, uint32_t index, uint32_t *out) {


  __try {
    return GrannyGetUserData_Impl(file, index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief SEH-guarded wrapper for writing a user-data slot.
 *
 * @param[in] file  Registry cookie of the open file.
 * @param[in] index User-data slot index (0-7).
 * @param[in] value New value to store in the slot.
 * @return Result code: 0 on success, or GrannyUnknownError on exception.
 */
int __stdcall GrannySetUserData(uint32_t file, uint32_t index, uint32_t value) {


  __try {
    return GrannySetUserData_Impl(file, index, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @} */

} // extern "C"
