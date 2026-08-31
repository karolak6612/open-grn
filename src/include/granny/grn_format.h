/**
 * @file grn_format.h
 * @brief GRN 3D asset container and header memory layout.
 *
 * Binary layout is 32-bit (#pragma pack(push, 4)), 4-byte pointers.
 * All structs include compile-time sizeof and offsetof assertions.
 */
#ifndef GRANNY_GRN_FORMAT_H
#define GRANNY_GRN_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#pragma pack(push, 4)

/** 64-byte file signature size at file offset 0x00. */
#define GRN_SIGNATURE_SIZE 64u

/**
 * @struct GrnHeader
 * @brief 32-byte header located at offset 0x40 in every .grn container:
 * {MagicValue[4], HeaderSize, HeaderFormat, Reserved[2]}.
 */
typedef struct GrnHeader {

  uint32_t MagicValue[4];  ///< +0x00 Magic identifiers: [0]=0xCA5E0000, [1]=section count (3), [2]=CRC, [3]=0.
  uint32_t HeaderSize;     ///< +0x10 Header payload size = file_size - 64.
  uint32_t HeaderFormat;   ///< +0x14 Header format version (0 observed).
  uint32_t Reserved[2];    ///< +0x18 Reserved fields.
} GrnHeader;

/**
 * @struct GrnSectionEntry
 * @brief 0x14-byte section descriptor in the section table at offset 0x60.
 *
 * Base + index*0x14.
 */
typedef struct GrnSectionEntry {
  uint32_t Tag;        ///< +0x00 Section tag (e.g. 0xCA5E0101, 0xCA5E0102, 0xCA5E0103).
  uint32_t Field4;     ///< +0x04 Unused/0 in corpus.
  uint32_t Offset;     ///< +0x08 Absolute file offset of the section data payload.
  uint32_t FieldC;     ///< +0x0C CRC / checksum field.
  uint32_t Field10;    ///< +0x10 Reserved / 0.
} GrnSectionEntry;

/**
 * @struct GrnChunkEntry
 * @brief 0x0C-byte chunk descriptor in the section chunk stream table.
 *
 * Located at section base + 0x10.
 */
typedef struct GrnChunkEntry {
  uint32_t Tag;        ///< +0x00 Chunk tag identifier (e.g. GRN_TAG_*).
  uint32_t DataOffset; ///< +0x04 Offset from section base to chunk payload.
  uint32_t DataSize;   ///< +0x08 Size of payload in bytes.
} GrnChunkEntry;

/* Section chunk stream header helpers. */
#define GRN_CHUNK_TABLE_OFFSET 0x10u
#define GRN_CHUNK_ENTRY_SIZE   0x0Cu

/* Old-format chunk tags (LE 0xCA5E0000|sub). */
#define GRN_TAG_STRINGS         0xCA5E0200u ///< String table container chunk.
#define GRN_TAG_BONES_CONT      0xCA5E0507u ///< Bone list container chunk.
#define GRN_TAG_BONE_LIST       0xCA5E0508u ///< Bone hierarchy list chunk.
#define GRN_TAG_BONE            0xCA5E0506u ///< Individual bone definition chunk.
#define GRN_TAG_MESH_CONT       0xCA5E0602u ///< Mesh container chunk.
#define GRN_TAG_MESH            0xCA5E0601u ///< Mesh definition chunk.
#define GRN_TAG_MESH_MERGE      0xCA5E0603u ///< Mesh merge container chunk.
#define GRN_TAG_MESH_CHILD      0xCA5E0604u ///< Mesh child segment chunk.
#define GRN_TAG_WEIGHTS         0xCA5E0702u ///< Vertex bone weights chunk.
#define GRN_TAG_POINTS          0xCA5E0801u ///< Vertex position stream chunk.
#define GRN_TAG_NORMALS         0xCA5E0802u ///< Vertex normal stream chunk.
#define GRN_TAG_TEXBLOCKS       0xCA5E0804u ///< Texture block container chunk.
#define GRN_TAG_TEXBLOCK        0xCA5E0803u ///< Texture block descriptor chunk.
#define GRN_TAG_POLYS           0xCA5E0901u ///< Triangle polygon index chunk.
#define GRN_TAG_TRANSFORM_TRACK 0xCA5E1204u ///< Animation transform track chunk.
#define GRN_TAG_ANIMS_CONT      0xCA5E1205u ///< Animation container chunk.
#define GRN_TAG_TYPES_CONT      0xCA5E0F03u ///< Data types container chunk.
#define GRN_TAG_OBJECTS_CONT    0xCA5E0B01u ///< Objects container chunk.
#define GRN_TAG_FORMS_CONT      0xCA5E0C01u ///< Render forms container chunk.
#define GRN_TAG_ENTRIES_CONT    0xCA5E0E01u ///< Render entries container chunk.

