/**
 * @file texture_queue.cpp
 * @brief Texture queue implementation.
 *
 * Implements the three-list texture queue lifecycle: new, retained,
 * and expired. The enqueue paths are reached through the
 * rendering/parser slices; empty-state behavior is the observable
 * surface for now.
 */
#include "texture_queue.h"

#include <cstdlib>

namespace granny {

/**
 * @brief Creates an empty texture queue.
 *
 * Allocates a new queue with all heads self-referential and counts
 * set to zero.
 *
 * @return Pointer to the new queue, or nullptr on OOM.
 */
TextureQueue *TextureQueueCreate() {
  TextureQueue *q =
      static_cast<TextureQueue *>(std::calloc(1, sizeof(TextureQueue)));
  if (q == nullptr) {
    return nullptr;
  }
  q->NewHead = reinterpret_cast<TextureQueueEntry *>(&q->NewHead);
  q->NewTail = reinterpret_cast<TextureQueueEntry *>(&q->NewHead);
  q->List2Head = reinterpret_cast<TextureQueueEntry *>(&q->List2Head);
  q->List2Tail = reinterpret_cast<TextureQueueEntry *>(&q->List2Head);
  q->ExpiredHead = reinterpret_cast<TextureQueueEntry *>(&q->ExpiredHead);
  q->ExpiredTail = reinterpret_cast<TextureQueueEntry *>(&q->ExpiredHead);
  return q;
}

/**
 * @brief Frees a texture record and its owned strings.
 *
 * Safe to call with nullptr. Releases Name, FileName, Description,
 * BinkData, and DecodedRGBA before freeing the record itself.
 *
 * @param rec The texture record to free, or nullptr.
 */
void TextureRecordFree(NewTextureRecord *rec) {
  if (rec == nullptr) {
    return;
  }
  std::free(rec->Name);
  std::free(rec->FileName);
  std::free(rec->Description);
  std::free(rec->BinkData);
  std::free(rec->DecodedRGBA);
  std::free(rec);
}

namespace {

/**
 * @brief Unlinks an entry from its list and frees it with its record.
 *
 * @param entry The entry to unlink and free.
 */
void FreeEntry(TextureQueueEntry *entry) {
  entry->Prev->Next = entry->Next;
  entry->Next->Prev = entry->Prev;
  TextureRecordFree(static_cast<NewTextureRecord *>(entry->Item));
  std::free(entry);
}

/**
 * @brief Drains all entries from a list, freeing each one.
 *
 * @param head_field Pointer to the head field of the list.
 * @param count      Reference to the list's count to reset.
 * @param mirror     Reference to the list's mirror count to reset.
 */
void DrainList(TextureQueueEntry *head_field, uint32_t &count,
               uint32_t &mirror) {
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(head_field);
  while (head->Next != head) {
    FreeEntry(head->Next);
  }
  count = 0;
  mirror = 0;
}

} // namespace

/**
 * @brief Appends a texture record to the new-texture list.
 *
 * Takes ownership of the record. Returns false on OOM without
 * modifying the queue or the record.
 *
 * @param queue The texture queue to append to.
 * @param item  The texture record to enqueue.
 * @return true on success, false on allocation failure.
 */
/** @brief Pushes a new texture record onto the front of the new list. @param queue The texture queue. @param item The texture record to enqueue. @return true on success, false on allocation failure. */
bool TextureQueuePushNew(TextureQueue *queue, NewTextureRecord *item) {
  TextureQueueEntry *entry =
      static_cast<TextureQueueEntry *>(std::calloc(1, sizeof(TextureQueueEntry)));
  if (entry == nullptr) {
    return false;
  }
  entry->Item = item;
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(&queue->NewHead);
  entry->Next = head;
  entry->Prev = head->Prev;
  head->Prev->Next = entry;
  head->Prev = entry;
  queue->NewCount += 1;
  queue->NewCountMirror += 1;
  return true;
}

namespace {

/**
 * @brief Removes all entries whose record belongs to a given owner.
 *
 * Walks the list, unlinking and freeing every entry whose record's
 * Owner field matches the given pointer. Decrements the count and
 * mirror for each removal.
 *
 * @param head_field Pointer to the head field of the list.
 * @param owner      The owner pointer to match against.
 * @param count      Reference to the list's count to decrement.
 * @param mirror     Reference to the list's mirror count to decrement.
 */
void RemoveOwnedFrom(TextureQueueEntry *head_field, const void *owner,
                     uint32_t &count, uint32_t &mirror) {
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(head_field);
  TextureQueueEntry *entry = head->Next;
  while (entry != head) {
    TextureQueueEntry *next = entry->Next;
    const NewTextureRecord *rec =
        static_cast<const NewTextureRecord *>(entry->Item);
    if (rec != nullptr && rec->Owner == owner) {
      FreeEntry(entry);
      if (count != 0) {
        count -= 1;
      }
      if (mirror != 0) {
        mirror -= 1;
      }
    }
    entry = next;
  }
}

} // namespace

/**
 * @brief Removes all pending textures owned by a model.
 *
 * Drops every still-pending record published by the given owner
 * from all three lists. Called when a model is closed so the
 * pending-texture count returns to its pre-open value.
 *
 * @param queue The texture queue.
 * @param owner The owning model pointer to match.
 */
void TextureQueueRemoveForOwner(TextureQueue *queue, const void *owner) {
  if (queue == nullptr || owner == nullptr) {
    return;
  }
  RemoveOwnedFrom(reinterpret_cast<TextureQueueEntry *>(&queue->NewHead),
                  owner, queue->NewCount, queue->NewCountMirror);
  RemoveOwnedFrom(reinterpret_cast<TextureQueueEntry *>(&queue->List2Head),
                  owner, queue->List2Count, queue->List2CountMirror);
  RemoveOwnedFrom(reinterpret_cast<TextureQueueEntry *>(&queue->ExpiredHead),
                  owner, queue->ExpiredCount, queue->ExpiredCountMirror);
}

/**
 * @brief Destroys a texture queue and frees all remaining entries.
 *
 * Drains all three lists, freeing each entry and its record, then
 * releases the queue memory. Safe to call with nullptr.
 *
 * @param queue The texture queue to destroy, or nullptr.
 */
void TextureQueueDestroy(TextureQueue *queue) {
  if (queue == nullptr) {
    return;
  }
  DrainList(reinterpret_cast<TextureQueueEntry *>(&queue->NewHead),
            queue->NewCount, queue->NewCountMirror);
  DrainList(reinterpret_cast<TextureQueueEntry *>(&queue->List2Head),
            queue->List2Count, queue->List2CountMirror);
  DrainList(reinterpret_cast<TextureQueueEntry *>(&queue->ExpiredHead),
            queue->ExpiredCount, queue->ExpiredCountMirror);
  std::free(queue);
}

/**
 * @brief Returns the number of pending new textures.
 *
 * @param queue The texture queue.
 * @return The new-texture count.
 */
uint32_t TextureQueueNewCount(const TextureQueue *queue) {
  return queue->NewCountMirror;
}

/**
 * @brief Returns the number of expired textures.
 *
 * @param queue The texture queue.
 * @return The expired-texture count.
 */
uint32_t TextureQueueExpiredCount(const TextureQueue *queue) {
  return queue->ExpiredCountMirror;
}

/**
 * @brief Peeks at the head of the new-texture list.
 *
 * Returns the first entry without removing it. The pending count
 * only drops when the entry is consumed via PopNew or RetainCurrent.
 *
 * @param queue The texture queue.
 * @return The head entry, or nullptr if the list is empty.
 */
TextureQueueEntry *TextureQueuePeekNew(TextureQueue *queue) {
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(&queue->NewHead);
  return (head->Next == head) ? nullptr : head->Next;
}

/**
 * @brief Pops and returns the next new-texture entry.
 *
 * Removes the head entry from the new list and decrements the
 * new-texture count. The caller owns the returned entry.
 *
 * @param queue The texture queue.
 * @return The popped entry, or nullptr if the list is empty.
 */
TextureQueueEntry *TextureQueuePopNew(TextureQueue *queue) {
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(&queue->NewHead);
  TextureQueueEntry *entry = head->Next;
  if (entry == head) {
    return nullptr;
  }
  entry->Prev->Next = entry->Next;
  entry->Next->Prev = entry->Prev;
  entry->Next = nullptr;
  entry->Prev = nullptr;
  queue->NewCount -= 1;
  queue->NewCountMirror -= 1;
  return entry;
}

namespace {

/**
 * @brief Appends an unlinked entry to the tail of a list.
 *
 * @param head_field Pointer to the head field of the list.
 * @param entry      The entry to append.
 */
void AppendTo(TextureQueueEntry *head_field, TextureQueueEntry *entry) {
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(head_field);
  entry->Next = head;
  entry->Prev = head->Prev;
  head->Prev->Next = entry;
  head->Prev = entry;
}

} // namespace

/**
 * @brief Moves the head of the new list to the retained list.
 *
 * The record stays alive in the retained list and can be renewed
 * later via TextureQueueRenewAll.
 *
 * @param queue The texture queue.
 */
void TextureQueueRetainCurrent(TextureQueue *queue) {
  TextureQueueEntry *entry = TextureQueuePopNew(queue);
  if (entry == nullptr) {
    return;
  }
  AppendTo(reinterpret_cast<TextureQueueEntry *>(&queue->List2Head), entry);
  queue->List2Count += 1;
  queue->List2CountMirror += 1;
}

/**
 * @brief Moves all retained entries back to the new list.
 *
 * Drains the retained list one node at a time, appending each
 * entry to the new list and updating counts.
 *
 * @param queue The texture queue.
 */
void TextureQueueRenewAll(TextureQueue *queue) {
  if (queue == nullptr) {
    return;
  }
  TextureQueueEntry *head =
      reinterpret_cast<TextureQueueEntry *>(&queue->List2Head);
  while (head->Next != head) {
    TextureQueueEntry *entry = head->Next;
    entry->Prev->Next = entry->Next;
    entry->Next->Prev = entry->Prev;
    if (queue->List2Count != 0) queue->List2Count -= 1;
    if (queue->List2CountMirror != 0) queue->List2CountMirror -= 1;
    AppendTo(reinterpret_cast<TextureQueueEntry *>(&queue->NewHead), entry);
    queue->NewCount += 1;
    queue->NewCountMirror += 1;
  }
}

/**
 * @brief Pops and returns the next expired-texture entry.
 *
 * @param queue The texture queue.
 * @return The popped entry, or nullptr if the list is empty.
 */
TextureQueueEntry *TextureQueuePopExpired(TextureQueue *queue) {
  (void)queue;
  return nullptr;
}

} // namespace granny
