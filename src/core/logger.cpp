/**
 * @file logger.cpp
 * @brief Diagnostic logging subsystem implementation.
 *
 * Writes timestamped messages to a log file, manages a fixed-size
 * file-cookie-to-path map, and provides safe path-copy utilities.
 * This translation unit is compiled only when @c GRANNY_LOG is defined.
 */
#include "logger.h"

#ifdef GRANNY_LOG
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#include "result_context.h"

namespace granny {

namespace {

/**
 * Single entry in the file-cookie -> path circular buffer.
 */
struct CookieMapEntry {
    uint32_t cookie = 0;    ///< File cookie identifier.
    char path[kLogPathCap + 1] = {};  ///< Associated path string.
    bool used = false;      ///< Whether this slot is occupied.
};

/**
 * Process-global logger state, encapsulated to avoid loose statics.
 *
 * Logging must function before any session exists, so this state lives
 * at file scope rather than inside Session/RuntimeState.
 */
struct LoggerState {
  HANDLE hLog = INVALID_HANDLE_VALUE;  ///< Handle to the log file.
  CRITICAL_SECTION cs{};               ///< Protects concurrent access.
  bool cs_inited = false;              ///< True after InitializeCriticalSection.
  bool inited = false;                 ///< True after first successful init.
  CookieMapEntry cookie_map[kFileCookieMapSize];  ///< Cookie -> path map.
  uint32_t cookie_map_next = 0;       ///< Next insertion index (circular).
  bool is_animation_map[kFileCookieMapSize] = {};  ///< Animation-file flags.
  uint32_t is_animation_cookie[kFileCookieMapSize] = {};  ///< Cookies for animation map.
};
LoggerState g_state;

/** Active category mask; GRANNY_LOG_MASK overrides it once at startup. */
uint32_t g_mask = 0;
bool g_mask_read = false;

/** Classifies a message from its FORMAT STRING, before any formatting work,
 *  so a disabled category costs one prefix compare and nothing else. The
 *  leading token of every LoggerWrite literal in the tree is stable. */
uint32_t ClassifyFormat(const char* fmt) {
  if (!fmt) return kLogOther;
  switch (fmt[0]) {
    case 'E':
      if (!strncmp(fmt, "ENTRY_OPEN", 10)) return kLogFile;
      if (!strncmp(fmt, "ENTRY", 5) || !strncmp(fmt, "EXIT", 4)) return kLogAbi;
      break;
    case 'S':
      if (!strncmp(fmt, "STATE", 5) || !strncmp(fmt, "SESS", 4)) return kLogRender;
      if (!strncmp(fmt, "SKIN", 4)) return kLogLoad;
      break;
    case 'V':
      if (!strncmp(fmt, "VTX", 3)) return kLogRender;
      break;
    case 'M':
      if (!strncmp(fmt, "MESH0", 5) || !strncmp(fmt, "MESH1", 5)) return kLogRender;
      if (!strncmp(fmt, "MODEL_HDR", 9)) return kLogRender;
      if (!strncmp(fmt, "MESH", 4) || !strncmp(fmt, "MATERIALIZE", 11)) return kLogLoad;
      break;
    case 'P':
      if (!strncmp(fmt, "PARSE_MODEL", 11)) return kLogLoad;
      break;
    case 'A':
      if (!strncmp(fmt, "ANIM", 4)) return kLogAnim;
      break;
    case 'B':
      /* Diagnostic bone transform logger. */
      if (!strncmp(fmt, "BONE", 4)) return kLogRender;
      if (!strncmp(fmt, "BINDING", 7)) return kLogLoad;
      if (!strncmp(fmt, "Bink", 4)) return kLogTexture;
      break;
    case 'O':
      if (!strncmp(fmt, "OldTag", 6)) return kLogLoad;
      break;
    case 'F':
      if (!strncmp(fmt, "FILE_", 5)) return kLogFile;
      break;
    case 'T':
      if (!strncmp(fmt, "TAG", 3)) return kLogLoad;
      if (!strncmp(fmt, "TextureLockFill", 15)) return kLogTexture;
      break;
    case 'I':
      if (!strncmp(fmt, "IDX", 3)) return kLogRender;
      break;
    default:
      break;
  }
  return kLogOther;
}

/** Reads a setting from granny_log.ini beside the DLL, then from
 *  C:\Temp\granny_log.ini.
 *
 *  The environment is checked first, but a game started from a launcher or a
 *  desktop shortcut does not inherit the shell's environment, so an env-only
 *  switch is unusable for exactly the person who needs it. The file is plain
 *  `key=value` lines, '#' or ';' comments, whitespace ignored:
 *
 *      mask=0x73
 *      anim_model=DAEMONIA
 *
 *  @return true when @p key was found; @p out receives the value.
 */
bool ReadConfigValue(const char* key, char* out, size_t out_size) {
    char paths[2][MAX_PATH];
    int np = 0;
    HMODULE self = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)&ReadConfigValue, &self) && self) {
        char mod[MAX_PATH];
        if (GetModuleFileNameA(self, mod, MAX_PATH)) {
            char* slash = strrchr(mod, '\\');
            if (slash) {
                *(slash + 1) = 0;
                lstrcpynA(paths[np], mod, MAX_PATH);
                lstrcatA(paths[np], "granny_log.ini");
                ++np;
            }
        }
    }
    lstrcpynA(paths[np++], "C:\\Temp\\granny_log.ini", MAX_PATH);

    for (int i = 0; i < np; ++i) {
        HANDLE h = CreateFileA(paths[i], GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        char buf[1024];
        DWORD got = 0;
        BOOL ok = ReadFile(h, buf, sizeof(buf) - 1, &got, nullptr);
        CloseHandle(h);
        if (!ok || got == 0) continue;
        buf[got] = 0;
        for (char* line = buf; line && *line;) {
            char* eol = strpbrk(line, "\r\n");
            if (eol) *eol = 0;
            while (*line == ' ' || *line == '	') ++line;
            if (*line && *line != '#' && *line != ';') {
                char* eq = strchr(line, '=');
                if (eq) {
                    *eq = 0;
                    char* k = line;
                    char* v = eq + 1;
                    /* trim key tail and value head/tail */
                    size_t kl = strlen(k);
                    while (kl && (k[kl - 1] == ' ' || k[kl - 1] == '	')) k[--kl] = 0;
                    while (*v == ' ' || *v == '	') ++v;
                    size_t vl = strlen(v);
                    while (vl && (v[vl - 1] == ' ' || v[vl - 1] == '	')) v[--vl] = 0;
                    if (lstrcmpiA(k, key) == 0) {
                        lstrcpynA(out, v, (int)out_size);
                        return true;
                    }
                }
            }
            line = eol ? eol + 1 : nullptr;
            while (line && (*line == '\r' || *line == '\n')) ++line;
        }
    }
    return false;
}

