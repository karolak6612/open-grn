/**
 * @file error_exports.cpp
 * @brief Error and result-code query exports.
 *
 * Provides the public API for querying the last operation result, last
 * error code, and retrieving human-readable error-code descriptions.
 */

#include <windows.h>
#include <granny/abi/granny_types.h>

#include "result_context.h"

#include "error_strings.inc"
#include "logger.h"

extern "C" {

/**
 * @brief Returns the last operation result code without modifying it.
 *
 * @return The most recently set result code from the calling context.
 */
uint32_t __stdcall GrannyGetLastResult(void) {


  granny::ResultContextPush("GrannyGetLastResult");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetLastResult@0");
    // handle/path detailed logging below (per-function)
  #endif

  { uint32_t _gr_v = granny::ResultContext().LastResult;
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT GetLast%s=%u", "LastResult", _gr_v);
  #endif
    return _gr_v;
  }
}

/**
 * @brief Returns the last error code without modifying the result context.
 *
 * @return The most recently set error code from the calling context.
 */
uint32_t __stdcall GrannyGetLastError(void) {


  granny::ResultContextPush("GrannyGetLastError");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetLastError@0");
    // handle/path detailed logging below (per-function)
  #endif

  { uint32_t _gr_v = granny::ResultContext().LastError;
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT GetLast%s=%u", "LastError", _gr_v);
  #endif
    return _gr_v;
  }
}

/**
 * @brief Internal implementation of GrannyExplainErrorCode.
 *
 * @param[in]  code       Error code to look up (0-19 valid).
 * @param[out] out_string Receives pointer to the static error string.
 * @return Result code: 0 on success, 7 for out-of-range, 5 for null pointer,
 *         or 18 if no string is defined for the code.
 */
static int GrannyExplainErrorCode_Impl(uint32_t code, char **out_string) {
  granny::ResultContextPush("GrannyExplainErrorCode");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyExplainErrorCode@8");
    // handle/path detailed logging below (per-function)
  #endif

  if (code > 19u) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out_string == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out_string = const_cast<char *>(kGrannyErrorStrings[code]);
  if (kGrannyErrorStrings[code] != nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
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
 * @brief SEH-guarded wrapper around GrannyExplainErrorCode.
 *
 * Converts faults into result codes so the caller survives access violations.
 *
 * @param[in]  code       Error code to describe (0-19 valid).
 * @param[out] out_string Receives pointer to the static error string.
 * @return Result code: 0 on success, or GrannyUnknownError on exception.
 */
int __stdcall GrannyExplainErrorCode(uint32_t code, char **out_string) {


  __try {
    return GrannyExplainErrorCode_Impl(code, out_string);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @} */

} // extern "C"