/**
 * @struct GrnOldBone
 * @brief 68-byte on-disk bone transform definition (chunk 0xCA5E0506).
 */
typedef struct GrnOldBone {
  uint32_t Parent;      ///< +0x00 Parent bone index (0 = root sentinel).
  float Position[3];    ///< +0x04 Local translation vector (XYZ).
  float Quaternion[4];  ///< +0x10 Local orientation quaternion (XYZW).
  float Matrix[9];      ///< +0x20 Local 3x3 orientation/scale matrix (row-major).
} GrnOldBone;

/**
 * @struct GrnTransformTrackHeader
 * @brief 52-byte transform track descriptor header (chunk 0xCA5E1204).
 */
typedef struct GrnTransformTrackHeader {
  uint32_t ChannelId;          ///< +0x00 1-based OBJECTS index -> __ObjectName.
  uint32_t Unknown04;          ///< +0x04 Unused.
  uint32_t FormatFlag;         ///< +0x08 0 = INTERLEAVED, 1 = SPLIT.
  uint32_t PositionMode;       ///< +0x0C Interpolation mode: 0 copy / 1 linear / 2 quad / 3 cubic.
  uint32_t QuaternionMode;     ///< +0x10 Quaternion interpolation mode.
  uint32_t ScaleShearMode;     ///< +0x14 Scale-shear interpolation mode.
  uint32_t TranslationCount;   ///< +0x18 Translation keyframe count.
  uint32_t RotationCount;      ///< +0x1C Rotation keyframe count.
  uint32_t ScaleShearCount;    ///< +0x20 Scale-shear keyframe count.
  uint32_t PositionSelector;   ///< +0x24 Shared knot time vector selector.
  uint32_t QuaternionSelector; ///< +0x28 Quaternion knot time selector.
  uint32_t ScaleShearSelector; ///< +0x2C Scale-shear knot time selector.
  uint32_t Padding30;          ///< +0x30 Padding word.
} GrnTransformTrackHeader;

/**
 * @struct GrnInterleavedFrame
 * @brief 68-byte interleaved animation sample frame.
 */
typedef struct GrnInterleavedFrame {
  float Time;              ///< +0x00 Timestamp in seconds.
  float Translation[3];    ///< +0x04 Translation vector (XYZ).
  float Rotation[4];       ///< +0x10 Rotation quaternion (XYZW).
  float ScaleShear[9];     ///< +0x20 3x3 scale/shear matrix (row-major).
} GrnInterleavedFrame;

/**
 * @struct GrnTexBlock
 * @brief 12-byte texture coordinate block descriptor (chunk 0xCA5E0803).
 */
typedef struct GrnTexBlock {
  uint32_t Stride;     ///< +0x00 Element stride in floats/bytes.
  uint32_t Count;      ///< +0x04 Element count.
  uint32_t DataOffset; ///< +0x08 Offset from section base to UV data.
} GrnTexBlock;

#pragma pack(pop)

