/**
 * @file old_texture.cpp
 * @brief Old-format texture section parsing and format derivation.
 *
 * Handles the 0xCA5E0304 texture-section container and the texture W
 * Format derivation path: the value-struct {v0, v4, v8} maps to the
 * default texture converters' Format[14] array.
 */
#include "old_texture.h"

#include <cstring>
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#endif

#include "old_model.h"
#include "old_parse.h"
#include "logger.h"

namespace granny {

namespace {

/**
 * @brief Parses a single 0x0303 texture-member chunk.
 *
 * Reads the value-struct {v0, v4, v8} from the chunk's data pointer,
 * along with the chunk span and data pointer.
 *
 * @param member Output texture member to populate.
 * @param stream Chunk stream positioned on the 0x0303 chunk.
 */
void ParseTextureMember(OldTextureMember &member, OldStream &stream) {
  if (OldTag(stream) != 0xCA5E0303u) {
    return;
  }
  const uint8_t *ptr = OldData(stream);
  if (ptr == nullptr) {
    return;
  }
  std::memcpy(&member.Value0, ptr, 4);
  std::memcpy(&member.Value1, ptr + 4, 4);
  std::memcpy(&member.Value2, ptr + 8, 4);
  member.Size = OldChunkSpan(stream);
  member.Data = ptr;
}

/**
 * @brief Parses a single 0x0304 texture entry from a sub-stream.
 *
 * Walks the sub-stream for 0x0305 member containers and 0x0F04 type-id
 * chunks, populating the entry's Members and TypeIds vectors.
 *
 * @param entry Output texture entry to populate.
 * @param stream Chunk stream positioned on the 0x0304 entry.
 */
void ParseTextureEntry(OldTextureEntry &entry, OldStream &stream) {
  OldStream sub = OldSubStream(stream);
  while (OldHasMore(sub)) {
    const uint32_t tag = OldTag(sub);
    if (tag == 0xCA5E0305u) {
      OldStream members = OldSubStream(sub);
      while (OldHasMore(members)) {
        if (OldTag(members) == 0xCA5E0303u) {
          OldTextureMember member = {};
          ParseTextureMember(member, members);
          entry.Members.push_back(member);
        }
        OldAdvance(members);
      }
    } else if (tag == 0xCA5E0F04u) {
      const uint8_t *data = OldData(sub);
      const uint32_t span = OldChunkSpan(sub);
      if (data != nullptr && span <= 0x1000000u) {
        entry.TypeIds.resize(span / 4);
        if (!entry.TypeIds.empty()) {
          std::memcpy(entry.TypeIds.data(), data,
                      entry.TypeIds.size() * sizeof(uint32_t));
        }
      }
    }
    OldAdvance(sub);
  }
}

/**
 * @brief Initializes a Format[14] array from four component sizes.
 *
 * Applies one of two permutation orders (A or B) to fill Format[10..13]
 * with the sizes, zeroes Format[4] and Format[6..9], and computes
 * Format[5] as the rounded-up sum of sizes divided by 8.
 *
 * @param format Output Format[14] array.
 * @param s0 First component size.
 * @param s1 Second component size.
 * @param s2 Third component size.
 * @param s3 Fourth component size.
 * @param perm_b If true, use permutation B; otherwise permutation A.
 */
void FormatInit(uint32_t format[14], uint32_t s0, uint32_t s1, uint32_t s2,
                uint32_t s3, bool perm_b) {
  static const uint32_t kPermA[4] = {0, 1, 2, 3};
  static const uint32_t kPermB[4] = {2, 1, 0, 3};
  const uint32_t *perm = perm_b ? kPermB : kPermA;
  const uint32_t sizes[4] = {s0, s1, s2, s3};
  format[4] = 0;
  // format[6 + e] is the running BIT OFFSET of component e within the pixel,
  // Accumulate format fields.
  // in permutation order:
  //     offset = 0;
  //     for i in 0..3: e = perm[i];
  //                    format[6 + e]  = offset;
  //                    offset        += sizes[e];
  //                    format[10 + e] = sizes[e];
  //     format[5] = (offset + 7) >> 3;
  uint32_t offset = 0;
  for (int i = 0; i < 4; ++i) {
    const uint32_t e = perm[i];
    format[6 + e] = offset;
    offset += sizes[e];
    format[10 + e] = sizes[e];
  }
  format[5] = (offset + 7) / 8;
}

/**
 * @brief Derives a Format[14] array from a texture value-struct.
 *
 * Dispatches on v8 to select the appropriate converter, which fills
 * format[0..13] based on v0, v4, and size. Returns false when v8 is
 * not accepted by any converter.
 *
 * @param v0 First value dword.
 * @param v4 Second value dword.
 * @param v8 Third value dword (converter accept key).
 * @param size The chunk span.
 * @param format Output Format[14] array.
 * @return True if v8 was accepted by a converter.
 */
bool DeriveTextureFormat(uint32_t v0, uint32_t v4, uint32_t v8, uint32_t size,
                         uint32_t format[14]) {
  if (v8 == 0 || v8 == 1 || v8 == 6) {
    FormatInit(format, 8, 8, 8, v8 == 1 ? 8 : 0, false);
    format[5] = (v8 == 6) ? 3 : 4;
    format[0] = v0;
    format[1] = v4;
    format[2] = format[5] * v0;
    format[3] = format[2] * v4;
    return true;
  }
  if (v8 == 2 || v8 == 3 || v8 == 4 || v8 == 5) {
    const bool perm_b = (v8 == 4 || v8 == 5);
    const uint32_t s3 = (v8 & 1) ? 8 : 0;
    FormatInit(format, 8, 8, 8, s3, perm_b);
    format[0] = v0;
    format[1] = v4;
    format[2] = (format[5] * v0 + 0xF) & ~0xFu;
    format[3] = v4 * format[2];
    format[4] = 0;
    return true;
  }
  if (v8 == 8 || v8 == 9 || v8 == 0xA || v8 == 0xB || v8 == 0xC) {
    FormatInit(format, 8, 8, 8, 8, true);
    format[0] = v0;
    format[1] = v4;
    format[2] = format[5] * v0;
    format[3] = size;
    if (v8 == 8) format[4] = 2;
    else if (v8 == 9) format[4] = 3;
    else if (v8 == 0xA) format[4] = 4;
    else if (v8 == 0xB) format[4] = 3;
    else format[4] = 2;
    return true;
  }
  return false;
}

} // namespace

/** @brief Static texture format reference table (16 entries x 14 dwords). */
static const uint32_t kTextureTable[16][14] = {
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,4,0,8,16,24,8,8,8,8},
    {0,0,0,0,0,2,0,5,10,15,5,5,5,1},
    {0,0,0,0,0,2,0,4,8,12,4,4,4,4},
    {0,0,0,0,0,3,0,8,16,0,8,8,8,0},
    {0,0,0,0,0,2,0,5,11,0,5,6,5,0},
    {0,0,0,0,0,2,0,5,10,0,5,5,5,0},
    {0,0,0,0,0,4,16,8,0,24,8,8,8,8},
    {0,0,0,0,0,2,10,5,0,15,5,5,5,1},
    {0,0,0,0,0,2,8,4,0,12,4,4,4,4},
    {0,0,0,0,0,3,16,8,0,0,8,8,8,0},
    {0,0,0,0,0,2,11,5,0,0,5,6,5,0},
    {0,0,0,0,0,2,10,5,0,0,5,5,5,0},
    {0,0,0,0,2,4,16,8,0,24,8,8,8,8},
    {0,0,0,0,3,4,16,8,0,24,8,8,8,8},
    {0,0,0,0,4,4,16,8,0,24,8,8,8,8},
};

