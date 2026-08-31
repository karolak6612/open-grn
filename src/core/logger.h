/**
 * @file logger.h
 * @brief Diagnostic logging subsystem (compiled only with GRANNY_LOG).
 *
 * Provides structured file-based logging with hex dumps, state dumps,
 * and file-cookie path tracking. All functions are inline no-ops when
 * GRANNY_LOG is not defined.
 */
#pragma once
#include <cstdint>
#include <cstddef>

#pragma pack(push, 4)

namespace granny {

#ifdef GRANNY_LOG

/** Maximum bytes shown per hex dump entry. */
constexpr size_t kLogHexCap = 64;
/** Maximum path length for file-cookie map entries. */
constexpr size_t kLogPathCap = 64;
/** Number of slots in the file-cookie to path map. */
constexpr size_t kFileCookieMapSize = 32;

/**
 * @brief Message logging category bitmask flags.
 *
 * Used to filter high-frequency diagnostic output during active scene rendering.
 */
enum LoggerCategory {
  kLogLoad    = 1 << 0,  ///< Parse, materialize, mesh build, skinning.
  kLogFile    = 1 << 1,  ///< File open/close, cookie mapping.
  kLogAbi     = 1 << 2,  ///< Per-export ENTRY/EXIT tracing.
  kLogRender  = 1 << 3,  ///< Per-frame state and hex dumps. VERY loud.
  kLogTexture = 1 << 4,  ///< Texture lock/convert.
  kLogOther   = 1 << 5,  ///< Anything unclassified; always useful, kept on.
  kLogAnim    = 1 << 6,  ///< Per-control animation timing for ONE model.
};

/** Default: everything a crash-during-load needs, none of the per-frame noise. */
constexpr uint32_t kLogDefaultMask = kLogLoad | kLogFile | kLogTexture | kLogOther;

/** Model name substring that kLogAnim lines are restricted to.
 *
 *  Per-control timing is per model per frame, so logging it for a whole scene
 *  is the same firehose the render categories were. GRANNY_LOG_ANIM_MODEL
 *  names one model (case-insensitive substring of the file name, e.g.
 *  "DAEMONIA") and only that model's controls are traced. Unset means no ANIM
 *  lines at all, whatever the mask says.
 */
const char *LoggerAnimModelFilter();
/** @brief True when @p model_name should emit kLogAnim lines. */
bool LoggerAnimModelMatches(const char *model_name);

/** @brief Overrides the active category mask. */
void LoggerSetMask(uint32_t mask);
/** @brief Returns the active category mask. */
uint32_t LoggerGetMask();

/**
 * @brief Initializes the logger on first call (creates log file, critical section).
 */
void LoggerInitIfNeeded();

/**
 * @brief Writes a formatted log line with timestamp and thread ID.
 * @param fmt printf-style format string.
 */
void LoggerWrite(const char* fmt, ...);

/**
 * @brief Logs a chunk tag value.
 * @param tag The 32-bit tag to log.
 */
void LoggerLogTag(uint32_t tag);

/**
 * @brief Logs a model bone count.
 * @param bone_count Number of bones copied.
 */
void LoggerLogModelCopy(uint32_t bone_count);

/**
 * @brief Closes the log file and releases resources.
 */
void LoggerShutdown();

/**
 * @brief Writes a hex dump of raw data to the log.
 * @param label Descriptive label for the dump.
 * @param data Pointer to the data to dump.
 * @param len Number of bytes to dump (truncated to kLogHexCap).
 */
void LoggerHexDump(const char* label, const void* data, size_t len);

/**
 * @brief Dumps selected fields from a render state structure.
 * @param label Descriptive label for the dump.
 * @param state Pointer to the state buffer.
 * @param state_size Size of the state buffer in bytes.
 */
void LoggerDumpState(const char* label, const void* state, uint32_t state_size);

/**
 * @brief Dumps position, quaternion, and scale from a bone state.
 * @param label Descriptive label for the dump.
 * @param state Pointer to the bone state buffer.
 * @param state_size Size of the state buffer in bytes.
 */
void LoggerDumpBoneState(const char* label, const void* state, uint32_t state_size);

/**
 * @brief Maps a file cookie to a file path for log correlation.
 * @param cookie The file cookie.
 * @param path The file path string.
 */
void LoggerMapFileCookie(uint32_t cookie, const char* path);

/**
 * @brief Looks up a file path by its cookie.
 * @param cookie The file cookie.
 * @return Path string from the map, or a placeholder string if not found.
 */
const char* LoggerLookupFileCookie(uint32_t cookie);

/**
 * @brief Safely copies a path string using SEH fault protection.
 * @param path Source path (may be an invalid pointer).
 * @param out Destination buffer.
 * @param out_size Size of the destination buffer.
 * @return true if the path was valid and copied, false otherwise.
 */
bool LoggerSafeCopyPath(const char* path, char* out, size_t out_size);

/**
 * @brief Marks a file cookie as animation or non-animation.
 * @param cookie The file cookie.
 * @param isAnimation true for animation files, false otherwise.
 */
void LoggerSetFileIsAnimation(uint32_t cookie, bool isAnimation);

/**
 * @brief Checks whether a file cookie is marked as an animation file.
 * @param cookie The file cookie.
 * @return true if marked as animation, false otherwise.
 */
bool LoggerIsAnimationFile(uint32_t cookie);

#else

inline const char *LoggerAnimModelFilter() { return nullptr; }
inline bool LoggerAnimModelMatches(const char *) { return false; }
inline void LoggerSetMask(uint32_t) {}
inline uint32_t LoggerGetMask() { return 0; }

inline void LoggerInitIfNeeded() {}
inline void LoggerWrite(const char*, ...) {}
inline void LoggerLogTag(uint32_t) {}
inline void LoggerLogModelCopy(uint32_t) {}
inline void LoggerShutdown() {}
inline void LoggerHexDump(const char*, const void*, size_t) {}
inline void LoggerDumpState(const char*, const void*, uint32_t) {}
inline void LoggerDumpBoneState(const char*, const void*, uint32_t) {}
inline void LoggerMapFileCookie(uint32_t, const char*) {}
inline const char* LoggerLookupFileCookie(uint32_t) { return "<no log>"; }
inline bool LoggerSafeCopyPath(const char*, char*, size_t) { return false; }
inline void LoggerSetFileIsAnimation(uint32_t, bool) {}
inline bool LoggerIsAnimationFile(uint32_t) { return false; }
#endif

} // namespace granny

#pragma pack(pop)
