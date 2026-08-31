/**
 * @file old_texture.h
 * @brief Old-format GRN texture section parser (0xCA5E0304) and texture format derivation.
 */
#ifndef GRANNY_RUNTIME_OLD_TEXTURE_H
#define GRANNY_RUNTIME_OLD_TEXTURE_H

#include <cstdint>
#include <vector>

#include "model.h"
#include "old_parse.h"

namespace granny {

struct OldContext; // defined in old_model.h

/**
 * @brief One 0x0303 texture-member chunk of a 0x0305 texture entry.
 *
 * The value-struct {v0, v4, v8} = the dwords at the chunk's data pointer
 * (the texture W materialization reads *(ptr + 0/4/8)). The CHICKEN's
 * {0x80, 0x80, 0x04} drives the accepted converter path.
 */
struct OldTextureMember {
  uint32_t Value0;   ///< v0 (OldMemberValueA).
  uint32_t Value1;   ///< v4 (OldMemberValueB).
  uint32_t Value2;   ///< v8 (OldMemberValueC; the converter accept key).
  uint32_t Size;     ///< The chunk span (OldMemberSize; the W's +0x5C).
  const uint8_t *Data; ///< The member data (the W's +0x60 texture-set src).
};

/**
 * @brief One 0x0304 texture section entry (the 0x0301 chunk).
 *
 * Contains the members and type-ids. Only entries with members become
 * real W objects.
 */
struct OldTextureEntry {
  std::vector<uint32_t> TypeIds; ///< Type-id references for this entry.
  std::vector<OldTextureMember> Members; ///< Texture member value-structs.
};

/**
 * @brief Parses the 0xCA5E0304 texture section container.
 *
 * Sentinel-append pattern: one entry per 0x0301 sub-chunk.
 *
 * @param stream The chunk stream positioned on the container.
 * @param out The output vector of texture entries.
 */
void ParseTextureContainer(OldStream &stream, std::vector<OldTextureEntry> &out);

/**
 * @brief Derives the Format[14] array from a texture member's value-struct.
 *
 * The exact computation performed as the virtual dispatch inside
 * OldObjectRegistryMaterialize. Returns false when v8 is outside every
 * default converter's accept set, leaving format untouched.
 *
 * @param v0 First value dword.
 * @param v4 Second value dword.
 * @param v8 Third value dword (converter accept key).
 * @param size The chunk span.
 * @param format Output Format[14] array.
 * @return True if v8 was accepted by a converter.
 */
bool DeriveTextureFormatPublic(uint32_t v0, uint32_t v4, uint32_t v8,
                               uint32_t size, uint32_t format[14]);

/**
 * @brief Materializes texture W slots into the model's material table.
 *
 * Iterates texture entries, derives formats, and fills Model::MaterialTexSlot
 * entries for textures whose v8 is accepted by a converter.
 *
 * @param ctx The old-format parse context.
 * @param model The model to populate.
 */
void MaterializeTextureSlots(OldContext &ctx, Model *model);

/**
 * @brief Scores a texture format against a reference table entry.
 * @param tex The texture's Format[14] array.
 * @param tbl The reference table entry (14 dwords).
 * @return The computed score (lower is better).
 */
int OldFormatScore(const uint32_t tex[14], const uint32_t tbl[14]);

/**
 * @brief Finds the best-matching texture format from an allowed set.
 * @param tex The texture's Format[14] array.
 * @param allowed Boolean mask of which table entries are allowed.
 * @param outWinner Receives the index of the winning entry.
 * @return The best score (lower is better), or 0x7fffffff if none.
 */
int TextureScoreWinner(const uint32_t tex[14], const uint32_t allowed[16], int *outWinner);

/**
 * @brief Returns a pointer to the static texture format table.
 * @return Pointer to the 16x14 texture format table.
 */
const uint32_t (*TextureTable())[14];

/**
 * @brief Validates a Bink texture header by checking the magic bytes.
 * @param data Pointer to the start of the Bink data.
 * @param size Size of the data in bytes.
 * @return True if the header magic matches a known Bink variant.
 */
bool BinkValidateHeader(const uint8_t *data, uint32_t size);

/**
 * @brief Decodes Bink texture pixels to RGBA.
 *
 * Attempts to use the Bink codec if available; falls back to a synthetic
 * decode path with deterministic output.
 *
 * @param binkData Pointer to the Bink data.
 * @param binkSize Size of the Bink data.
 * @param width Texture width in pixels.
 * @param height Texture height in pixels.
 * @param binkOpenFlags Flags passed to Bink_Open.
 * @param copyFlags Flags passed to Bink_CopyToBuffer.
 * @param outRGBA Output buffer (width * height * 4 bytes).
 * @return True on successful decode.
 */
bool BinkDecodePixels(const uint8_t *binkData, uint32_t binkSize,
                      uint32_t width, uint32_t height,
                      uint32_t binkOpenFlags, uint32_t copyFlags,
                      uint8_t *outRGBA);

/**
 * @brief Returns the Bink_Open flags for a given alpha mode.
 * @param hasAlpha Whether the texture has an alpha channel.
 * @return The flags value for Bink_Open.
 */
uint32_t BinkOpenFlagsFor(bool hasAlpha);

/**
 * @brief Returns the Bink_CopyToBuffer flags for a given alpha/mode.
 * @param hasAlpha Whether the texture has an alpha channel.
 * @param flag Additional mode flag.
 * @return The flags value for Bink_CopyToBuffer.
 */
uint32_t BinkCopyFlagsFor(bool hasAlpha, bool flag);

} // namespace granny

#endif /* GRANNY_RUNTIME_OLD_TEXTURE_H */