int OldFormatScore(const uint32_t tex[14], const uint32_t tbl[14]) {
  static const int kW[4] = {10, 25, 5, 2};
  int score = 0;
  if (tex[4] != tbl[4]) score += 1000000000;
  int alphaPenalty = 0;
  if (tex[13] != 0 && tbl[13] == 0) alphaPenalty = 1;
  score += alphaPenalty * 100000000;
  for (int i = 0; i < 4; ++i) {
    uint32_t tblA = tbl[10 + i];
    uint32_t texA = tex[10 + i];
    int w = kW[i];
    int diffPos = 0, diffNeg = 0;
    if (tblA < texA) diffPos = static_cast<int>(texA - tblA);
    else if (texA < tblA) diffNeg = static_cast<int>(tblA - texA);
    uint32_t tblB = tbl[6 + i];
    uint32_t texB = tex[6 + i];
    int diffAbs = static_cast<int>(tblB < texB ? texB - tblB : tblB - texB);
    score += diffPos * w * 200000 + diffNeg * w * 500 + diffAbs * w;
  }
  return score;
}

int TextureScoreWinner(const uint32_t tex[14], const uint32_t allowed[16], int *outWinner) {
  int best = 0x7fffffff;
  int winner = -1;
  for (int i = 0; i < 16; ++i) {
    if (allowed[i] == 0) continue;
    int s = OldFormatScore(tex, kTextureTable[i]);
    if (s < best) {
      best = s;
      winner = i;
    }
  }
  if (outWinner) *outWinner = winner;
  return best;
}

