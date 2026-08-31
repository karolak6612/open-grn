/**
 * @file old_parse.h
 * @brief Old-format legacy chunk-stream parsing helpers.
 *
 * Provides the stream cursor and tag/data accessors for navigating
 * the old-format section descriptor table, shared by the model and
 * animation parsing paths.
 */

#ifndef GRANNY_RUNTIME_OLD_PARSE_H
#define GRANNY_RUNTIME_OLD_PARSE_H

#include <cstdint>

#include "animation.h"
#include "file_location.h"
#include "model.h"

namespace granny {

/** Old-format section tags. */
constexpr uint32_t kSectionStrings = 0xCA5E0102u;
constexpr uint32_t kSectionObject = 0xCA5E0103u;

/** Old-format chunk tags. */
constexpr uint32_t kChunkText = 0xCA5E0200u;
constexpr uint32_t kChunkBonesContainer = 0xCA5E0507u;
constexpr uint32_t kChunkSkeleton = 0xCA5E0505u;
constexpr uint32_t kChunkBoneList = 0xCA5E0508u;
constexpr uint32_t kChunkBone = 0xCA5E0506u;
constexpr uint32_t kChunkAnimationsContainer = 0xCA5E1205u;
constexpr uint32_t kChunkTransformTrack = 0xCA5E1204u;
constexpr uint32_t kChunkHeaderContainer = 0xCA5E1003u;

/**
 * @brief Chunk-stream cursor over a loaded section.
 *
 * Tracks the base pointer, section size, and current walk position.
 */
struct OldStream {
  const uint8_t *base; ///< Base pointer to section data.
  uint32_t section_size; ///< Total size of the section in bytes.
  uint32_t index; ///< Current chunk index.
  uint32_t total; ///< Total number of chunks in the stream.
};

/**
 * @brief Checks if the stream has more chunks to visit.
 * @param s The stream cursor.
 * @return True if index < total.
 */
bool OldHasMore(const OldStream &s);

/**
 * @brief Reads the tag of the current chunk.
 * @param s The stream cursor.
 * @return The 4-byte tag, or 0 if out of bounds.
 */
uint32_t OldTag(const OldStream &s);

/**
 * @brief Returns a pointer to the current chunk's data.
 * @param s The stream cursor.
 * @return Pointer to data, or nullptr if out of bounds.
 */
const uint8_t *OldData(const OldStream &s);

/**
 * @brief Reads the size field of the current chunk.
 * @param s The stream cursor.
 * @return The size value, or 0 if out of bounds.
 */
uint32_t OldSizeAt(const OldStream &s);

/**
 * @brief Advances the stream by one chunk (flag-1 advance).
 * @param s The stream cursor to advance.
 */
void OldAdvance(OldStream &s);

/**
 * @brief Creates a sub-stream spanning the current chunk's children.
 * @param s The parent stream cursor.
 * @return A new stream cursor for the sub-stream.
 */
OldStream OldSubStream(const OldStream &s);

/**
 * @brief Counts the chunks in a sub-stream.
 * @param s The stream cursor whose sub-stream to count.
 * @return Number of chunks in the sub-stream.
 */
uint32_t OldSubStreamCount(const OldStream &s);

/**
 * @brief Computes the byte span of the current chunk.
 * @param s The stream cursor.
 * @return Byte offset difference to next chunk, or 0 for the last chunk.
 */
uint32_t OldChunkSpan(const OldStream &s);

/**
 * @brief Parses old-format animation data from loaded sections.
 *
 * Walks the location's sections for the animation load: string table
 * into ctx, the 0xCA5E1204 transform tracks (the durations; the
 * animation's duration = the max of the tracks' last times).
 *
 * @param loc The file location to parse from.
 * @param anim The animation to populate.
 * @param ctx String table context for name resolution.
 * @return True if at least one section was processed.
 */
bool OldParseAnimation(FileLocation &loc, Animation *anim,
                       SectionContext &ctx);

} // namespace granny

#endif /* GRANNY_RUNTIME_OLD_PARSE_H */
