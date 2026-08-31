/**
 * @file model_exports.cpp
 * @brief Model open/close export implementations.
 *
 * Provides the ABI entry points for opening and closing model files.
 * Handles both modern chunk-stream and legacy section-stream formats.
 */
#include <windows.h>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "cookie.h"
#include "file_location.h"
#include "file_system.h"
#include "model.h"
#include "old_model.h"
#include "old_parse.h"
#include "old_texture.h"
#include "registry.h"
#include "texture_queue.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/** @name Modern chunk-stream section tags */
///@{
constexpr uint32_t kModernSectionTag = 0xCA5E0100u;   ///< Top-level section identifier.
constexpr uint32_t kChunkStringTable = 0xCA5E0200u;   ///< String table chunk tag.
constexpr uint32_t kChunkModelTable = 0xCA5E0400u;    ///< Model table chunk tag.
constexpr uint32_t kChunkModelData = 0xCA5E0500u;     ///< Per-model data chunk tag.
constexpr uint32_t kChunkMeshData = 0xCA5E0800u;      ///< Mesh data chunk tag.
///@}

/**
 * @brief Finds the session associated with a file cookie.
 *
 * @param file_cookie Identifier of the open file session.
 * @return Pointer to the session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/**
 * @brief Duplicates a string or returns an empty string if null.
 *
 * Allocates a heap copy of the input string. Returns an empty string
 * when the input is null or absent.
 *
 * @param s Source string to duplicate, or nullptr for an empty result.
 * @return Heap-allocated copy, or nullptr on allocation failure.
 */
char *DupOrEmpty(const char *s) {
  if (s == nullptr) {
    s = "";
  }
  const size_t n = std::strlen(s) + 1;
  char *copy = static_cast<char *>(std::malloc(n));
  if (copy != nullptr) {
    std::memcpy(copy, s, n);
  }
  return copy;
}

/**
 * @brief Parses the model table chunk from a modern-format stream.
 *
 * Reads the model count and three file-info string indices from the
 * 0xCA5E0400 chunk, allocates model slots, and stores the strings.
 *
 * @param model Target model to populate.
 * @param ctx Section context for string lookup.
 * @param stream Chunk stream positioned at the model table chunk.
 * @return True on success, false on parse or allocation failure.
 */
bool ParseModelTableChunk(granny::Model *model, const granny::SectionContext &ctx,
                          const granny::ChunkStream &stream) {
  const uint8_t *data = granny::StreamData(stream);
  uint32_t model_count;
  std::memcpy(&model_count, data + 4, 4);
  if (!granny::ModelEnsureSlots(model, model_count)) {
    return false;
  }
  uint32_t indices[3];
  std::memcpy(indices, data + 0xC, sizeof(indices));
  for (uint32_t i = 0; i < 3; ++i) {
    granny::GrannyString *str = granny::StreamLookupString(ctx, indices[i]);
    if (str == nullptr) {
      return false;
    }
    granny::ModelSetInfoString(model, i, str);
  }
  return true;
}

/**
 * @brief Parses per-model data from a modern-format chunk stream.
 *
 * Reads the model index, parent index, name strings, and transform
 * matrix from the 0xCA5E0500 chunk. Populates the corresponding
 * model slot and links parent-child relationships.
 *
 * @param model Target model to populate.
 * @param ctx Section context for string lookup.
 * @param stream Chunk stream positioned at the model data chunk.
 * @return True on success, false on parse or index bounds failure.
 */
