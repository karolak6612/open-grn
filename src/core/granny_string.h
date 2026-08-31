/**
 * @file granny_string.h
 * @brief Retained-count string type for file-info and group names.
 *
 * A 12-byte heap block: {refcount, length, data} with a single trailing NUL.
 */
#ifndef GRANNY_RUNTIME_GRANNY_STRING_H
#define GRANNY_RUNTIME_GRANNY_STRING_H

#include <cstdint>

namespace granny {

/**
 * @brief Reference-counted string with heap-allocated data.
 */
struct GrannyString {
  int32_t RefCount; ///< Reference count (freed when reaching 0).
  uint32_t Length;  ///< String length in bytes (excluding NUL).
  char *Data;       ///< Heap-allocated string data (NUL-terminated).
};

static_assert(sizeof(GrannyString) == 12, "granny_string is 12 bytes");

/**
 * @brief Creates a retained string (refcount 1).
 * @param text Source text to copy. nullptr creates an empty string.
 * @return Pointer to new string, or nullptr on OOM.
 */
GrannyString *StringCreate(const char *text);

/**
 * @brief Increments the reference count.
 * @param str String to retain (safe to pass nullptr).
 */
void StringAddRef(GrannyString *str);

/**
 * @brief Decrements the reference count and frees at zero.
 * @param str String to release (safe to pass nullptr).
 */
void StringRelease(GrannyString *str);

/**
 * @brief Compares a retained string against a C string.
 * @param a Retained string (may be nullptr).
 * @param b C string to compare against (may be nullptr).
 * @return 0 when equal, negative if a < b, positive if a > b.
 */
int StringCompare(const GrannyString *a, const char *b);

} // namespace granny

#endif /* GRANNY_RUNTIME_GRANNY_STRING_H */
