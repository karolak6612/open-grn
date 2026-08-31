/**
 * @file pak_format.h
 * @brief Game PAK archive container structures and on-disk memory layouts.
 */
#ifndef GRANNY_PAK_FORMAT_H
#define GRANNY_PAK_FORMAT_H


#include <stddef.h>
#include <stdint.h>

#pragma pack(push, 4)

/**
 * @struct PakHeader
 * @brief 0x100-byte PAK file header read on PAK open.
 */
typedef struct PakHeader {
  uint32_t Reserved00;            ///< +0x00 Header identifier / reserved.
  uint32_t EntryCount;           ///< +0x04 Number of chunk entries in PAK file (little-endian).
  uint8_t  Reserved08[0x100 - 8]; ///< +0x08 Remainder of the 0x100 header block.
} PakHeader;

/**
 * @struct PakChunkHeader
 * @brief 0x0C-byte discriminator header preceding each PAK entry.
 */
typedef struct PakChunkHeader {
  uint32_t ChunkType; ///< +0x00 Chunk discriminator: 0x40 = model (0x4AA body), 0x41 = motion (0x100 body).
  uint32_t Reserved0; ///< +0x04 Reserved (observed 0).
  uint32_t Reserved1; ///< +0x08 Reserved (observed 0).
} PakChunkHeader;

/**
 * @struct PakModelEntry
 * @brief Body payload for chunkType 0x40 (model asset mapping, 0x4AA bytes).
 */
typedef struct PakModelEntry {
  char     Name[32];            ///< +0x00 Model .grn asset name (NUL-terminated ASCII).
  uint8_t  Payload[0x4AA - 32]; ///< +0x20 Model mapping payload data (0x48A bytes).
} PakModelEntry;

/**
 * @struct PakMotionEntry
 * @brief Body payload for chunkType 0x41 (motion/animation asset mapping, 0x100 bytes).
 */
typedef struct PakMotionEntry {
  char     Name[32];             ///< +0x00 Motion .grn asset name (NUL-terminated ASCII).
  uint8_t  Payload[0x100 - 32];  ///< +0x20 Motion mapping payload data (0xE0 bytes).
} PakMotionEntry;

/**
 * @struct PakEntry
 * @brief Unified container structure for enumerating arbitrary PAK chunk entries.
 */
typedef struct PakEntry {
  PakChunkHeader Header; ///< +0x00 Chunk header.
  union {
    PakModelEntry  Model;  ///< Valid when Header.ChunkType == 0x40.
    PakMotionEntry Motion; ///< Valid when Header.ChunkType == 0x41.
    uint8_t              Raw[0x4AA]; ///< Raw payload bytes.
  } Body; ///< +0x0C Body union.
} PakEntry;

/**
 * @struct TexturePakEntryHeader
 * @brief 0x50-byte on-disk texture entry header inside texture PAK files.
 */
typedef struct TexturePakEntryHeader {
  char     Name[24];               ///< +0x00 Texture name (NUL-terminated ASCII).
  uint8_t  Unknown18[8];           ///< +0x18 Reserved fields.
  uint16_t Width;                  ///< +0x20 Texture width in pixels.
  int16_t  Height;                 ///< +0x22 Texture height in pixels.
  uint8_t  Subtype;                ///< +0x24 Pixel format subtype (raw 16/32-bit or IJL JPEG).
  uint8_t  Unknown25[0x50 - 0x25]; ///< +0x25 Remainder of header block.
} TexturePakEntryHeader;

#pragma pack(pop)

/* 32-bit ABI invariants: every struct pack(4), 4-byte pointers, no
 * widening for host convenience (AGENTS.md Hard Rules). */
static_assert(sizeof(PakHeader) == 0x100, "pak header block is 0x100 bytes");
static_assert(offsetof(PakHeader, EntryCount) == 0x04, "EntryCount at +0x04");

static_assert(sizeof(PakChunkHeader) == 0x0C, "chunk header is 0xC");
static_assert(offsetof(PakChunkHeader, ChunkType) == 0x00, "ChunkType at +0");
static_assert(offsetof(PakChunkHeader, Reserved0) == 0x04, "Reserved0 at +4");
static_assert(offsetof(PakChunkHeader, Reserved1) == 0x08, "Reserved1 at +8");

static_assert(sizeof(PakModelEntry) == 0x4AA, "model entry is 0x4AA bytes");
static_assert(offsetof(PakModelEntry, Name) == 0x00, "ModelEntry Name at +0");
static_assert(offsetof(PakModelEntry, Payload) == 32, "ModelEntry Payload at +32");

static_assert(sizeof(PakMotionEntry) == 0x100, "motion entry is 0x100 bytes");
static_assert(offsetof(PakMotionEntry, Name) == 0x00, "MotionEntry Name at +0");
static_assert(offsetof(PakMotionEntry, Payload) == 32, "MotionEntry Payload at +32");

static_assert(sizeof(TexturePakEntryHeader) == 0x50, "texture pak entry header is 0x50 bytes");

#endif /* GRANNY_PAK_FORMAT_H */