/* Layout asserts: must hold on i386 pack(4). */
static_assert(sizeof(GrnHeader) == 0x20, "GrnHeader 32 bytes at 0x40");
static_assert(offsetof(GrnHeader, MagicValue) == 0x00, "GrnHeader MagicValue at +0");
static_assert(offsetof(GrnHeader, HeaderSize) == 0x10, "GrnHeader HeaderSize at +0x10");
static_assert(offsetof(GrnHeader, HeaderFormat) == 0x14, "GrnHeader HeaderFormat at +0x14");
static_assert(offsetof(GrnHeader, Reserved) == 0x18, "GrnHeader Reserved at +0x18");

static_assert(sizeof(GrnSectionEntry) == 0x14, "GrnSectionEntry 0x14 bytes");
static_assert(offsetof(GrnSectionEntry, Tag) == 0x00, "SectionEntry Tag at +0");
static_assert(offsetof(GrnSectionEntry, Field4) == 0x04, "SectionEntry Field4 at +4");
static_assert(offsetof(GrnSectionEntry, Offset) == 0x08, "SectionEntry Offset at +8");
static_assert(offsetof(GrnSectionEntry, FieldC) == 0x0C, "SectionEntry FieldC at +0xC");
static_assert(offsetof(GrnSectionEntry, Field10) == 0x10, "SectionEntry Field10 at +0x10");

static_assert(sizeof(GrnChunkEntry) == 0x0C, "GrnChunkEntry 0xC bytes");
static_assert(offsetof(GrnChunkEntry, Tag) == 0x00, "ChunkEntry Tag at +0");
static_assert(offsetof(GrnChunkEntry, DataOffset) == 0x04, "ChunkEntry DataOffset at +4");
static_assert(offsetof(GrnChunkEntry, DataSize) == 0x08, "ChunkEntry DataSize at +8");

static_assert(sizeof(GrnOldBone) == 68, "GrnOldBone 68 bytes (4+12+16+36)");
static_assert(offsetof(GrnOldBone, Parent) == 0x00, "GrnOldBone Parent at +0");
static_assert(offsetof(GrnOldBone, Position) == 0x04, "GrnOldBone Position at +4");
static_assert(offsetof(GrnOldBone, Quaternion) == 0x10, "GrnOldBone Quaternion at +0x10");
static_assert(offsetof(GrnOldBone, Matrix) == 0x20, "GrnOldBone Matrix at +0x20");

static_assert(sizeof(GrnTransformTrackHeader) == 52, "GrnTransformTrackHeader 52 bytes at +0x00..+0x34");
static_assert(offsetof(GrnTransformTrackHeader, ChannelId) == 0x00, "ChannelId at +0");
static_assert(offsetof(GrnTransformTrackHeader, FormatFlag) == 0x08, "FormatFlag at +8");
static_assert(offsetof(GrnTransformTrackHeader, PositionMode) == 0x0C, "PositionMode at +0x0C");
static_assert(offsetof(GrnTransformTrackHeader, TranslationCount) == 0x18, "tc at +0x18");
static_assert(offsetof(GrnTransformTrackHeader, PositionSelector) == 0x24, "selector at +0x24");

static_assert(sizeof(GrnInterleavedFrame) == 68, "GrnInterleavedFrame 68 bytes");
static_assert(offsetof(GrnInterleavedFrame, Time) == 0x00, "Time at +0");
static_assert(offsetof(GrnInterleavedFrame, Translation) == 0x04, "Translation at +4");
static_assert(offsetof(GrnInterleavedFrame, Rotation) == 0x10, "Rotation at +0x10");
static_assert(offsetof(GrnInterleavedFrame, ScaleShear) == 0x20, "ScaleShear at +0x20");

static_assert(sizeof(GrnTexBlock) == 12, "GrnTexBlock 12 bytes");
static_assert(offsetof(GrnTexBlock, Stride) == 0x00, "TexBlock Stride at +0");
static_assert(offsetof(GrnTexBlock, Count) == 0x04, "TexBlock Count at +4");

#endif /* GRANNY_GRN_FORMAT_H */
