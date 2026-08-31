/**
 * @file layouts.h
 * @brief Internal runtime structures and memory layouts.
 */
#ifndef GRANNY_INTERNAL_LAYOUTS_H
#define GRANNY_INTERNAL_LAYOUTS_H

#include <stdint.h>

#pragma pack(push, 4)

/**
 * @struct granny_registry_node
 * @brief Binary search tree node for object registries (20 bytes).
 */
typedef struct granny_registry_node {

  struct granny_registry_node *Left;   ///< Left child node pointer.
  struct granny_registry_node *Right;  ///< Right child node pointer.
  struct granny_registry_node *Parent; ///< Parent node pointer.
  uint32_t Key;                        ///< 32-bit cookie lookup key.
  void *Value;                         ///< Payload pointer associated with key.
} granny_registry_node;

/**
 * @struct granny_registry
 * @brief BST container root structure: { count@0, root@4 }.
 */
typedef struct granny_registry {
  uint32_t Count;              ///< Number of active nodes in tree.
  granny_registry_node *Root;  ///< Root node pointer.
} granny_registry;

/**
 * @struct granny_handle_node
 * @brief Object handle node stored as the registry value (0x24 bytes).
 *
 * Contains tagged object pointer and 32-byte tag string. Tagged pointer low bits:
 * bit0 means the pointed-to object needs its destructor.
 */
typedef struct granny_handle_node {
  void *Object;      ///< Pointer to tracked object (low bit encodes destructor flag).
  uint8_t Tag[32];   ///< 32-byte ASCII tag identifier.
} granny_handle_node;

/**
 * @struct granny_result_context
 * @brief Global result and error tracking context.
 */
typedef struct granny_result_context {
  uint32_t OkValue;      ///< +0x00 Sentinel (0) used to detect errors.
  uint32_t Reserved04;   ///< +0x04 Reserved field.
  uint32_t LastResult;   ///< +0x08 Read by GrannyGetLastResult.
  uint32_t LastError;    ///< +0x0C Read by GrannyGetLastError.
  uint32_t CallDepth;    ///< +0x10 Incremented on context push.
  uint32_t ErrorCount;   ///< +0x14 Incremented on error results.
  uint8_t TraceEnabled;  ///< +0x18 Gates the trace branch of exports.
  uint8_t Pad19[3];      ///< +0x19 Padding for alignment.
  void *ErrorTable;      ///< +0x1C Code -> string table (trace print).
  void *TraceFile;       ///< +0x20 Trace FILE pointer.
} granny_result_context;

/* Session object field offsets. */
#define GRANNY_SESSION_FILE_SYSTEM_OFFSET 0x10
#define GRANNY_SESSION_MODELS_TREE_OFFSET 0x7C
#define GRANNY_SESSION_ANIMATIONS_TREE_OFFSET 0x88
#define GRANNY_SESSION_SEQUENCES_TREE_OFFSET 0x94
#define GRANNY_SESSION_UNKNOWN_TREE_OFFSET 0xA0
#define GRANNY_SESSION_POSES_TREE_OFFSET 0xAC
#define GRANNY_SESSION_SIZE 0x270

/* Public handle cookie generator. */
#define GRANNY_COOKIE_INCREMENT_COUNT 8

#pragma pack(pop)

#endif /* GRANNY_INTERNAL_LAYOUTS_H */