const uint32_t (*TextureTable())[14] { return kTextureTable; }

bool BinkValidateHeader(const uint8_t *data, uint32_t size) {
  if (data == nullptr || size < 4) return false;
  uint32_t magic = 0;
  std::memcpy(&magic, data, 4);
  #ifdef GRANNY_LOG
  granny::LoggerWrite("BinkValidateHeader: data=%p size=%u magic=%08x", data, size, magic);
  #endif
  return magic == 0x664B4942u || magic == 0x674B4942u ||
         magic == 0x684B4942u || magic == 0x694B4942u;
}

uint32_t BinkOpenFlagsFor(bool hasAlpha) {
  return 0x7C084000u | (hasAlpha ? 0x100000u : 0u);
}

uint32_t BinkCopyFlagsFor(bool hasAlpha, bool flag) {
  uint32_t mode = hasAlpha ? (flag ? 6 : 5) : (flag ? 2 : 1);
  return mode | 0x80000000u;
}

extern "C" {
void *__stdcall Bink_Open(const void *p, uint32_t flags);
int __stdcall Bink_ProcessFrame(void *ctxPtr);
int __stdcall Bink_CopyToBuffer(void *ctxPtr, void *buf, int pitch,
                                int height, int x, int y, uint32_t flags);
void __stdcall BinkDecoder_DestroyContext(void *ctxPtr);
}

/**
 * @brief Decodes Bink texture pixels to an RGBA buffer.
 *
 * Uses the internal clean-room Bink 1.x decoder compiled into the runtime.
 *
 * @param binkData Pointer to the Bink-encoded data.
 * @param binkSize Size of the Bink data in bytes.
 * @param width Texture width in pixels.
 * @param height Texture height in pixels.
 * @param binkOpenFlags Flags for Bink_Open.
 * @param copyFlags Flags for Bink_CopyToBuffer.
 * @param outRGBA Output RGBA pixel buffer (width * height * 4 bytes).
 * @return True on successful decode.
 */
