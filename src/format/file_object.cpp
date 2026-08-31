/**
 * @file file_object.cpp
 * @brief File object implementation with intrusive list management.
 */

#include "file_object.h"

#include <cstdlib>
#include "model.h"
#include "control.h"

namespace granny {

/**
 * @brief Creates a new file object with empty lists.
 * @return Newly allocated file object, or null on allocation failure.
 */
FileObject *FileObjectCreate() {
  FileObject *file =
      static_cast<FileObject *>(std::calloc(1, sizeof(FileObject)));
  if (file == nullptr) {
    return nullptr;
  }
  file->List1Head = reinterpret_cast<FileListEntry *>(&file->List1Head);
  file->List1Tail = reinterpret_cast<FileListEntry *>(&file->List1Head);
  file->List2Head = reinterpret_cast<FileListEntry *>(&file->List2Head);
  file->List2Tail = reinterpret_cast<FileListEntry *>(&file->List2Head);
  return file;
}

/**
 * @brief Destroys a file object and releases all entries in list 1 and list 2.
 * @param file File object to destroy (may be null).
 */
void FileObjectDestroy(FileObject *file) {
  if (file == nullptr) {
    return;
  }
  FileListEntry *entry1 = file->List1Head;
  while (entry1 != reinterpret_cast<FileListEntry *>(&file->List1Head)) {
    FileListEntry *next = entry1->Next;
    if (entry1->Item != nullptr) {
      ModelRelease(static_cast<Model *>(entry1->Item));
    }
    std::free(entry1);
    entry1 = next;
  }
  FileListEntry *entry2 = file->List2Head;
  while (entry2 != reinterpret_cast<FileListEntry *>(&file->List2Head)) {
    FileListEntry *next = entry2->Next;
    if (entry2->Item != nullptr) {
      ControlRelease(static_cast<Control *>(entry2->Item));
    }
    std::free(entry2);
    entry2 = next;
  }
  std::free(file);
}

/**
 * @brief Appends an item to the sequence list (list 1).
 * @param file File object.
 * @param item Item to append.
 * @return Newly created list entry, or null on allocation failure.
 */
FileListEntry *FileObjectListAppend(FileObject *file, void *item) {
  FileListEntry *entry =
      static_cast<FileListEntry *>(std::calloc(1, sizeof(FileListEntry)));
  if (entry == nullptr) {
    return nullptr;
  }
  entry->Item = item;
  FileListEntry *head = reinterpret_cast<FileListEntry *>(&file->List1Head);
  entry->Next = head;
  entry->Prev = head->Prev;
  head->Prev->Next = entry;
  head->Prev = entry;
  file->List1Count += 1;
  file->List1CountMirror += 1;
  return entry;
}

/**
 * @brief Removes an item from the sequence list (list 1).
 * @param file File object.
 * @param item Item to remove.
 * @return true if the item was found and removed.
 */
bool FileObjectListRemove(FileObject *file, void *item) {
  FileListEntry *entry = file->List1Head;
  const FileListEntry *head =
      reinterpret_cast<const FileListEntry *>(&file->List1Head);
  while (entry != head) {
    if (entry->Item == item) {
      entry->Prev->Next = entry->Next;
      entry->Next->Prev = entry->Prev;
      std::free(entry);
      file->List1Count -= 1;
      file->List1CountMirror -= 1;
      return true;
    }
    entry = entry->Next;
  }
  return false;
}

/**
 * @brief Appends an item to the control list (list 2).
 * @param file File object.
 * @param item Item to append.
 * @return Newly created list entry, or null on allocation failure.
 */
FileListEntry *FileObjectList2Append(FileObject *file, void *item) {
  FileListEntry *entry =
      static_cast<FileListEntry *>(std::calloc(1, sizeof(FileListEntry)));
  if (entry == nullptr) {
    return nullptr;
  }
  entry->Item = item;
  FileListEntry *head = reinterpret_cast<FileListEntry *>(&file->List2Head);
  entry->Next = head;
  entry->Prev = head->Prev;
  head->Prev->Next = entry;
  head->Prev = entry;
  file->List2Count += 1;
  file->List2CountMirror += 1;
  return entry;
}

/**
 * @brief Removes an item from the control list (list 2).
 * @param file File object.
 * @param item Item to remove.
 * @return true if the item was found and removed.
 */
bool FileObjectList2Remove(FileObject *file, void *item) {
  FileListEntry *entry = file->List2Head;
  const FileListEntry *head =
      reinterpret_cast<const FileListEntry *>(&file->List2Head);
  while (entry != head) {
    if (entry->Item == item) {
      entry->Prev->Next = entry->Next;
      entry->Next->Prev = entry->Prev;
      std::free(entry);
      file->List2Count -= 1;
      file->List2CountMirror -= 1;
      return true;
    }
    entry = entry->Next;
  }
  return false;
}

/**
 * @brief Updates the file duration if the new value is larger.
 * @param file File object.
 * @param duration New duration to consider.
 */
void FileObjectSetDuration(FileObject *file, double duration) {
  if (file->Duration < duration) {
    file->Duration = duration;
  }
}

/**
 * @brief Returns the current file duration.
 * @param file File object.
 * @return The duration value.
 */
double FileObjectDuration(const FileObject *file) { return file->Duration; }

/**
 * @brief Advances the current file time by dt.
 * @param file File object.
 * @param dt Time increment.
 */
void FileObjectAdvance(FileObject *file, double dt) { file->Duration += dt; }

} // namespace granny
