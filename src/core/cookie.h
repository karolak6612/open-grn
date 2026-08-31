/**
 * @file cookie.h
 * @brief Public-handle cookie generator.
 *
 * Generates unique uint32 cookies for handle-based API entry points.
 * A process-global counter is incremented by a value from a fixed table,
 * and the candidate is rejected if it collides with a live entry.
 */
#ifndef GRANNY_RUNTIME_COOKIE_H
#define GRANNY_RUNTIME_COOKIE_H

#include <cstdint>

#include <granny/internal/layouts.h>

namespace granny {

/**
 * @brief Generates a unique cookie not colliding with any live registry entry.
 * @param registry Registry to check for collisions.
 * @param value_object Object being registered (used for increment index).
 * @param out_cookie Receives the generated cookie on success.
 * @return true on success, false if no free cookie found after 4096 probes.
 */
bool GenerateCookie(granny_registry &registry, const void *value_object,
                    uint32_t &out_cookie);

} // namespace granny

#endif /* GRANNY_RUNTIME_COOKIE_H */