bool ParseModelDataChunk(granny::Model *model, const granny::SectionContext &ctx,
                          const granny::ChunkStream &stream) {
  const uint8_t *data = granny::StreamData(stream);
  uint32_t model_index;
  uint32_t parent;
  std::memcpy(&model_index, data, 4);
  std::memcpy(&parent, data + 4, 4);
  if (model_index >= model->SlotCount) {
    return false;
  }
  uint8_t *slot = model->Slots + static_cast<size_t>(model_index) * 300;
  uint32_t indices[3];
  std::memcpy(indices, data + 8, sizeof(indices));
  for (uint32_t i = 0; i < 3; ++i) {
    granny::GrannyString *str = granny::StreamLookupString(ctx, indices[i]);
    if (str == nullptr) {
      return false;
    }
    granny::StringRelease(*reinterpret_cast<granny::GrannyString **>(
        slot + i * 4));
    *reinterpret_cast<granny::GrannyString **>(slot + i * 4) = str;
  }
  // 7 dwords at +0x28..+0x40 and the 3x3 matrix at +0x44.
  std::memcpy(slot + 0x28, data + 0x14, 7 * 4);
  std::memcpy(slot + 0x44, data + 0x30, 9 * 4);
  // Keep the slot's local-copy (+0xAC) in sync with the parsed local -
  // the world walk consumes it (standard: ModelSlotFinalize's
  // +0x28 -> +0xAC copy).
  std::memcpy(slot + 0xAC, slot + 0x28, 16 * sizeof(float));
  if (model_index == 0) {
    // The first model's transform block is copied to the file object
    // (model+0x1C.., the same offset as the engine's file object).
    std::memset(slot + 0x24, 0, 4);
    std::memcpy(reinterpret_cast<uint8_t *>(model) + 0x1C, slot + 0x28,
                16 * 4);
  } else if (parent <= model_index) {
    uint8_t *parent_slot =
        model->Slots + static_cast<size_t>(parent) * 300;
    std::memcpy(slot + 0x20, parent_slot + 0x1C, 4);
    std::memcpy(parent_slot + 0x1C, &model_index, 4);
  }
  return true;
}

} // namespace

