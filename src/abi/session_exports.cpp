/**
 * @file session_exports.cpp
 * @brief Session lifecycle exports for file handle management.
 */

#include <windows.h>
#include <cstdlib>
#include <cstring>
#include <cctype>

#include <granny/abi/granny_types.h>

#include "cookie.h"
#include "file_system.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"



namespace {

const char kVersion[] = "1.2b";     ///< Required version contract string.
const char kPlatform[] = "win32";   ///< Required platform contract string.
const char kDate[] = "10-4-2000";   ///< Required date contract string.
const char kCopyright[] =
    "(C) Copyright 1999-2000 RAD Game Tools, Inc.  All Rights Reserved.";

/** @brief Looks up a session by its file cookie in the global registry.
 *  @param file_cookie The file handle cookie to look up.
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

} // namespace

extern "C" {

/**
 * @brief Opens a new animation session with the specified version contract.
 *
 * Validates that all version strings match the required contract exactly.
 * On success, allocates a session, registers it, and installs default
 * filesystem callbacks.
 *
 * @param version Version string, must be "1.2b".
 * @param platform Platform string, must be "win32".
 * @param date Date string, must be "10-4-2000".
 * @param copyright Copyright string matching the required contract.
 * @param[out] file_out Receives the file handle cookie on success.
 * @return 0 on success, or an error code (GrannyInvalidPointer,
 *         GrannyMismatchedVersions, GrannyOutOfMemory, GrannyOutOfHandles).
 */
int GrannyOpenVersion_Impl(const char *version, const char *platform,
                                const char *date, const char *copyright,
                                uint32_t *file_out) {
  granny::ResultContextPush("GrannyOpenVersion");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyOpenVersion@20");
    // handle/path detailed logging below (per-function)
  #endif

  if (version == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (platform == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (date == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (copyright == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (std::strcmp(version, kVersion) != 0 ||
      std::strcmp(platform, kPlatform) != 0 ||
      std::strcmp(date, kDate) != 0 ||
      std::strcmp(copyright, kCopyright) != 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedVersions);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (file_out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  granny::Session *session = granny::CreateSession();
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  uint32_t cookie = 0;
  if (!granny::GenerateCookie(granny::FileRegistry(), session, cookie)) {
    granny::DestroySession(session);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *file_out = cookie;
  if (!granny::RegistryInsert(granny::FileRegistry(), cookie, session)) {
    granny::DestroySession(session);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  session->FileSystem = granny::CreateFileSystem();
  if (session->FileSystem == nullptr) {
    granny_registry_node *node = nullptr;
    granny::RegistryRemove(granny::FileRegistry(), cookie, &node);
    if (node != nullptr) {
      granny::DestroySession(static_cast<granny::Session *>(node->Value));
      std::free(node);
    }
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
#ifdef GRANNY_LOG
  {
    char ver_buf[granny::kLogPathCap + 1];
    // Stack copy, truncated safely (version strings are static const, always valid)
    snprintf(ver_buf, sizeof(ver_buf), "ver=%s plat=%s date=%s", kVersion, kPlatform, kDate);
    granny::LoggerMapFileCookie(cookie, ver_buf);
    granny::LoggerWrite("FILE_COOKIE cookie=0x%08X ver=%s plat=%s date=%s", cookie, kVersion, kPlatform, kDate);
  }
#endif
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Closes a previously opened file handle and frees its session.
 * @param file File handle cookie obtained from GrannyOpenVersion.
 * @return 0 on success, or GrannyInvalidHandle if the cookie is not registered.
 */
int GrannyClose_Impl(uint32_t file) {
  granny::ResultContextPush("GrannyClose");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyClose@4 file=0x%08X", file);
    // handle/path detailed logging below (per-function)
  #endif

  granny_registry_node *node = nullptr;
  if (!granny::RegistryRemove(granny::FileRegistry(), file, &node)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (node->Value != nullptr) {
    granny::DestroySession(static_cast<granny::Session *>(node->Value));
  }
  std::free(node);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Installs custom filesystem callbacks for a file handle.
 * @param file File handle cookie.
 * @param open Open callback function pointer.
 * @param close Close callback function pointer.
 * @param seek Seek callback function pointer.
 * @param read Read callback function pointer.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidPointer, GrannyOutOfMemory).
 */
int GrannySetFilesytem_Impl(uint32_t file, void *open, void *close,
                                  void *seek, void *read) {
  granny::ResultContextPush("GrannySetFilesytem");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannySetFilesytem@20");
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
  if (open == nullptr || close == nullptr || seek == nullptr ||
      read == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (session->FileSystem == nullptr) {
    session->FileSystem = granny::CreateFileSystem();
    if (session->FileSystem == nullptr) {
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
  }
  granny::FileSystemSetCallbacks(session->FileSystem, open, close, seek, read);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Resets filesystem callbacks to defaults for a file handle.
 * @param file File handle cookie.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyOutOfMemory).
 */
int GrannyResetFilesystem_Impl(uint32_t file) {
  granny::ResultContextPush("GrannyResetFilesystem");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyResetFilesystem@4");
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
  if (session->FileSystem == nullptr) {
    session->FileSystem = granny::CreateFileSystem();
    if (session->FileSystem == nullptr) {
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
  }
  granny::FileSystemResetCallbacks(session->FileSystem);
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
 * @brief Opens a new animation session with version validation.
 *
 * Validates all version strings against the required contract and allocates
 * a session with default filesystem callbacks on success.
 *
 * @param version Version string, must be "1.2b".
 * @param platform Platform string, must be "win32".
 * @param date Date string, must be "10-4-2000".
 * @param copyright Copyright string matching the required contract.
 * @param[out] file_out Receives the file handle cookie on success.
 * @return 0 on success, or an error code.
 */
int __stdcall GrannyOpenVersion(const char *version, const char *platform, const char *date, const char *copyright, uint32_t *file_out) {


  __try {
    return GrannyOpenVersion_Impl(version, platform, date, copyright, file_out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Closes a previously opened file handle and frees its session.
 *
 * @param file File handle cookie obtained from GrannyOpenVersion.
 * @return 0 on success, or GrannyInvalidHandle if the cookie is not registered.
 */
int __stdcall GrannyClose(uint32_t file) {


  __try {
    return GrannyClose_Impl(file);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Installs custom filesystem callbacks for a file handle.
 *
 * Replaces the default filesystem with user-provided open, close, seek,
 * and read function pointers. All four callbacks must be non-null.
 *
 * @param file File handle cookie.
 * @param open Open callback function pointer.
 * @param close Close callback function pointer.
 * @param seek Seek callback function pointer.
 * @param read Read callback function pointer.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidPointer, GrannyOutOfMemory).
 */
int __stdcall GrannySetFilesytem(uint32_t file, void *open, void *close, void *seek, void *read) {


  __try {
    return GrannySetFilesytem_Impl(file, open, close, seek, read);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Resets filesystem callbacks to defaults for a file handle.
 *
 * Restores the default filesystem implementation that was installed
 * when the session was created.
 *
 * @param file File handle cookie.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyOutOfMemory).
 */
int __stdcall GrannyResetFilesystem(uint32_t file) {


  __try {
    return GrannyResetFilesystem_Impl(file);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
