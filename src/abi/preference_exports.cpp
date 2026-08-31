/**
 * @file preference_exports.cpp
 * @brief Session preference get/set exports.
 *
 * Provides the public API for reading and writing per-file preference
 * values (four boolean-style slots stored in the session).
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
 * @brief Internal implementation of GrannyGetPreference.
 *
 * @param[in]  file       Registry cookie of the open file.
 * @param[in]  preference Preference index (0-3).
 * @param[out] out        Receives the preference value.
 * @return Result code: 0 on success, 6 for invalid handle, 7 for invalid
 *         index, or 5 for null output pointer.
 */
static int GrannyGetPreference_Impl(uint32_t file, uint32_t preference,
                                   uint32_t *out) {
  granny::ResultContextPush("GrannyGetPreference");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetPreference@12");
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
  if (preference > 3) {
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
  *out = granny::SessionGetPreference(session, preference);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Internal implementation of GrannySetPreference.
 *
 * @param[in] file       Registry cookie of the open file.
 * @param[in] preference Preference index (0-3).
 * @param[in] value      New value (slots 0-2 accept only 0 or 1).
 * @return Result code: 0 on success, 6 for invalid handle, 7 for invalid
 *         index, or 8 for invalid flags.
 */
static int GrannySetPreference_Impl(uint32_t file, uint32_t preference,
                                   uint32_t value) {
  granny::ResultContextPush("GrannySetPreference");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetPreference@12");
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
  if (preference > 3) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (!granny::SessionSetPreference(session, preference, value)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidFlags);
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

/** @name SEH-guarded export wrappers
 *  @{
 *  Each exported function wraps its _Impl body in a __try/__except frame
 *  that converts faults into result codes, so callers survive access
 *  violations on bad pointers.
 */

/**
 * @brief SEH-guarded wrapper for reading a file preference value.
 *
 * @param[in]  file       Registry cookie of the open file.
 * @param[in]  preference Preference index (0-3).
 * @param[out] out        Receives the preference value.
 * @return Result code: 0 on success, or GrannyUnknownError on exception.
 */
int __stdcall GrannyGetPreference(uint32_t file, uint32_t preference, uint32_t *out) {


  __try {
    return GrannyGetPreference_Impl(file, preference, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief SEH-guarded wrapper for writing a file preference value.
 *
 * @param[in] file       Registry cookie of the open file.
 * @param[in] preference Preference index (0-3).
 * @param[in] value      New value (slots 0-2 accept only 0 or 1).
 * @return Result code: 0 on success, or GrannyUnknownError on exception.
 */
int __stdcall GrannySetPreference(uint32_t file, uint32_t preference, uint32_t value) {


  __try {
    return GrannySetPreference_Impl(file, preference, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @} */

} // extern "C"
