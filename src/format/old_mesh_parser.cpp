/**
 * @file old_mesh_parser.cpp
 * @brief Old-format GRN mesh geometry chunk parsing implementation.
 */
#include "old_mesh_parser.h"
#include <cstring>

namespace granny {

void ParseChild(OldMeshChild &child, OldStream &stream) {
  child = OldMeshChild{};
  if (OldTag(stream) != 0xCA5E0603u) {
    return;
  }
  OldStream sub = OldSubStream(stream);
  uint32_t guard = 0;
  while (OldHasMore(sub) && guard++ < 10000) {
    const uint32_t tag = OldTag(sub);
    const uint32_t span = OldChunkSpan(sub);
    if (tag == 0xCA5E0801u && span <= 0x1000000u) {
      child.PointCount = span / 12;
      child.Points = OldData(sub);
    } else if (tag == 0xCA5E0802u && span <= 0x1000000u) {
      child.NormalCount = span / 12;
      child.Normals = OldData(sub);
    } else if (tag == 0xCA5E0804u) {
      OldStream blocks = OldSubStream(sub);
      uint32_t bguard = 0;
      while (OldHasMore(blocks) && bguard++ < 10000) {
        if (OldTag(blocks) == 0xCA5E0803u) {
          const uint8_t *data = OldData(blocks);
          const uint32_t bspan = OldChunkSpan(blocks);
          if (data != nullptr && bspan >= 4 && bspan <= 0x1000000u) {
            OldMeshChild::TexBlock block;
            std::memcpy(&block.Stride, data, 4);
            if (block.Stride == 0) continue;
            block.Count = (bspan - 4) / (block.Stride * 4);
            block.Data = data + 4;
            child.TexBlocks.push_back(block);
          }
        }
        OldAdvance(blocks);
      }
      child.TexCount = static_cast<uint32_t>(child.TexBlocks.size());
    }
    OldAdvance(sub);
  }
}

void ParseMeshEntry(OldMeshEntry &entry, OldStream &stream) {
  entry = OldMeshEntry{};
  if (OldTag(stream) != 0xCA5E0601u) {
    return;
  }
  OldStream sub = OldSubStream(stream);
  uint32_t guard = 0;
  while (OldHasMore(sub) && guard++ < 10000) {
    const uint32_t tag = OldTag(sub);
    const uint32_t span = OldChunkSpan(sub);
    if (tag == 0xCA5E0604u) {
      const uint32_t ccount = OldSubStreamCount(sub);
      entry.Children.resize(ccount);
      entry.ChildCount = ccount;
      OldStream children = OldSubStream(sub);
      size_t i = 0;
      uint32_t cguard = 0;
      while (OldHasMore(children) && i < ccount && cguard++ < 10000) {
        ParseChild(entry.Children[i], children);
        i++;
        OldAdvance(children);
      }
    } else if (tag == 0xCA5E0702u && span <= 0x1000000u) {
      const uint8_t *data = OldData(sub);
      if (data != nullptr) {
        uint32_t vcount = 0;
        std::memcpy(&vcount, data, 4);
        if (vcount < 0x100000 && span >= 12) {
          entry.WeightVertexCount = vcount;
          entry.WeightDataCount = span / 4;
          entry.WeightData = data;
          entry.WeightOffsets.resize(vcount);
          const uint8_t *p = data + 12;
          uint32_t dword_off = 0;
          const uint32_t payload_dwords = (span - 12) / 4;
          for (uint32_t v = 0; v < vcount && dword_off < payload_dwords; ++v) {
            if (p + 4 > data + span) break;
            entry.WeightOffsets[v] = dword_off;
            uint32_t bones = 0;
            std::memcpy(&bones, p, 4);
            if (p + 4 + static_cast<size_t>(bones) * 8 > data + span) break;
            dword_off += 1 + bones * 2;
            p += 4 + bones * 8;
          }
        } else {
          entry.WeightVertexCount = 0;
          entry.WeightDataCount = 0;
          entry.WeightData = nullptr;
        }
      }
    } else if (tag == 0xCA5E0901u && span <= 0x1000000u) {
      entry.PolyCount = span / 24;
      entry.PolyData = OldData(sub);
    }
    OldAdvance(sub);
  }
}

void ParseMeshContainer(OldStream &stream, std::vector<OldMeshEntry> &meshes,
                        uint32_t &sentinel_count) {
  const uint32_t count = OldSubStreamCount(stream);
  sentinel_count = count + 1;
  if (meshes.empty()) {
    meshes.emplace_back();
  } else {
    meshes.resize(1);
  }
  meshes.resize(static_cast<size_t>(count) + 1);
  OldStream sub = OldSubStream(stream);
  size_t i = 1;
  uint32_t guard = 0;
  while (OldHasMore(sub) && i <= count && guard++ < 10000) {
    ParseMeshEntry(meshes[i], sub);
    i++;
    OldAdvance(sub);
  }
}

} // namespace granny
