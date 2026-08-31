/**
 * @file granny_types.h
 * @brief Public C-compatible ABI type declarations.
 *
 * Defines public result codes, file cookies, and object handle structures
 * exposed across the DLL boundary.
 */
#ifndef GRANNY_ABI_GRANNY_TYPES_H
#define GRANNY_ABI_GRANNY_TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @enum granny_result
 * @brief Public result and error status codes.
 */
typedef enum granny_result {

  GrannyOK = 0,                    ///< Operation completed successfully.
  GrannyUnknownError = 1,          ///< An unspecified error occurred.
  GrannyOutOfHandles = 2,          ///< Handle table capacity exceeded.
  GrannyOutOfMemory = 3,           ///< Memory allocation failed.
  GrannyInvalidCall = 4,           ///< Invalid API call sequence.
  GrannyInvalidPointer = 5,        ///< Null or invalid pointer argument.
  GrannyInvalidHandle = 6,         ///< Unrecognized or expired cookie handle.
  GrannyInvalidIndex = 7,          ///< Index is out of bounds.
  GrannyInvalidFlags = 8,          ///< Bitmask flags are invalid.
  GrannyInvalidString = 9,         ///< String argument is invalid or unresolvable.
  GrannyMismatchedHandles = 10,     ///< Handles belong to different files/sessions.
  GrannyMismatchedVersions = 11,    ///< File/library version incompatibility.
  GrannyNoTextureFormats = 12,      ///< No matching texture pixel format supported.
  GrannyUnableToReadFromFile = 13,  ///< File read operation failed.
  GrannyUnableToParseFile = 14,     ///< File payload contains corrupted or invalid chunks.
  GrannyUnableToFindData = 15,      ///< Requested data chunk or object not found.
  GrannyUnableToWriteToFile = 16,   ///< File write operation failed.
  GrannyOperationNotSupported = 17, ///< Feature or operation is unsupported.
  GrannyOperationFailure = 18,      ///< General runtime operation failure.
  GrannyEntered = 19                ///< Context entry sentinel code.
} granny_result;

/**
 * @brief Version/file session handle (trace type "granny").
 *
 * Represents a single uint32 cookie returned by GrannyOpenVersion / GrannyOpenFile.
 */
typedef uint32_t granny_file;

/**
 * @struct granny_model
 * @brief 8-byte handle identifying a loaded model within a file session.
 */
typedef struct granny_model {
  uint32_t FileCookie;   ///< Session cookie of the owning file.
  uint32_t ObjectCookie; ///< Object cookie of the model within the session.
} granny_model;

/**
 * @struct granny_animation
 * @brief 8-byte handle identifying a loaded animation within a file session.
 */
typedef struct granny_animation {
  uint32_t FileCookie;   ///< Session cookie of the owning file.
  uint32_t ObjectCookie; ///< Object cookie of the animation within the session.
} granny_animation;

/**
 * @struct granny_sequence
 * @brief 8-byte handle identifying an active sequence within a file session.
 */
typedef struct granny_sequence {
  uint32_t FileCookie;   ///< Session cookie of the owning file.
  uint32_t ObjectCookie; ///< Object cookie of the sequence within the session.
} granny_sequence;

/**
 * @struct granny_pose
 * @brief 8-byte handle identifying a pose buffer within a file session.
 */
typedef struct granny_pose {
  uint32_t FileCookie;   ///< Session cookie of the owning file.
  uint32_t ObjectCookie; ///< Object cookie of the pose within the session.
} granny_pose;

/**
 * @struct ControlHandle
 * @brief 12-byte handle identifying an active animation control.
 */
typedef struct ControlHandle {
  uint32_t FileCookie;     ///< Session cookie of the owning file.
  uint32_t SequenceCookie; ///< Cookie of the sequence bound to this control.
  uint32_t ControlCookie;  ///< Cookie identifying this specific control instance.
} ControlHandle;

#ifdef __cplusplus
}
#endif

#endif /* GRANNY_ABI_GRANNY_TYPES_H */
