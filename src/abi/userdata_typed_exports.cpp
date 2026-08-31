/**
 * @file userdata_typed_exports.cpp
 * @brief Typed per-object user data exports for model, animation,
 *        sequence, and control handles.
 */

#include <windows.h>
#include <cstdint>

#include <granny/abi/granny_types.h>

#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

granny_handle_node *FindHandleNode(granny_registry &tree,
                                   uint32_t object_cookie) {
  granny_registry_node *node = granny::RegistryFind(tree, object_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny_handle_node *>(node->Value);
}

int ValidateIndexAndOut(uint32_t index, uint32_t *out) {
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
  return -1; // proceed
}

uint32_t *TagSlot(granny_handle_node *node, uint32_t index) {
  return reinterpret_cast<uint32_t *>(node->Tag + index * 4);
}

} // namespace

extern "C" {

/**
 * @brief Retrieves user data from a model's tag slot.
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex,
 *         GrannyInvalidPointer).
 */
static int GrannyGetModelUserData_Impl(uint32_t file, uint32_t cookie,
                                      uint32_t index, uint32_t *out) {
  granny::ResultContextPush("GrannyGetModelUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetModelUserData@16");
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
  const int validated = ValidateIndexAndOut(index, out);
  if (validated != -1) {
    { int _gr_log_rc = granny::ResultContextSetResult(validated);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = FindHandleNode(session->Models, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = *TagSlot(node, index);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Writes user data to a model's tag slot.
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value to store.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex).
 */
static int GrannySetModelUserData_Impl(uint32_t file, uint32_t cookie,
                                      uint32_t index, uint32_t value) {
  granny::ResultContextPush("GrannySetModelUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetModelUserData@16");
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
  granny_handle_node *node = FindHandleNode(session->Models, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *TagSlot(node, index) = value;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Retrieves user data from an animation's tag slot.
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex,
 *         GrannyInvalidPointer).
 */
static int GrannyGetAnimationUserData_Impl(uint32_t file, uint32_t cookie,
                                          uint32_t index, uint32_t *out) {
  granny::ResultContextPush("GrannyGetAnimationUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetAnimationUserData@16");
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
  const int validated = ValidateIndexAndOut(index, out);
  if (validated != -1) {
    { int _gr_log_rc = granny::ResultContextSetResult(validated);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = FindHandleNode(session->Animations, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = *TagSlot(node, index);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Writes user data to an animation's tag slot.
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value to store.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex).
 */
static int GrannySetAnimationUserData_Impl(uint32_t file, uint32_t cookie,
                                          uint32_t index, uint32_t value) {
  granny::ResultContextPush("GrannySetAnimationUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetAnimationUserData@16");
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
  granny_handle_node *node = FindHandleNode(session->Animations, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *TagSlot(node, index) = value;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Retrieves user data from a sequence's tag slot.
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex,
 *         GrannyInvalidPointer).
 */
static int GrannyGetSequenceUserData_Impl(uint32_t file, uint32_t cookie,
                                         uint32_t index, uint32_t *out) {
  granny::ResultContextPush("GrannyGetSequenceUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetSequenceUserData@16");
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
  const int validated = ValidateIndexAndOut(index, out);
  if (validated != -1) {
    { int _gr_log_rc = granny::ResultContextSetResult(validated);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = FindHandleNode(session->Sequences, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = *TagSlot(node, index);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Writes user data to a sequence's tag slot.
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value to store.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex).
 */
static int GrannySetSequenceUserData_Impl(uint32_t file, uint32_t cookie,
                                         uint32_t index, uint32_t value) {
  granny::ResultContextPush("GrannySetSequenceUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetSequenceUserData@16");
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
  granny_handle_node *node = FindHandleNode(session->Sequences, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *TagSlot(node, index) = value;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Retrieves user data from a control's tag slot.
 * @param file File handle cookie.
 * @param field4 Unused parameter (reserved).
 * @param cookie Control handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex,
 *         GrannyInvalidPointer).
 */
static int GrannyGetControlUserData_Impl(uint32_t file, uint32_t field4,
                                        uint32_t cookie, uint32_t index,
                                        uint32_t *out) {
  (void)field4;
  granny::ResultContextPush("GrannyGetControlUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetControlUserData@20");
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
  const int validated = ValidateIndexAndOut(index, out);
  if (validated != -1) {
    { int _gr_log_rc = granny::ResultContextSetResult(validated);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = FindHandleNode(session->Controls, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = *TagSlot(node, index);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Writes user data to a control's tag slot.
 *
 * This function is a validated no-op: the standard implementation calls the
 * same read-only manager as GetControlUserData, whose only write targets the
 * callee's value-argument slot. Validates inputs and returns success.
 *
 * @param file File handle cookie.
 * @param field4 Unused parameter (reserved).
 * @param cookie Control handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value (unused in the no-op path).
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex).
 */
static int GrannySetControlUserData_Impl(uint32_t file, uint32_t field4,
                                        uint32_t cookie, uint32_t index,
                                        uint32_t value) {
  (void)value;
  granny::ResultContextPush("GrannySetControlUserData");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetControlUserData@20");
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
  granny_handle_node *node = FindHandleNode(session->Controls, cookie);
  if (node == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // SetControlUserData is a no-op per API specification.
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
 * @brief Reads a user data value from a model handle.
 *
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index User data slot index (0-7).
 * @param[out] out Receives the stored value.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex, GrannyInvalidPointer).
 */
/**
 * @brief Retrieves user data from a model's tag slot.
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code.
 */
int __stdcall GrannyGetModelUserData(uint32_t file, uint32_t cookie, uint32_t index, uint32_t *out) {


  __try {
    return GrannyGetModelUserData_Impl(file, cookie, index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Writes a user data value to a model handle.
 *
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index User data slot index (0-7).
 * @param value Value to store.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
/**
 * @brief Writes user data to a model's tag slot.
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value to store.
 * @return 0 on success, or an error code.
 */
/**
 * @brief Sets a user-data tag value on a model handle.
 *
 * @param file File handle cookie.
 * @param cookie Model handle cookie.
 * @param index Tag slot index (0-7).
 * @param value Value to store in the tag slot.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
int __stdcall GrannySetModelUserData(uint32_t file, uint32_t cookie, uint32_t index, uint32_t value) {


  __try {
    return GrannySetModelUserData_Impl(file, cookie, index, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Reads a user data value from an animation handle.
 *
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index User data slot index (0-7).
 * @param[out] out Receives the stored value.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex, GrannyInvalidPointer).
 */
/**
 * @brief Retrieves user data from an animation's tag slot.
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code.
 */
/**
 * @brief Retrieves a user-data tag value from an animation handle.
 *
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index Tag slot index (0-7).
 * @param[out] out Receives the tag value.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex, GrannyInvalidPointer).
 */
int __stdcall GrannyGetAnimationUserData(uint32_t file, uint32_t cookie, uint32_t index, uint32_t *out) {


  __try {
    return GrannyGetAnimationUserData_Impl(file, cookie, index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Writes a user data value to an animation handle.
 *
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index User data slot index (0-7).
 * @param value Value to store.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
/**
 * @brief Writes user data to an animation's tag slot.
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value to store.
 * @return 0 on success, or an error code.
 */
/**
 * @brief Sets a user-data tag value on an animation handle.
 *
 * @param file File handle cookie.
 * @param cookie Animation handle cookie.
 * @param index Tag slot index (0-7).
 * @param value Value to store in the tag slot.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
int __stdcall GrannySetAnimationUserData(uint32_t file, uint32_t cookie, uint32_t index, uint32_t value) {


  __try {
    return GrannySetAnimationUserData_Impl(file, cookie, index, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Reads a user data value from a sequence handle.
 *
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index User data slot index (0-7).
 * @param[out] out Receives the stored value.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex, GrannyInvalidPointer).
 */
/**
 * @brief Retrieves user data from a sequence's tag slot.
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code.
 */
/**
 * @brief Retrieves a user-data tag value from a sequence handle.
 *
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index Tag slot index (0-7).
 * @param[out] out Receives the tag value.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex, GrannyInvalidPointer).
 */
int __stdcall GrannyGetSequenceUserData(uint32_t file, uint32_t cookie, uint32_t index, uint32_t *out) {


  __try {
    return GrannyGetSequenceUserData_Impl(file, cookie, index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Writes a user data value to a sequence handle.
 *
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index User data slot index (0-7).
 * @param value Value to store.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
/**
 * @brief Writes user data to a sequence's tag slot.
 * @param file File handle cookie.
 * @param cookie Sequence handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value to store.
 * @return 0 on success, or an error code.
 */
int __stdcall GrannySetSequenceUserData(uint32_t file, uint32_t cookie, uint32_t index, uint32_t value) {


  __try {
    return GrannySetSequenceUserData_Impl(file, cookie, index, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Reads a user data value from a control handle.
 *
 * @param file File handle cookie.
 * @param field4 Reserved field (unused).
 * @param cookie Control handle cookie.
 * @param index User data slot index (0-7).
 * @param[out] out Receives the stored value.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex, GrannyInvalidPointer).
 */
/**
 * @brief Retrieves user data from a control's tag slot.
 * @param file File handle cookie.
 * @param field4 Unused parameter (reserved).
 * @param cookie Control handle cookie.
 * @param index Tag slot index (0-7).
 * @param out Receives the user data value.
 * @return 0 on success, or an error code.
 */
int __stdcall GrannyGetControlUserData(uint32_t file, uint32_t field4, uint32_t cookie, uint32_t index, uint32_t *out) {


  __try {
    return GrannyGetControlUserData_Impl(file, field4, cookie, index, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Writes a user data value to a control handle.
 *
 * This is a validated no-op in the standard implementation; the value
 * parameter is accepted but not stored.
 *
 * @param file File handle cookie.
 * @param field4 Reserved field (unused).
 * @param cookie Control handle cookie.
 * @param index User data slot index (0-7).
 * @param value Value (unused, no-op).
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
/**
 * @brief Writes user data to a control's tag slot.
 *
 * Validated no-op: the standard implementation uses a read-only manager.
 * Validates inputs and returns success.
 *
 * @param file File handle cookie.
 * @param field4 Unused parameter (reserved).
 * @param cookie Control handle cookie.
 * @param index Tag slot index (0-7).
 * @param value User data value (unused in the no-op path).
 * @return 0 on success, or an error code.
 */
int __stdcall GrannySetControlUserData(uint32_t file, uint32_t field4, uint32_t cookie, uint32_t index, uint32_t value) {


  __try {
    return GrannySetControlUserData_Impl(file, field4, cookie, index, value);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