extern "C" {

/**
 * @brief Touches each byte of a path string to validate readability.
 *
 * Iterates through the string until the null terminator. Used as a
 * separate noinline call to ensure the SEH handler covers the access.
 *
 * @param path Null-terminated string to validate.
 */
/**
 * @brief Touches every byte of a path string to probe readability.
 *
 * Used inside a SEH guard to detect invalid pointers without crashing.
 * Must be a noinline call so the compiler treats it as potentially
 * throwing and extends the try region to cover the dereference.
 *
 * @param path Path string to touch.
 */
__declspec(noinline) static void TouchPathString(const char *path) {
  const volatile char *p = path;
  while (*p != 0) {
    ++p;
  }
}

__declspec(noinline) static bool PathIsReadable(const char *path) {
  __try {
    TouchPathString(path);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

int GrannyOpenModel_Impl(uint32_t file, const char *model_name,
                              granny_model *out) {
  granny::ResultContextPush("GrannyOpenModel");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyOpenModel@12 file=0x%08X path=0x%08X", file, (unsigned)(uintptr_t)model_name);
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (model_name == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->FileCookie = file;
  if (!PathIsReadable(model_name)) {
    return granny::ResultContextSetResult(GrannyUnableToReadFromFile);
  }

  granny::FileReader *reader = nullptr;
  if (!granny::FileSystemOpenByName(session->FileSystem, &reader,
                                    model_name)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToReadFromFile);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  granny::FileLocation loc;
  granny::LocationStatus status = granny::FileLocationInit(&loc, reader);
  #ifdef GRANNY_LOG
    if (loc.SectionCount > 0 && loc.SectionTable != nullptr) {
      granny::LoggerWrite("ENTRY_OPEN OldTag=0x%08X sectionCount=%u", loc.SectionTable[0].Tag, loc.SectionCount);
    }
  #endif
  if (status == granny::LocationStatus::NotGrnFile) {
    granny::FileReaderRelease(reader);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnknownError);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (status == granny::LocationStatus::SectionFailed ||
      loc.SectionCount < 2) {
    granny::FileLocationDestroy(&loc);
    granny::FileReaderRelease(reader);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToParseFile);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  if (loc.SectionTable[0].Tag == kModernSectionTag) {
    if (!granny::FileLocationLoadSection(&loc, 0)) {
      granny::FileLocationDestroy(&loc);
      granny::FileReaderRelease(reader);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToParseFile);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    // Modern stream parse.
    granny::Model *model = granny::ModelCreate();
    if (model == nullptr) {
      granny::FileLocationDestroy(&loc);
      granny::FileReaderRelease(reader);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    granny::ChunkStream stream = {loc.SectionData, loc.SectionSize, 0, 0};
    std::memcpy(&stream.total, loc.SectionData, 4);
    granny::SectionContext ctx = {0, nullptr, 0, nullptr};
    bool ok = true;
    bool fault = false;
    if (stream.total > (stream.section_size - 0x10) / 0xC) {
      // The chunk count implies reads beyond the section; the engine
      // faults here and its exception handler converts the fault to
      // GrannyUnknownError (1). Reproduced deterministically.
      fault = true;
    }
    while (!fault && granny::StreamHasMore(stream)) {
      const uint32_t tag = granny::StreamTag(stream);
      switch (tag) {
      case kChunkStringTable:
        ok = granny::ParseStringTableChunk(ctx, stream);
        break;
      case kChunkModelTable:
        ok = ParseModelTableChunk(model, ctx, stream);
        break;
      case kChunkModelData:
        ok = ParseModelDataChunk(model, ctx, stream);
        break;
      case kChunkMeshData:
        // The 0xCA5E0800 handler (InternalDispatch) derefs the model's
        // mesh vector at +0x68, which is NULL until the mesh-definition
        // machinery exists - the engine faults (oracle: str_d -> 1);
        // reproduced deterministically. The real mesh parsing is a
        // documented future slice.
        if (model->Meshes == nullptr) {
          fault = true;
        }
        break;
      default:
        // Other tags are ignored; handlers for the
        // known tags are dispatched above.
        break;
      }
      if (!ok) {
        break;
      }
      granny::StreamAdvance(stream);
    }
    // Oracle-observed quirk: when only the string table chunk is present
    // (no model-data chunks), the model's first bone name resolves to
    // the string table's entry 0. Reproduced by assigning slot[0]'s name
    // when it is still empty (the engine's exact mechanism is a
    // location-overwrite artifact, unverified).
    if (ok && !fault && ctx.StringCount > 0 && model->SlotCount > 0) {
      uint8_t *slot0 = model->Slots;
      granny::GrannyString *slot_name =
          *reinterpret_cast<granny::GrannyString **>(slot0);
      bool empty = slot_name == nullptr;
      if (!empty && slot_name->Data != nullptr) {
        empty = slot_name->Data[0] == '\0';
      }
      if (empty) {
        granny::GrannyString *str =
            granny::StringCreate(ctx.StringPtrs[0]);
        if (str != nullptr) {
          *reinterpret_cast<granny::GrannyString **>(slot0) = str;
        }
      }
    }
    granny::FileLocationDestroy(&loc);
    granny::FileReaderRelease(reader);
    granny::SectionContextDestroy(ctx);
    if (fault) {
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnknownError);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    if (!ok) {
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToParseFile);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }

    granny_handle_node *node = static_cast<granny_handle_node *>(
        std::calloc(1, sizeof(granny_handle_node)));
    if (node == nullptr) {
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    node->Object = model;

    uint32_t cookie = 0;
    if (!granny::GenerateCookie(session->Models, node, cookie)) {
      std::free(node);
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    out->ObjectCookie = cookie;
    if (!granny::RegistryInsert(session->Models, cookie, node)) {
      std::free(node);
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
#ifdef GRANNY_LOG
    granny::LoggerMapFileCookie(file, model_name);
    granny::LoggerSetFileIsAnimation(file, false);
#endif
    // Load-time cache initialization (the engine's ModelSlotFinalize
    // 0x0): every slot's local-copy at +0xAC starts as a copy of
    // the parsed local at +0x28, so control evaluators can publish there
    // and the world walk can consume it regardless of which parse path
    // filled the slots.
    if (model->FileName == nullptr) {
      model->FileName = granny::StringCreate(model_name);
    }
    for (uint32_t i = 0; i < model->SlotCount; ++i) {
      uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
      std::memcpy(slot + 0xAC, slot + 0x28, 16 * sizeof(float));
    }
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u bones=%u slots=%u meshes=%u",
        _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError,
        granny::ModelBoneCount(model), model->SlotCount, model->MeshCount);
    #endif
      return _gr_log_rc;
    }
  }

  // Old-format dispatch (tag != 0xCA5E0100): the old section streams
  // use the flag-1 advance (index += size + 1). Oracle-verified against
  // the real DWARF_SKELETON.grn: the engine materializes the model
  // with 96 bones (the 0xCA5E0507/0505/0508/0506 family + the
  // object-member names); an old section without the string table
  // yields 0xE.
  {
    granny::Model *model = granny::ModelCreate();
    if (model == nullptr) {
      granny::FileLocationDestroy(&loc);
      granny::FileReaderRelease(reader);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    granny::OldContext ctx = {};
    const bool parsed = granny::OldParseModel(
        loc, model, ctx,
        static_cast<granny::MeshQueue *>(session->MeshManager));
    if (parsed) {
    // Publish one pending "new texture" per parsed old-format texture
    // entry (the 0xCA5E0304 container's 0x0301 sub-chunks; index 0 is
    // ParseTextureContainer's zeroed sentinel, hence the `t = 1` start).
    // In the specification, this queue is populated from the transient per-parse
    // object registry built by OldObjectRegistryMaterialize  during
    // GrnFile_ParseOld ; records are copied because the parse buffer
    // is destroyed while the queue outlives it.
    if (granny::TextureQueue *tq =
            static_cast<granny::TextureQueue *>(session->TextureManager)) {
      // Walk the MATERIALS, not the texture container: the engine's
      // MeshMaterialize  resolves each render pass's texture
      // through MaterialBindingRead on the material's 0x0D03 data, and
      // registers the resulting object in a registry keyed by OBJECT id
      // (so two materials sharing a texture yield ONE pending texture).
      // A material with no 0x0D03 binding falls back to registry slot 0,
      // the "<null texture>" placeholder (NullTextureObjectCtor,
      // 0x0).
      uint32_t seen[64];
      uint32_t seen_count = 0;
      bool null_seen = false;
      for (const auto &entry : ctx.Entries) {
        for (const auto &pass : entry.RenderPasses) {
          if (pass.TextureKey != UINT32_MAX) {
            uint32_t object_id = pass.TextureKey + 1;
            bool dup = false;
            for (uint32_t k = 0; k < seen_count; ++k) {
              if (seen[k] == object_id) { dup = true; break; }
            }
            if (!dup && seen_count < 64) seen[seen_count++] = object_id;
          } else {
            null_seen = true;
          }
        }
      }
      if (seen_count == 0) {
        for (size_t ti = 1; ti < ctx.Textures.size(); ++ti) {
          if (!ctx.Textures[ti].Members.empty()) {
            uint32_t object_id = static_cast<uint32_t>(ti);
            bool dup = false;
            for (uint32_t k = 0; k < seen_count; ++k) {
              if (seen[k] == object_id) { dup = true; break; }
            }
            if (!dup && seen_count < 64) seen[seen_count++] = object_id;
          }
        }
      }
      // The registry returns textures in ascending object ID order.
      for (uint32_t a = 0; a + 1 < seen_count; ++a) {
        for (uint32_t b = a + 1; b < seen_count; ++b) {
          if (seen[b] < seen[a]) {
            const uint32_t tmp = seen[a]; seen[a] = seen[b]; seen[b] = tmp;
          }
        }
      }
      // The "<null texture>" placeholder occupies registry slot 0 and is returned first.
      for (uint32_t si = 0; si <= seen_count; ++si) {
        const bool is_null = (si == 0);
        if (is_null && !null_seen) {
          continue;
        }
        const uint32_t object_id = is_null ? 0u : seen[si - 1];
        granny::NewTextureRecord *rec =
            static_cast<granny::NewTextureRecord *>(
                std::calloc(1, sizeof(granny::NewTextureRecord)));
        if (rec == nullptr) {
          break;
        }
        rec->Owner = model;
        // MaterialTexSlot key for texture lookup: texture-container index - 1.
        rec->SlotKey = is_null ? UINT32_MAX : (object_id - 1u);
        if (is_null) {
          // NullTextureObjectCtor  retains "<null texture>" as the name.
          rec->Name = DupOrEmpty("<null texture>");
          rec->FileName = DupOrEmpty(nullptr);
          rec->Description = DupOrEmpty(nullptr);
        } else {
          // The material's 0x0D03 gives a 1-based TEXTURE-container
          // index; that entry's 0x0F04 type-id list carries the OBJECT
          // id whose __ObjectName/__FileName/__Description the engine
          // hands back. Verified on the mandatory ZOMBIE.grn fixture:
          // its single texture entry's 0x0F04 = {94, 0, 1, 1}, and
          // object 94 is {"zombie_body",
          // "\ZEUS\...\maps\zombie_body.tga"} - exactly the strings
          // the engine returns from GrannyLockNextNewTexture.
          uint32_t name_object = object_id;
          if (object_id < ctx.Textures.size() &&
              !ctx.Textures[object_id].TypeIds.empty()) {
            name_object = ctx.Textures[object_id].TypeIds[0];
          }
          rec->Name = DupOrEmpty(granny::OldResolveDataExtensionName(ctx, name_object));
          rec->FileName = DupOrEmpty(granny::OldResolveDataExtensionFileName(ctx, name_object));
          rec->Description = DupOrEmpty(granny::OldResolveDataExtensionDescription(ctx, name_object));
          // Carry the value-struct / derived format when this object also
          // has a parsed texture entry, so LockNextNewTexture can tell the
          // "has pixel data" case from the rejected-format one.
          if (object_id < ctx.Textures.size() &&
              !ctx.Textures[object_id].Members.empty()) {
            const granny::OldTextureMember &m =
                ctx.Textures[object_id].Members[0];
            rec->Width = m.Value0;
            rec->Height = m.Value1;
            rec->FormatCode = m.Value2;
            rec->Size = m.Size;
            rec->FormatValid = granny::DeriveTextureFormatPublic(
                m.Value0, m.Value1, m.Value2, m.Size, rec->Format);
            // BINK 1.3: hasAlpha from tex+0x34. In legacy GRN the 4th
            // channel size s3 is 8 exactly when v8 is odd (10043B80's
            // FormatInit s3 = (v8&1)?8:0), which matches the engine's
            // hasAlpha bit that later drives Bink_Open 0x100000 and mode
            // 5/6 vs 1/2 (10043D20). Preserve also a BinkHeader copy for
            // the "Not a Bink file" gate at 10043F20/1005D3A8.
            rec->HasAlpha = (m.Value2 & 1u) != 0;
            rec->BinkHeaderSize = 0;
            rec->BinkData = nullptr;
            rec->BinkSize = 0;
            rec->DecodedRGBA = nullptr;
            rec->DecodedSize = 0;
            if (m.Data != nullptr && m.Size >= 16) {
              const size_t copy = (m.Size - 12) < 16 ? (m.Size - 12) : 16;
              std::memcpy(rec->BinkHeader, m.Data + 12, copy);
              rec->BinkHeaderSize = static_cast<uint32_t>(copy);
              size_t binkPayload = (m.Size > 12) ? (m.Size - 12) : 0;
              if (binkPayload > 0) {
                rec->BinkData = static_cast<uint8_t*>(std::malloc(binkPayload));
                if (rec->BinkData) {
                  std::memcpy(rec->BinkData, m.Data + 12, binkPayload);
                  rec->BinkSize = static_cast<uint32_t>(binkPayload);
                }
              }
            } else if (m.Data != nullptr && m.Size >= 4) {
              const size_t copy = m.Size < 16 ? m.Size : 16;
              std::memcpy(rec->BinkHeader, m.Data, copy);
              rec->BinkHeaderSize = static_cast<uint32_t>(copy);
              rec->BinkData = static_cast<uint8_t*>(std::malloc(m.Size));
              if (rec->BinkData) {
                std::memcpy(rec->BinkData, m.Data, m.Size);
                rec->BinkSize = static_cast<uint32_t>(m.Size);
              }
            }
          } else {
            rec->HasAlpha = false;
            rec->BinkHeaderSize = 0;
            rec->BinkData = nullptr;
            rec->BinkSize = 0;
            rec->DecodedRGBA = nullptr;
            rec->DecodedSize = 0;
          }
        }
        if (!granny::TextureQueuePushNew(tq, rec)) {
          granny::TextureRecordFree(rec);
          break;
        }
      }
    }

    }
    granny::FileLocationDestroy(&loc);
    granny::FileReaderRelease(reader);
    if (!parsed || ctx.Strings.StringCount == 0) {
      granny::SectionContextDestroy(ctx.Strings);
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToParseFile);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    // Destroy temporary strings section context.
    granny::SectionContextDestroy(ctx.Strings);
    granny_handle_node *node = static_cast<granny_handle_node *>(
        std::calloc(1, sizeof(granny_handle_node)));
    if (node == nullptr) {
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    node->Object = model;
    uint32_t cookie = 0;
    if (!granny::GenerateCookie(session->Models, node, cookie)) {
      std::free(node);
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    out->ObjectCookie = cookie;
    if (!granny::RegistryInsert(session->Models, cookie, node)) {
      std::free(node);
      granny::ModelRelease(model);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    if (model->FileName == nullptr) {
      model->FileName = granny::StringCreate(model_name);
    }
#ifdef GRANNY_LOG
    granny::LoggerMapFileCookie(file, model_name);
    granny::LoggerSetFileIsAnimation(file, false);
#endif
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u bones=%u slots=%u meshes=%u",
        _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError,
        granny::ModelBoneCount(model), model->SlotCount, model->MeshCount);
    #endif
      return _gr_log_rc;
    }
  }
}

int GrannyCloseModel_Impl(granny_model handle) {
  granny::ResultContextPush("GrannyCloseModel");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyCloseModel@8 hi=0x%08X lo=0x%08X", handle.FileCookie, handle.ObjectCookie);
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(handle.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_registry_node *entry = nullptr;
  if (!granny::RegistryRemove(session->Models, handle.ObjectCookie, &entry)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = static_cast<granny_handle_node *>(entry->Value);
  if (node != nullptr) {
    // Drop this model's still-pending new-texture records. Oracle-
    // verified via tests/differential/granny_new_texture_count_probe.c:
    // the engine's GrannyGetNewTexturesLeft returns to its pre-open
    // value once the model that published those textures is closed
    // (8 -> 0 for ADELINA.grn, 1 -> 0 for DWARF_SKELETON.grn).
    granny::TextureQueueRemoveForOwner(
        static_cast<granny::TextureQueue *>(session->TextureManager),
        node->Object);
    granny::ModelRelease(static_cast<granny::Model *>(node->Object));
    std::free(node);
  }
  std::free(entry);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

// SEH exception handling: The specification installs an MSVC __try/__except
// frame in each exported function to convert memory faults into GrannyUnknownError (1)
// rather than terminating the host process on invalid input pointers.
//
// Each body is compiled as a plain <Name>_Impl and the exported symbol is a
// thin guarded wrapper without C++ unwinding frames.

/**
 * @brief Opens a model file and returns a handle to it.
 *
 * Loads and parses a .grn model file into memory, registering the
 * resulting model in the session's model table for subsequent use.
 *
 * @param file File handle previously obtained from GrannyOpenFile.
 * @param model_name Path to the .grn model file to open.
 * @param out Receives the model handle (file cookie + object cookie) on success.
 * @return GrannyOK on success, or an error code indicating the specific failure.
 */
int __stdcall GrannyOpenModel(uint32_t file, const char *model_name, granny_model *out) {


  __try {
    return GrannyOpenModel_Impl(file, model_name, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Closes a previously opened model and releases its resources.
 *
 * Removes the model from the session's registry and frees all
 * associated memory, including any pending texture records.
 *
 * @param handle Model handle (file + object cookie pair) obtained from GrannyOpenModel.
 * @return GrannyOK on success, or GrannyInvalidHandle if the handle is not recognized.
 */
int __stdcall GrannyCloseModel(granny_model handle) {


  __try {
    return GrannyCloseModel_Impl(handle);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