/** GRANNY_LOG_ANIM_MODEL, read once. */
char g_animModel[64];
bool g_animModelRead = false;

uint32_t ActiveMask() {
  if (!g_mask_read) {
    g_mask_read = true;
    g_mask = kLogDefaultMask;
    char buf[64];
    DWORD n = GetEnvironmentVariableA("GRANNY_LOG_MASK", buf, sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) {
      if (!ReadConfigValue("mask", buf, sizeof(buf))) buf[0] = 0;
    }
    if (buf[0]) {
      g_mask = (uint32_t)strtoul(buf, nullptr, 0);
    }
  }
  return g_mask;
}

} // namespace

const char *LoggerAnimModelFilter() {
    if (!g_animModelRead) {
        g_animModelRead = true;
        DWORD n = GetEnvironmentVariableA("GRANNY_LOG_ANIM_MODEL", g_animModel,
                                          sizeof(g_animModel));
        if (n == 0 || n >= sizeof(g_animModel)) {
            if (!ReadConfigValue("anim_model", g_animModel, sizeof(g_animModel))) {
                g_animModel[0] = 0;
            }
        }
    }
    return g_animModel[0] ? g_animModel : nullptr;
}

bool LoggerAnimModelMatches(const char* model_name) {
    const char* want = LoggerAnimModelFilter();
    if (want == nullptr || model_name == nullptr) return false;
    /* Case-insensitive substring: the caller has a full path or file name and
       the operator types just the model, e.g. DAEMONIA. */
    for (const char* p = model_name; *p; ++p) {
        const char* a = p; const char* b = want;
        while (*a && *b) {
            char ca = *a, cb = *b;
            if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
            if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
            if (ca != cb) break;
            ++a; ++b;
        }
        if (*b == 0) return true;
    }
    return false;
}

