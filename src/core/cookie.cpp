/**
 * @file cookie.cpp
 * @brief Cookie generator implementation.
 */
#include "cookie.h"

#include "registry.h"

namespace granny {

namespace {

/// Process-global cookie counter, pre-seeded.
uint32_t g_cookie_counter = 0x82CA5E28;

/// Increment table indexed by (object_address >> 2) & 7.
const uint32_t kCookieIncrements[GRANNY_COOKIE_INCREMENT_COUNT] = {
    5, 13, 2, 17, 1, 7, 11, 3};

} // namespace

/**
 * @brief Generates a unique cookie not colliding with any live registry entry.
 *
 * Increments a process-global counter by a value from a fixed table
 * (indexed by the object address) and probes until a non-colliding
 * cookie is found or 4096 attempts are exhausted.
 *
 * @param registry Registry to check for collisions.
 * @param value_object Object being registered (used for increment index).
 * @param out_cookie Receives the generated cookie on success.
 * @return true on success, false if no free cookie found after 4096 probes.
 */
bool GenerateCookie(granny_registry &registry, const void *value_object,
                    uint32_t &out_cookie) {
  const uintptr_t index =
      (reinterpret_cast<uintptr_t>(value_object) >> 2) & 7u;
  for (int attempt = 0; attempt < 4096; ++attempt) {
    g_cookie_counter += kCookieIncrements[index];
    if (RegistryFind(registry, g_cookie_counter) == nullptr) {
      out_cookie = g_cookie_counter;
      return true;
    }
  }
  return false;
}

} // namespace granny
