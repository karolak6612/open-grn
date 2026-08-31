/**
 * @file old_mesh_parser.h
 * @brief Old-format GRN mesh geometry, vertex streams, and texture block parser.
 */
#ifndef GRANNY_FORMAT_OLD_MESH_PARSER_H
#define GRANNY_FORMAT_OLD_MESH_PARSER_H

#include <cstdint>
#include <vector>
#include "old_parse.h"

namespace granny {

/**
 * @struct OldMeshChild
 * @brief Sub-mesh segment containing vertex coordinates, normals, and UV texture blocks.
 */
struct OldMeshChild {
  uint32_t PointCount = 0;          ///< Number of vertex points.
  const uint8_t *Points = nullptr;  ///< Pointer to XYZ float point data.
  uint32_t NormalCount = 0;         ///< Number of normal vectors.
  const uint8_t *Normals = nullptr; ///< Pointer to XYZ float normal data.

  /**
   * @struct TexBlock
   * @brief Texture UV coordinate stream block descriptor.
   */
  struct TexBlock {
    uint32_t Stride = 0;            ///< Component stride in floats.
    uint32_t Count = 0;             ///< Element count.
    const uint8_t *Data = nullptr;  ///< Pointer to UV float coordinate data.
  };
  std::vector<TexBlock> TexBlocks;  ///< Array of UV coordinate blocks.
  uint32_t TexCount = 0;            ///< Number of UV coordinate blocks.
};

/**
 * @struct OldMeshEntry
 * @brief Container entry for a mesh, including triangle indices, bone weights, and children.
 */
struct OldMeshEntry {
  uint32_t PolyCount = 0;                 ///< Number of triangle indices.
  const uint8_t *PolyData = nullptr;      ///< Pointer to triangle index buffer.
  uint32_t WeightVertexCount = 0;         ///< Number of weighted vertices.
  uint32_t WeightDataCount = 0;           ///< Number of bone weight records.
  const uint8_t *WeightData = nullptr;    ///< Pointer to bone weight data payload.
  std::vector<uint32_t> WeightOffsets;    ///< Offsets into weight data per vertex.
  uint32_t ChildCount = 0;                ///< Number of child mesh segments.
  std::vector<OldMeshChild> Children;     ///< Array of child mesh segments.
};

/**
 * @struct OldMeshContext
 * @brief Parsed mesh context holding all mesh entries from a .grn file.
 */
struct OldMeshContext {
  std::vector<OldMeshEntry> Entries;      ///< Vector of parsed mesh entries.
};

/**
 * @brief Parses an old-format child mesh chunk (0xCA5E0603 / 0xCA5E0604).
 * @param child  Output child mesh data structure.
 * @param stream Stream positioned at child chunk.
 */
void ParseChild(OldMeshChild &child, OldStream &stream);

/**
 * @brief Parses an old-format mesh entry chunk (0xCA5E0601).
 * @param entry  Output mesh entry data structure.
 * @param stream Stream positioned at mesh entry chunk.
 */
void ParseMeshEntry(OldMeshEntry &entry, OldStream &stream);

/**
 * @brief Parses the top-level mesh container chunk (0xCA5E0602).
 * @param stream         Stream positioned at mesh container.
 * @param meshes         Output vector of parsed mesh entries.
 * @param sentinel_count Output sentinel count.
 */
void ParseMeshContainer(OldStream &stream, std::vector<OldMeshEntry> &meshes,
                        uint32_t &sentinel_count);

} // namespace granny

#endif // GRANNY_FORMAT_OLD_MESH_PARSER_H