void LoggerSetMask(uint32_t mask) { g_mask = mask; g_mask_read = true; }
uint32_t LoggerGetMask() { return ActiveMask(); }

/** @copydoc LoggerInitIfNeeded */
/** @brief Initializes the logger on first call (opens log file, creates critical section). */
/** @brief Initializes the logger on first call (opens log file, creates critical section). */
namespace {

/** Opens the log at the first candidate path that works. C:\Temp is not
 *  writable for every process on modern Windows, and when CreateFileA failed
 *  the old code left hLog invalid and every later write returned silently -
 *  indistinguishable from "the logging build was never deployed". */
HANDLE TryOpenLog(char* chosen, size_t chosenCap) {
    char candidates[4][MAX_PATH];
    int n = 0;

    DWORD got = GetEnvironmentVariableA("GRANNY_LOG_PATH", candidates[n], MAX_PATH);
    if (got > 0 && got < MAX_PATH) ++n;

    lstrcpynA(candidates[n++], "C:\\Temp\\granny.log", MAX_PATH);

    char tmp[MAX_PATH];
    got = GetTempPathA(MAX_PATH, tmp);
    if (got > 0 && got < MAX_PATH) {
        lstrcpynA(candidates[n], tmp, MAX_PATH);
        lstrcatA(candidates[n], "granny.log");
        ++n;
    }

    /* Last resort: beside the DLL itself, which is by definition somewhere the
       game could load from. */
    HMODULE self = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)&TryOpenLog, &self) && self) {
        char mod[MAX_PATH];
        if (GetModuleFileNameA(self, mod, MAX_PATH)) {
            char* slash = strrchr(mod, '\\');
            if (slash) {
                *(slash + 1) = 0;
                lstrcpynA(candidates[n], mod, MAX_PATH);
                lstrcatA(candidates[n], "granny.log");
                ++n;
            }
        }
    }

    for (int i = 0; i < n; ++i) {
        /* Best-effort directory create for the C:\Temp candidate. */
        char dir[MAX_PATH];
        lstrcpynA(dir, candidates[i], MAX_PATH);
        char* slash = strrchr(dir, '\\');
        if (slash) { *slash = 0; CreateDirectoryA(dir, nullptr); }

        HANDLE h = CreateFileA(candidates[i], GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                               OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            lstrcpynA(chosen, candidates[i], (int)chosenCap);
            return h;
        }
    }
    chosen[0] = 0;
    return INVALID_HANDLE_VALUE;
}

} // namespace

void LoggerInitIfNeeded() {
    if (g_state.inited) return;
    if (!g_state.cs_inited) {
        InitializeCriticalSection(&g_state.cs);
        g_state.cs_inited = true;
    }
    EnterCriticalSection(&g_state.cs);
    if (!g_state.inited) {
        char chosen[MAX_PATH] = {0};
        g_state.hLog = TryOpenLog(chosen, sizeof(chosen));
        if (g_state.hLog != INVALID_HANDLE_VALUE) {
            SetFilePointer(g_state.hLog, 0, nullptr, FILE_END);
            /* Name the binary that is actually loaded and the active mask. If
               this header is missing from the log, the deployed DLL is not the
               logging build - the two are otherwise identical in name. */
            char mod[MAX_PATH] = {0};
            HMODULE self = nullptr;
            if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                   GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   (LPCSTR)&LoggerInitIfNeeded, &self) && self) {
                GetModuleFileNameA(self, mod, MAX_PATH);
            }
            char hdr[900];
            int hn = snprintf(hdr, sizeof(hdr),
                "=== granny.dll log start ===\r\n"
                "module=%s\r\npid=%lu mask=0x%02X log=%s\r\n",
                mod[0] ? mod : "<unknown>",
                (unsigned long)GetCurrentProcessId(),
                (unsigned)ActiveMask(), chosen);
            if (hn > 0) {
                DWORD w = 0;
                WriteFile(g_state.hLog, hdr, (DWORD)hn, &w, nullptr);
                FlushFileBuffers(g_state.hLog);
            }
        }
        g_state.inited = true;
    }
    LeaveCriticalSection(&g_state.cs);
}

/** @copydoc LoggerWrite */
/** @brief Writes a formatted message to the log file with a timestamp and thread ID.
 *  @param fmt printf-style format string.
 */
