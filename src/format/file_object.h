/**
 * @file file_object.h
 * @brief Session file object with intrusive linked lists for sequences and controls.
 */

#ifndef GRANNY_RUNTIME_FILE_OBJECT_H
#define GRANNY_RUNTIME_FILE_OBJECT_H

#include <cstdint>

#include "model.h"

namespace granny {

/**
 * @brief Intrusive doubly-linked list node for file object entries.
 */
struct FileListEntry {
  FileListEntry *Next; ///< +0x00 next entry
  FileListEntry *Prev; ///< +0x04 previous entry
  void *Item;          ///< +0x08 tagged model copy for sequences
};

/**
 * @brief The session's file object (0x38 bytes) holding open sequences and controls.
 *
 * List 1 holds sequence entries with tagged model copies; list 2 holds controls.
 */
struct FileObject {
  uint32_t Zero0;          ///< +0x00
  uint32_t Zero4;          ///< +0x04
  double Duration;         ///< +0x08 file duration (max animation duration)
  FileListEntry *List1Head;///< +0x10 sequence list head
  FileListEntry *List1Tail;///< +0x14 sequence list tail
  uint32_t List1Count;     ///< +0x18 sequence count
  uint32_t List1CountMirror;///< +0x1C mirrored count
  FileListEntry *List2Head;///< +0x20 control list head
  FileListEntry *List2Tail;///< +0x24 control list tail
  uint32_t List2Count;     ///< +0x28 control count
  uint32_t List2CountMirror;///< +0x2C mirrored count
  uint32_t Zero30;         ///< +0x30
  uint32_t Gap34;          ///< +0x34
};

static_assert(sizeof(FileObject) == 0x38, "file object is 0x38 bytes");

/**
 * @brief Creates a new file object with empty lists.
 * @return Newly allocated file object, or null on allocation failure.
 */
FileObject *FileObjectCreate();

/**
 * @brief Destroys a file object and releases all entries in list 1.
 * @param file File object to destroy (may be null).
 */
void FileObjectDestroy(FileObject *file);

/**
 * @brief Appends an item to the sequence list (list 1).
 * @param file File object.
 * @param item Item to append.
 * @return Newly created list entry, or null on allocation failure.
 */
FileListEntry *FileObjectListAppend(FileObject *file, void *item);

/**
 * @brief Removes an item from the sequence list (list 1).
 * @param file File object.
 * @param item Item to remove.
 * @return true if the item was found and removed.
 */
bool FileObjectListRemove(FileObject *file, void *item);

/**
 * @brief Appends an item to the control list (list 2).
 * @param file File object.
 * @param item Item to append.
 * @return Newly created list entry, or null on allocation failure.
 */
FileListEntry *FileObjectList2Append(FileObject *file, void *item);

/**
 * @brief Removes an item from the control list (list 2).
 * @param file File object.
 * @param item Item to remove.
 * @return true if the item was found and removed.
 */
bool FileObjectList2Remove(FileObject *file, void *item);

/**
 * @brief Updates the file duration if the new value is larger.
 * @param file File object.
 * @param duration New duration to consider.
 */
void FileObjectSetDuration(FileObject *file, double duration);

/**
 * @brief Returns the current file duration.
 * @param file File object.
 * @return The duration value.
 */
double FileObjectDuration(const FileObject *file);

/**
 * @brief Advances the current file time by dt.
 * @param file File object.
 * @param dt Time increment.
 */
void FileObjectAdvance(FileObject *file, double dt);

} // namespace granny

#endif /* GRANNY_RUNTIME_FILE_OBJECT_H */