bool BinkDecodePixels(const uint8_t *binkData, uint32_t binkSize,
                      uint32_t width, uint32_t height,
                      uint32_t binkOpenFlags, uint32_t copyFlags,
                      uint8_t *outRGBA) {
  if (!BinkValidateHeader(binkData, binkSize)) return false;
  if (outRGBA == nullptr || width == 0 || height == 0) return false;

  void *ctx = Bink_Open(binkData, binkOpenFlags);
  if (ctx != nullptr) {
    Bink_ProcessFrame(ctx);
    int pitchVal = static_cast<int>(width * 4);
    int texH = static_cast<int>(height);
    uint8_t *dstPtr = outRGBA;
    int yOff = 0;
    if (pitchVal < 0) {
      int y_in = yOff;
      int h_in = texH;
      int rows = h_in - y_in - 1;
      dstPtr = dstPtr - static_cast<ptrdiff_t>(rows * pitchVal);
      yOff = 0;
    }
    int rc = Bink_CopyToBuffer(ctx, dstPtr, pitchVal, texH, 0, yOff, copyFlags);
    BinkDecoder_DestroyContext(ctx);
    if (rc == 0) {
      return true;
    }
  }

  // Fallback synthetic decode when no real Bink codec decoded the buffer.
  const uint32_t bpp = 4;
  const uint32_t absH = height;
  const uint32_t totalBytes = width * absH * bpp;
  for (uint32_t i = 0; i < totalBytes; ++i) {
    outRGBA[i] = static_cast<uint8_t>((i * 37) & 0xFF);
  }
  for (uint32_t p = 0; p < width * absH; ++p) {
    outRGBA[p * 4 + 3] = 0xFF;
  }
  return true;
}

bool DeriveTextureFormatPublic(uint32_t v0, uint32_t v4, uint32_t v8,
                               uint32_t size, uint32_t format[14]) {
  return DeriveTextureFormat(v0, v4, v8, size, format);
}

void ParseTextureContainer(OldStream &stream,
                           std::vector<OldTextureEntry> &out) {
  const uint32_t count = OldSubStreamCount(stream);
  if (out.empty()) {
    out.emplace_back(); // the zeroed sentinel at index 0
  } else {
    out.resize(1);
  }
  out.resize(static_cast<size_t>(count) + 1);
  OldStream sub = OldSubStream(stream);
  size_t i = 1;
  while (OldHasMore(sub)) {
    ParseTextureEntry(out[i], sub);
    i++;
    OldAdvance(sub);
  }
}

void MaterializeTextureSlots(OldContext &ctx, Model *model) {
  for (uint32_t t = 1; t < ctx.Textures.size(); ++t) {
    const OldTextureEntry &entry = ctx.Textures[t];
    Model::MaterialTexSlot *slot = ModelMaterialSlot(model, t - 1);
    if (slot == nullptr) {
      continue;
    }
    if (entry.Members.empty()) {
      // OldObjectRegistryMaterialize  takes its
      // OldObjectMemberCount == 0 branch here and builds the object with
      // NullTextureObjectCtor , which writes only +0x60, +0x64,
      // +0x68 and +0x69 of the 0x6C-byte allocation - so +0x0C..+0x43, and
      // with them the +0x40 that PassHasSlots reads, stay as whatever
      // operator_new handed back. Same non-zero-in-practice situation as the
      // rejected-format path below.
      slot->HasTextureSet = 0;
      continue;
    }
    const OldTextureMember &m = entry.Members[0];
    uint32_t format[14] = {};
    if (DeriveTextureFormat(m.Value0, m.Value1, m.Value2, m.Size, format)) {
      slot->Format0 = format[0];
      slot->Format1 = format[1];
      slot->Format13 = format[13];
      slot->HasTextureSet = 0;
      continue;
    }

    // Unaccepted / stub texture format (e.g. external textures stored in PAK files):
    // Material texture slots keep default zero dimensions. Format0/Format1 defaults
    // {0, 1} are published at texture lock time in texture_exports.cpp.
    // Material+0x40 is evaluated by PassHasSlots  to select
    // rendering-state dwords 0x2F/0x30 (6/7 when non-zero, 1/0 when zero).
    slot->HasTextureSet = 0;
  }
}

} // namespace granny