/** @brief Writes a formatted message to the log file with a timestamp and thread ID.
 *  @param fmt printf-style format string.
 */
void LoggerWrite(const char* fmt, ...) {
    /* Category gate. Classify from the FORMAT STRING where possible, so a
       disabled message costs one prefix compare and neither a format nor - far
       more importantly - a synchronous flush.
       A handful of call sites build their tag at runtime and pass "%s ..."
       (rendering_exports.cpp emits MESH0/MESH1 that way, and LoggerHexDump
       emits every dump that way). Those cannot be classified from fmt, so
       defer to the formatted text: that costs a vsnprintf but still skips the
       WriteFile + FlushFileBuffers, which is where the ~0.5ms per line lives. */
    /* Open BEFORE the category gate. The first Granny call in a process is
       almost always an ABI ENTRY line, which the default mask drops; gating
       first meant the file might never be created at all, so "no log file"
       could not be told apart from "wrong DLL deployed". After the first call
       this is a single bool test. */
    LoggerInitIfNeeded();
    if (g_state.hLog == INVALID_HANDLE_VALUE) return;
    const uint32_t mask = ActiveMask();
    const bool deferred = (fmt != nullptr && fmt[0] == '%');
    if (!deferred && (mask & ClassifyFormat(fmt)) == 0) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (deferred && (mask & ClassifyFormat(buf)) == 0) return;
    if ((size_t)n >= sizeof(buf)) n = (int)sizeof(buf) - 1;
    DWORD tick = GetTickCount();
    DWORD tid = GetCurrentThreadId();
    char out[1200];
    int m = snprintf(out, sizeof(out), "[%08u][T%04u] %s\r\n", (unsigned)tick, (unsigned)tid, buf);
    if (m <= 0) return;
    if ((size_t)m >= sizeof(out)) m = (int)sizeof(out) - 1;
    if (!g_state.cs_inited) return;
    EnterCriticalSection(&g_state.cs);
    if (g_state.hLog != INVALID_HANDLE_VALUE) {
        DWORD w = 0;
        /* NO FlushFileBuffers here. WriteFile hands the bytes to the KERNEL's
           file cache, which is not process memory - it survives the process
           dying, including a TerminateProcess or a __fastfail that no handler
           can intercept. FlushFileBuffers only additionally forces the disk,
           which protects against OS crash or power loss, not against this
           process faulting - and it cost ~0.5ms per line, which is what made
           logging unusable in a live scene. Verified by killing a process with
           TerminateProcess and reading back every line. */
        WriteFile(g_state.hLog, out, (DWORD)m, &w, nullptr);
    }
    LeaveCriticalSection(&g_state.cs);
}

/** @copydoc LoggerLogTag */
/** @brief Logs a tag value in hexadecimal.
 *  @param tag The tag value to record.
 */
/** @brief Logs a tag value in hexadecimal.
 *  @param tag The tag value to record.
 */
void LoggerLogTag(uint32_t tag) {
    LoggerWrite("TAG OldTag=0x%08X", tag);
}

/** @copydoc LoggerLogModelCopy */
/** @brief Logs the bone count for a model-copy operation.
 *  @param bone_count Number of bones in the copied model.
 */
/** @brief Logs the bone count for a model-copy operation.
 *  @param bone_count Number of bones in the copied model.
 */
void LoggerLogModelCopy(uint32_t bone_count) {
  LoggerWrite("ModelCopy bones=%u", bone_count);
}

/** @copydoc LoggerHexDump */
/** @brief Dumps a raw byte buffer as hexadecimal to the log.
 *  @param label Short label for the dump line.
 *  @param data Pointer to the bytes to dump.
 *  @param len Number of bytes (truncated to kLogHexCap).
 */
/** @brief Dumps a raw byte buffer as hexadecimal to the log.
 *  @param label Short label for the dump line.
 *  @param data Pointer to the bytes to dump.
 *  @param len Number of bytes (truncated to @ref kLogHexCap).
 */
