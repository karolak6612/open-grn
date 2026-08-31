/**
 * @file granny_string.cpp
 * @brief Retained-count string implementation.
 */
#include "granny_string.h"

#include <cstdlib>
#include <cstring>

namespace granny {

/** @brief Creates a new retained-count string from a C string.
 *  @param text  Null-terminated source string (may be nullptr).
 *  @return Pointer to the new GrannyString, or nullptr on OOM.
 */
GrannyString *StringCreate(const char *text) {
  const size_t len = (text != nullptr) ? std::strlen(text) : 0;
  GrannyString *str = static_cast<GrannyString *>(
      std::malloc(sizeof(GrannyString)));
  if (str == nullptr) {
    return nullptr;
  }
  char *data = static_cast<char *>(std::malloc(len + 1));
  if (data == nullptr) {
    std::free(str);
    return nullptr;
  }
  if (len != 0) {
    std::memcpy(data, text, len);
  }
  data[len] = '\0';
  str->RefCount = 1;
  str->Length = static_cast<uint32_t>(len);
  str->Data = data;
  return str;
}

/** @brief Increments the string's reference count.
 *  @param str  Pointer to the GrannyString (safe to call with nullptr).
 */
/**
 * @brief Increments the reference count.
 * @param str String to retain (safe to pass nullptr).
 */
void StringAddRef(GrannyString *str) {
  if (str != nullptr) {
    str->RefCount += 1;
  }
}

/**
 * @brief Decrements the reference count and frees at zero.
 * @param str String to release (safe to pass nullptr).
 */
/** @brief Decrements the string's reference count and frees at zero.
 *  @param str  Pointer to the GrannyString (safe to call with nullptr).
 */
/** @brief Decrements the reference count and frees at zero.
 *  @param str String to release (safe to pass nullptr).
 */
/** @brief Decrements the reference count and frees at zero.
 *  @param str String to release (safe to pass nullptr).
 */
void StringRelease(GrannyString *str) {
  if (str == nullptr) {
    return;
  }
  str->RefCount -= 1;
  if (str->RefCount == 0) {
    std::free(str->Data);
    std::free(str);
  }
}

/**
 * @brief Compares a retained string against a C string.
 * @param a Retained string (may be nullptr).
 * @param b C string to compare against (may be nullptr).
 * @return 0 when equal, negative if a < b, positive if a > b.
 */
/** @brief Compares a GrannyString to a raw C string.
 *  @param a  Pointer to the GrannyString (may be nullptr).
 *  @param b  Null-terminated C string to compare against (may be nullptr).
 *  @return Negative if a < b, zero if equal, positive if a > b.
 */
/** @brief Compares a retained string against a C string.
 *  @param a Retained string (may be nullptr).
 *  @param b C string to compare against (may be nullptr).
 *  @return 0 when equal, negative if a < b, positive if a > b.
 */
/** @brief Compares a retained string against a C string.
 *  @param a Retained string (may be nullptr).
 *  @param b C string to compare against (may be nullptr).
 *  @return 0 when equal, negative if a < b, positive if a > b.
 */
int StringCompare(const GrannyString *a, const char *b) {
  if (a == nullptr) {
    return (b == nullptr) ? 0 : -1;
  }
  if (b == nullptr) {
    return 1;
  }
  return std::strcmp(a->Data, b);
}

} // namespace granny
