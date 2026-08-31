/**
 * @file file_system.cpp
 * @brief File-system object implementation with default Win32 callbacks.
 */

#include "file_system.h"

#include <cstdlib>

#include <windows.h>

namespace granny {

static_assert(sizeof(FileSystem) == 0x18, "FileSystem is 0x18 bytes pack(4)");
static_assert(offsetof(FileSystem, Vtable) == 0x00, "Vtable at +0x00");
static_assert(offsetof(FileSystem, Context) == 0x04, "Context at +0x04");
static_assert(offsetof(FileSystem, Open) == 0x08, "Open at +0x08");
static_assert(offsetof(FileSystem, Close) == 0x0C, "Close at +0x0C");
static_assert(offsetof(FileSystem, Seek) == 0x10, "Seek at +0x10");
static_assert(offsetof(FileSystem, Read) == 0x14, "Read at +0x14");

namespace {

/**
 * @brief Default open callback using CreateFileA.
 * @param ctx Unused context parameter.
 * @param name File path to open.
 * @param[out] handle_out Receives the file handle.
 * @return 0 on success, 0xD on failure.
 */
int __stdcall DefaultOpenFile(void * /*ctx*/, const char *name,
                              void **handle_out) {
  HANDLE h = CreateFileA(name, GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    return 0xD; // GrannyUnableToReadFromFile
  }
  *handle_out = h;
  return 0;
}

/**
 * @brief Default close callback using CloseHandle.
 * @param ctx Unused context parameter.
 * @param handle File handle to close.
 * @return 0 on success.
 */
int __stdcall DefaultCloseFile(void * /*ctx*/, void *handle) {
  CloseHandle(static_cast<HANDLE>(handle));
  return 0;
}

/**
 * @brief Default seek callback using SetFilePointer.
 * @param ctx Unused context parameter.
 * @param handle File handle.
 * @param distance Byte offset to seek to.
 * @return 0 on success, 0xD on failure.
 */
int __stdcall DefaultSeekFile(void * /*ctx*/, void *handle, int32_t distance) {
  if (SetFilePointer(static_cast<HANDLE>(handle), distance, nullptr,
                     FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
    return 0xD;
  }
  return 0;
}

/**
 * @brief Default read callback using ReadFile.
 * @param ctx Unused context parameter.
 * @param handle File handle.
 * @param count Number of bytes to read.
 * @param buffer Destination buffer.
 * @return 0 on success, 0xD on failure or partial read.
 */
int __stdcall DefaultReadFile(void * /*ctx*/, void *handle, uint32_t count,
                              void *buffer) {
  DWORD got = 0;
  if (!ReadFile(static_cast<HANDLE>(handle), buffer, count, &got, nullptr) ||
      got != count) {
    return 0xD;
  }
  return 0;
}

} // namespace

extern "C" void __stdcall FileSystemVtable_OpenByName(void);

/**
 * @brief Creates a new file system with default Win32 callbacks.
 * @return Newly allocated file system, or null on allocation failure.
 */
FileSystem *CreateFileSystem() {
  FileSystem *fs = static_cast<FileSystem *>(std::calloc(1, sizeof(FileSystem)));
  if (fs != nullptr) {
    fs->Vtable = nullptr;
    fs->Context = nullptr;
    FileSystemResetCallbacks(fs);
  }
  return fs;
}

/**
 * @brief Destroys a file system.
 * @param fs File system to destroy.
 */
void DestroyFileSystem(FileSystem *fs) { std::free(fs); }

/**
 * @brief Replaces the file system callbacks with custom implementations.
 * @param fs File system to modify.
 * @param open Open callback (granny_open_file_callback).
 * @param close Close callback (granny_close_file_callback).
 * @param seek Seek callback (granny_seek_file_callback).
 * @param read Read callback (granny_read_file_callback).
 */
void FileSystemSetCallbacks(FileSystem *fs, void *open, void *close,
                            void *seek, void *read) {
  fs->Open = open;
  fs->Close = close;
  fs->Seek = seek;
  fs->Read = read;
}

/**
 * @brief Restores default Win32 file callbacks.
 * @param fs File system to reset.
 */
void FileSystemResetCallbacks(FileSystem *fs) {
  fs->Open = reinterpret_cast<void *>(&DefaultOpenFile);
  fs->Close = reinterpret_cast<void *>(&DefaultCloseFile);
  fs->Seek = reinterpret_cast<void *>(&DefaultSeekFile);
  fs->Read = reinterpret_cast<void *>(&DefaultReadFile);
}

} // namespace granny