void LoggerHexDump(const char* label, const void* data, size_t len) {
  if (data == nullptr || len == 0) return;
  /* Hex dumps are the loudest thing in the log and are all render-path
     (MODEL_HDR, SESS_HDR, MESH0/1, VTX*, STATE). Gate them on the label the
     same way LoggerWrite gates its format string. */
  if ((ActiveMask() & ClassifyFormat(label)) == 0) return;
  size_t orig = len;
  bool truncated = false;
  if (len > kLogHexCap) {
    len = kLogHexCap;
    truncated = true;
  }
  const uint8_t* p = static_cast<const uint8_t*>(data);
  char hex[kLogHexCap * 3 + 1];
  size_t pos = 0;
  for (size_t i = 0; i < len && pos + 3 < sizeof(hex); ++i) {
    int written = snprintf(hex + pos, sizeof(hex) - pos, "%02X ", p[i]);
    if (written > 0) pos += static_cast<size_t>(written);
  }
  if (pos > 0 && hex[pos - 1] == ' ') hex[pos - 1] = '\0';
  if (truncated) {
    LoggerWrite("%s hex=%s (trunc %zu->%zu)", label, hex, orig, kLogHexCap);
  } else {
    LoggerWrite("%s hex=%s", label, hex);
  }
}

/** @copydoc LoggerDumpState */
/** @brief Dumps selected fields from a runtime state structure.
 *  @param label Short label for the dump line.
 *  @param state Pointer to the state buffer.
 *  @param state_size Size of the buffer in bytes (minimum 0x34).
 */
/** @brief Dumps selected fields from a runtime state structure.
 *  @param label Short label for the dump line.
 *  @param state Pointer to the state buffer.
 *  @param state_size Size of the buffer in bytes (minimum 0x34).
 */
void LoggerDumpState(const char* label, const void* state, uint32_t state_size) {
  if (state == nullptr || state_size < 0x34) return;
  const uint8_t* s = static_cast<const uint8_t*>(state);
  uint32_t dw[0x34] = {};
  uint32_t copy_len = state_size;
  if (copy_len > sizeof(dw)) copy_len = sizeof(dw);
  std::memcpy(dw, s, copy_len);
  uint32_t ch0cnt = dw[0xE];
  uint32_t ch3cnt = dw[0x14];
  uint32_t idx_div3 = dw[0x2C];
  uint32_t data_ptr = dw[0x2E];
  uint32_t mats_cookie = dw[0x6];
  uint32_t poly0 = dw[0x2F];
  uint32_t poly1 = dw[0x30];
  LoggerWrite("%s ch0=%u ch3=%u idx/3=%u dataPtr=0x%08X matsCookie=0x%08X poly={%u,%u}",
              label, ch0cnt, ch3cnt, idx_div3, data_ptr, mats_cookie, poly0, poly1);
}

namespace {

/** Formats n dwords at `off` as hex, or "--------" per field when `present`
 *  is false. A state field that its flag bit did not select is never written
 *  by TransformStateBuild, so those bytes still belong to the CALLER's
 *  buffer - printing them as data showed Granny cookies and Engine.exe code
 *  addresses in the quat/scale columns, which reads exactly like memory
 *  corruption and is nothing of the sort. */
void FormatStateField(char* out, size_t cap, const uint8_t* s, uint32_t size,
                      uint32_t off, int n, bool present) {
  size_t used = 0;
  out[0] = 0;
  for (int i = 0; i < n; ++i) {
    const bool have = present && (off + (uint32_t)(i + 1) * 4u) <= size;
    uint32_t v = 0;
    if (have) std::memcpy(&v, s + off + (uint32_t)i * 4, 4);
    int w = have ? snprintf(out + used, cap - used, i ? ",0x%08X" : "0x%08X", v)
                 : snprintf(out + used, cap - used, i ? ",--------" : "--------");
    if (w <= 0 || (size_t)w >= cap - used) break;
    used += (size_t)w;
  }
  out[cap - 1] = 0;
}

} // namespace

/** @brief Dumps the transform fields of a bone state buffer.
 *
 *  Emits the bone index and flags alongside the values, and marks each field
 *  the flags did not request - without those two the line cannot be told
 *  apart from a corrupt read. Classified kLogRender: this fires per bone per
 *  frame and is off under the default mask.
 *
 *  @param label      Short label for the dump line.
 *  @param state      Pointer to the bone state buffer.
 *  @param state_size Size of the buffer in bytes (minimum 0x60).
 */
