/**
 * @file file_system.h
 * @brief Session file-system object with pluggable I/O callbacks.
 *
 * Provides the callback-based file system abstraction that can be
 * overridden for custom storage backends (e.g. PAK archives).
 */

#ifndef GRANNY_RUNTIME_FILE_SYSTEM_H
#define GRANNY_RUNTIME_FILE_SYSTEM_H

#include <cstdint>

namespace granny {

/**
 * @brief The session's file-system object (0x18 bytes).
 *
 * Holds function pointers for open/close/seek/read callbacks.
 * The session stores a tagged pointer to this at +0x10.
 * Default callbacks use Win32 file handles (CreateFileA, etc.).
 */
struct FileSystem {
  void *Vtable;    ///< +0x00 vtable pointer
  void *Context;   ///< +0x04 opaque context passed to callbacks
  void *Open;      ///< +0x08 open callback
  void *Close;     ///< +0x0C close callback
  void *Seek;      ///< +0x10 seek callback
  void *Read;      ///< +0x14 read callback
};

static_assert(sizeof(FileSystem) == 0x18, "file system is 0x18 bytes");

/**
 * @brief Creates a new file system with default Win32 callbacks.
 * @return Newly allocated file system, or null on allocation failure.
 */
FileSystem *CreateFileSystem();

/**
 * @brief Destroys a file system.
 * @param fs File system to destroy.
 */
void DestroyFileSystem(FileSystem *fs);

/**
 * @brief Replaces the file system callbacks with custom implementations.
 * @param fs File system to modify.
 * @param open Open callback (granny_open_file_callback).
 * @param close Close callback (granny_close_file_callback).
 * @param seek Seek callback (granny_seek_file_callback).
 * @param read Read callback (granny_read_file_callback).
 */
void FileSystemSetCallbacks(FileSystem *fs, void *open, void *close,
                            void *seek, void *read);

/**
 * @brief Restores default Win32 file callbacks.
 * @param fs File system to reset.
 */
void FileSystemResetCallbacks(FileSystem *fs);

} // namespace granny

#endif /* GRANNY_RUNTIME_FILE_SYSTEM_H */
