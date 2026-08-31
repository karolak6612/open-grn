/**
 * @file texture_queue.h
 * @brief Texture queue management for pending, retained, and expired textures.
 *
 * Manages three intrusive doubly-linked lists (new, retained, expired)
 * that track texture records through their lifecycle from parse to
 * consumer consumption.
 */
#ifndef GRANNY_RUNTIME_TEXTURE_QUEUE_H
#define GRANNY_RUNTIME_TEXTURE_QUEUE_H

#include <cstdint>

namespace granny {

/**
 * @brief Node in a doubly-linked texture queue list.
 *
 * Wraps a texture record and links it into one of the queue's lists.
 */
struct TextureQueueEntry {
  TextureQueueEntry *Next; ///< Next entry in the list.
  TextureQueueEntry *Prev; ///< Previous entry in the list.
  void *Item;              ///< Tagged texture record payload.
};

/**
 * @brief Triple-linked texture queue with three lists.
 *
 * Maintains new, retained, and expired texture lists. Each list uses
 * a sentinel-head pattern with separate count and mirror fields.
 */
struct TextureQueue {
  TextureQueueEntry *NewHead;    ///< Head of the new-texture list.
  TextureQueueEntry *NewTail;    ///< Tail of the new-texture list.
  uint32_t NewCount;             ///< Number of entries in the new list.
  uint32_t NewCountMirror;       ///< Mirror of new count (read by accessor).
  TextureQueueEntry *List2Head;  ///< Head of the retained-texture list.
  TextureQueueEntry *List2Tail;  ///< Tail of the retained-texture list.
  uint32_t List2Count;           ///< Number of entries in the retained list.
  uint32_t List2CountMirror;     ///< Mirror of retained count.
  TextureQueueEntry *ExpiredHead;  ///< Head of the expired-texture list.
  TextureQueueEntry *ExpiredTail;  ///< Tail of the expired-texture list.
  uint32_t ExpiredCount;         ///< Number of entries in the expired list.
  uint32_t ExpiredCountMirror;   ///< Mirror of expired count.
};

static_assert(sizeof(TextureQueue) == 0x30, "texture queue is 0x30 bytes");

/**
 * @brief Pending new-texture record carrying scalar metadata.
 *
 * Owned by a queue entry. Contains texture dimensions, format, and
 * Bink codec state copied from the parsed section buffer so the
 * record outlives the parse buffer's destruction.
 */
struct NewTextureRecord {
  const void *Owner;   ///< Model that produced this texture record.
  char *Name;          ///< Owned copy of the object's name string.
  char *FileName;      ///< Owned copy of the file name string.
  char *Description;   ///< Owned copy of the description string.
  uint32_t Width;      ///< Texture width in pixels.
  uint32_t Height;     ///< Texture height in pixels.
  uint32_t FormatCode; ///< Texture format selector for the converter.
  uint32_t Size;       ///< Byte span of the texture member data.
  uint32_t Format[14]; ///< Derived texture format fields.
  bool FormatValid;    ///< Whether DeriveTextureFormat accepted the code.
  bool HasAlpha;       ///< Whether the texture has an alpha channel.
  uint8_t BinkHeader[16]; ///< First 16 bytes of raw Bink header for magic validation.
  uint32_t BinkHeaderSize; ///< Size of the Bink header data.
  uint8_t *BinkData;   ///< Owned raw Bink compressed data.
  uint32_t BinkSize;   ///< Size of the Bink compressed data.
  uint8_t *DecodedRGBA; ///< Owned decoded RGBA pixel buffer.
  uint32_t DecodedSize; ///< Size of the decoded RGBA buffer.
  uint32_t SlotKey;    ///< MaterialTexSlot key for consumer surface storage.
};

/**
 * @brief Frees a texture record and its owned strings.
 *
 * Safe to call with nullptr. Releases Name, FileName, Description,
 * BinkData, and DecodedRGBA before freeing the record itself.
 *
 * @param rec The texture record to free, or nullptr.
 */
void TextureRecordFree(NewTextureRecord *rec);

/**
 * @brief Creates an empty texture queue.
 *
 * Allocates a new queue with all heads self-referential and counts
 * set to zero.
 *
 * @return Pointer to the new queue, or nullptr on OOM.
 */
TextureQueue *TextureQueueCreate();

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
bool TextureQueuePushNew(TextureQueue *queue, NewTextureRecord *item);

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
void TextureQueueRemoveForOwner(TextureQueue *queue, const void *owner);

/**
 * @brief Destroys a texture queue and frees all remaining entries.
 *
 * Drains all three lists, freeing each entry and its record, then
 * releases the queue memory. Safe to call with nullptr.
 *
 * @param queue The texture queue to destroy, or nullptr.
 */
void TextureQueueDestroy(TextureQueue *queue);

/**
 * @brief Returns the number of pending new textures.
 *
 * @param queue The texture queue.
 * @return The new-texture count.
 */
uint32_t TextureQueueNewCount(const TextureQueue *queue);

/**
 * @brief Returns the number of expired textures.
 *
 * @param queue The texture queue.
 * @return The expired-texture count.
 */
uint32_t TextureQueueExpiredCount(const TextureQueue *queue);

/**
 * @brief Peeks at the head of the new-texture list.
 *
 * Returns the first entry without removing it. The pending count
 * only drops when the entry is consumed via PopNew or RetainCurrent.
 *
 * @param queue The texture queue.
 * @return The head entry, or nullptr if the list is empty.
 */
TextureQueueEntry *TextureQueuePeekNew(TextureQueue *queue);

/**
 * @brief Pops and returns the next new-texture entry.
 *
 * Removes the head entry from the new list and decrements the
 * new-texture count. The caller owns the returned entry.
 *
 * @param queue The texture queue.
 * @return The popped entry, or nullptr if the list is empty.
 */
TextureQueueEntry *TextureQueuePopNew(TextureQueue *queue);

/**
 * @brief Moves the head of the new list to the retained list.
 *
 * The record stays alive in the retained list and can be renewed
 * later via TextureQueueRenewAll.
 *
 * @param queue The texture queue.
 */
void TextureQueueRetainCurrent(TextureQueue *queue);

/**
 * @brief Moves all retained entries back to the new list.
 *
 * Drains the retained list one node at a time, appending each
 * entry to the new list and updating counts.
 *
 * @param queue The texture queue.
 */
void TextureQueueRenewAll(TextureQueue *queue);

/**
 * @brief Pops and returns the next expired-texture entry.
 *
 * @param queue The texture queue.
 * @return The popped entry, or nullptr if the list is empty.
 */
TextureQueueEntry *TextureQueuePopExpired(TextureQueue *queue);

} // namespace granny

#endif /* GRANNY_RUNTIME_TEXTURE_QUEUE_H */