void LoggerDumpBoneState(const char* label, const void* state, uint32_t state_size) {
  if (state == nullptr || state_size < 0x60) return;
  /* Drop before formatting: this is the loudest site in the tree. */
  if ((LoggerGetMask() & kLogRender) == 0) return;

  const uint8_t* s = static_cast<const uint8_t*>(state);
  uint32_t bone = 0, flags = 0;
  std::memcpy(&bone, s + 0x08, 4);
  std::memcpy(&flags, s + 0x0C, 4);

  /* TransformStateBuild writes 0x20 under flags&1, 0x50 under flags&4 and
     0x60 under flags&8 - see src/math/transform_math.cpp. */
  char pos[48], quat[64], scale[48];
  FormatStateField(pos, sizeof(pos), s, state_size, 0x20, 3, (flags & 1) != 0);
  FormatStateField(quat, sizeof(quat), s, state_size, 0x50, 4, (flags & 4) != 0);
  FormatStateField(scale, sizeof(scale), s, state_size, 0x60, 3, (flags & 8) != 0);

  LoggerWrite("%s bone=%u flags=0x%02X pos=%s quat=%s scale=%s",
              label, bone, flags, pos, quat, scale);
}

/** @copydoc LoggerShutdown */
/** @brief Flushes and closes the log file; releases the critical section. */
/** @brief Flushes and closes the log file; releases the critical section. */
void LoggerShutdown() {
    if (!g_state.cs_inited) return;
    EnterCriticalSection(&g_state.cs);
    if (g_state.hLog != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(g_state.hLog);
        CloseHandle(g_state.hLog);
        g_state.hLog = INVALID_HANDLE_VALUE;
    }
    LeaveCriticalSection(&g_state.cs);
}

/** @copydoc LoggerSafeCopyPath */
/** @brief Safely copies a path string with SEH-protected readability probe.
 *  @param path Source path (may be an invalid pointer).
 *  @param out Destination buffer.
 *  @param out_size Size of the destination buffer.
 *  @return true if the path was valid and copied, false otherwise.
 */
/** @brief Safely copies a path string with SEH-protected readability probe.
 *  @param path Source path (may be an invalid pointer).
 *  @param out Destination buffer.
 *  @param out_size Size of the destination buffer.
 *  @return true if the path was valid and copied, false otherwise.
 */
bool LoggerSafeCopyPath(const char* path, char* out, size_t out_size) {
    if (out == nullptr || out_size == 0) return false;
    out[0] = '\0';
    if (path == nullptr) {
        snprintf(out, out_size, "<null:0x00000000>");
        return false;
    }
    // Probe readability with SEH; copy truncated to kLogPathCap.
    __try {
        if (IsBadReadPtr(path, 1)) {
            snprintf(out, out_size, "<bad:0x%08X>", (unsigned)(uintptr_t)path);
            return false;
        }
        size_t len = 0;
        while (len < kLogPathCap && path[len] != '\0') {
            volatile char c = path[len];
            (void)c;
            len++;
        }
        size_t copy_len = len < out_size - 1 ? len : out_size - 1;
        for (size_t i = 0; i < copy_len; ++i) out[i] = path[i];
        out[copy_len] = '\0';
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        snprintf(out, out_size, "<bad:0x%08X>", (unsigned)(uintptr_t)path);
        return false;
    }
}

/** @copydoc LoggerMapFileCookie */
/** @brief Registers a file-cookie to path association for diagnostic lookup.
 *  @param cookie The file cookie value (must be non-zero).
 *  @param path Path string to associate (safely copied).
 */
/** @brief Registers a file-cookie to path association for diagnostic lookup.
 *  @param cookie The file cookie value (must be non-zero).
 *  @param path Path string to associate (safely copied).
 */
void LoggerMapFileCookie(uint32_t cookie, const char* path) {
    if (cookie == 0) return;
    char safe[kLogPathCap + 1];
    bool valid = LoggerSafeCopyPath(path, safe, sizeof(safe));
    LoggerWrite("FILE_COOKIE cookie=0x%08X path=%s%s", cookie, safe, valid ? "" : " (ptr)");
    if (!g_state.cs_inited) {
        LoggerInitIfNeeded();
        if (!g_state.cs_inited) return;
    }
    EnterCriticalSection(&g_state.cs);
    // Update existing entry if found.
    for (size_t i = 0; i < kFileCookieMapSize; ++i) {
        if (g_state.cookie_map[i].used && g_state.cookie_map[i].cookie == cookie) {
            size_t n = strlen(safe);
            if (n > kLogPathCap) n = kLogPathCap;
            memcpy(g_state.cookie_map[i].path, safe, n + 1);
            LeaveCriticalSection(&g_state.cs);
            return;
        }
    }
    // Insert at next circular position.
    uint32_t idx = g_state.cookie_map_next % kFileCookieMapSize;
    g_state.cookie_map[idx].cookie = cookie;
    {
        size_t n = strlen(safe);
        if (n > kLogPathCap) n = kLogPathCap;
        memcpy(g_state.cookie_map[idx].path, safe, n + 1);
    }
    g_state.cookie_map[idx].used = true;
    g_state.cookie_map_next++;
    LeaveCriticalSection(&g_state.cs);
}

/** @copydoc LoggerLookupFileCookie */
/** @brief Retrieves the path previously associated with a file cookie.
 *  @param cookie The file cookie to look up.
 *  @return Pointer to a thread-local buffer containing the path, or a placeholder string.
 */
/** @brief Retrieves the path previously associated with a file cookie.
 *  @param cookie The file cookie to look up.
 *  @return Pointer to a thread-local buffer containing the path, or a placeholder string.
 */
const char* LoggerLookupFileCookie(uint32_t cookie) {
    if (cookie == 0) return "<null cookie>";
    if (!g_state.cs_inited) return "<no map>";
    EnterCriticalSection(&g_state.cs);
    const char* found = nullptr;
    for (size_t i = 0; i < kFileCookieMapSize; ++i) {
        if (g_state.cookie_map[i].used && g_state.cookie_map[i].cookie == cookie) {
            found = g_state.cookie_map[i].path;
            break;
        }
    }
    // Copy to thread-local buffer so caller can use after Leave.
    static thread_local char tl_buf[kLogPathCap + 16];
    if (found != nullptr) {
        size_t n = strlen(found);
        if (n > kLogPathCap) n = kLogPathCap;
        memcpy(tl_buf, found, n + 1);
    } else {
        snprintf(tl_buf, sizeof(tl_buf), "<unknown:0x%08X>", cookie);
        found = tl_buf;
        LeaveCriticalSection(&g_state.cs);
        return tl_buf;
    }
    LeaveCriticalSection(&g_state.cs);
    return tl_buf;
}

/** @copydoc LoggerSetFileIsAnimation */
/** @brief Tags a file cookie as an animation or non-animation file.
 *  @param cookie The file cookie value (must be non-zero).
 *  @param isAnimation true if the file contains animation data.
 */
/** @brief Tags a file cookie as an animation or non-animation file.
 *  @param cookie The file cookie value (must be non-zero).
 *  @param isAnimation true if the file contains animation data.
 */
void LoggerSetFileIsAnimation(uint32_t cookie, bool isAnimation) {
    if (cookie == 0) return;
    if (!g_state.cs_inited) LoggerInitIfNeeded();
    if (!g_state.cs_inited) return;
    EnterCriticalSection(&g_state.cs);
    for (size_t i=0;i<kFileCookieMapSize;++i) if (g_state.is_animation_cookie[i]==cookie) { g_state.is_animation_map[i]=isAnimation; LeaveCriticalSection(&g_state.cs); return; }
    uint32_t idx = g_state.cookie_map_next % kFileCookieMapSize;
    g_state.is_animation_cookie[idx]=cookie; g_state.is_animation_map[idx]=isAnimation;
    LeaveCriticalSection(&g_state.cs);
}

/** @copydoc LoggerIsAnimationFile */
/** @brief Queries whether a file cookie has been tagged as an animation file.
 *  @param cookie The file cookie to query.
 *  @return true if tagged as animation, false otherwise.
 */
/** @brief Queries whether a file cookie has been tagged as an animation file.
 *  @param cookie The file cookie to query.
 *  @return true if tagged as animation, false otherwise.
 */
bool LoggerIsAnimationFile(uint32_t cookie) {
    if (cookie==0) return false;
    if (!g_state.cs_inited) return false;
    EnterCriticalSection(&g_state.cs);
    for (size_t i=0;i<kFileCookieMapSize;++i) if (g_state.is_animation_cookie[i]==cookie) { bool v=g_state.is_animation_map[i]; LeaveCriticalSection(&g_state.cs); return v; }
    LeaveCriticalSection(&g_state.cs);
    return false;
}

} // namespace granny
#endif
