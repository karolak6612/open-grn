/** @file animation_exports.cpp
 *  @brief Animation load and close exports.
 *
 *  Provides GrannyOpenAnimation and GrannyCloseAnimation for loading
 *  animation data from .grn files and managing animation handles.
 */

#include <windows.h>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "animation.h"
#include "control.h"
#include "cookie.h"
#include "file_location.h"
#include "file_system.h"
#include "old_parse.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

constexpr uint32_t kModernSectionTag = 0xCA5E0100u;
constexpr uint32_t kChunkStringTable = 0xCA5E0200u;
constexpr uint32_t kChunkModelTable = 0xCA5E0400u;
constexpr uint32_t kChunkGroupName = 0xCA5E0500u;
constexpr uint32_t kChunkAnimationData = 0xCA5E0501u;

/** @brief Find the session associated with a file cookie.
 *  @param file_cookie Cookie identifying the opened file.
 *  @return Pointer to the Session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/** @brief Parse a model table chunk (0xCA5E0400).
 *
 *  Grows the track-group slots and group-name vector to match the
 *  model count in the chunk.
 *
 *  @param anim  Animation object to populate.
 *  @param stream Chunk stream containing the model table data.
 *  @return true on success, false if allocation fails.
 */
bool ParseAnimModelTable(granny::Animation *anim, const granny::ChunkStream &stream) {
  const uint8_t *data = granny::StreamData(stream);
  uint32_t count;
  std::memcpy(&count, data + 4, 4);
  if (!granny::AnimationEnsureGroups(anim, count)) {
    return false;
  }
  if (!granny::AnimationEnsureNames(anim, count)) {
    return false;
  }
  return true;
}

/** @brief Parse a track-group name chunk (0xCA5E0500).
 *
 *  Resolves the string reference and assigns the group name at the
 *  specified model index.
 *
 *  @param anim    Animation object to populate.
 *  @param ctx     Section context for string table lookups.
 *  @param stream  Chunk stream containing the name data.
 *  @return true on success, false on string or allocation failure.
 */
bool ParseAnimGroupName(granny::Animation *anim,
                        const granny::SectionContext &ctx,
                        const granny::ChunkStream &stream) {
  const uint8_t *data = granny::StreamData(stream);
  uint32_t model_index;
  std::memcpy(&model_index, data, 4);
  granny::GrannyString *name =
      granny::StreamLookupString(ctx, [&]() {
        uint32_t idx;
        std::memcpy(&idx, data + 8, 4);
        return idx;
      }());
  if (name == nullptr) {
    return false;
  }
  if (!granny::AnimationSetGroupName(anim, model_index, name)) {
    granny::StringRelease(name);
    return false;
  }
  return true;
}

/** @brief Parse an animation data chunk (0xCA5E0501).
 *
 *  Reads duration, group index, and the 0x40-byte transform (position,
 *  orientation, scale-shear matrix) and stores it in the group slot.
 *  Updates the animation's duration maximum.
 *
 *  @param anim    Animation object to populate.
 *  @param stream  Chunk stream containing the animation data.
 *  @return true on success, false if the group index is out of range.
 */
bool ParseAnimData(granny::Animation *anim, const granny::ChunkStream &stream) {
  const uint8_t *data = granny::StreamData(stream);
  float duration;
  uint32_t group_index;
  std::memcpy(&duration, data, 4);
  std::memcpy(&group_index, data + 4, 4);
  if (group_index >= anim->GroupCount) {
    return false;
  }
  uint8_t *slot = anim->Groups + static_cast<size_t>(group_index) * 0x50;
  std::memcpy(slot + 0x10, data + 8, 0x40);
  granny::AnimationUpdateDuration(anim, duration);
  return true;
}

} // namespace

extern "C" {

/** @brief Internal implementation of GrannyOpenAnimation.
 *
 *  Opens a .grn file, parses the animation chunks, and registers a
 *  handle in the session's animation registry. Supports both modern
 *  (0xCA5E0100 section tag) and legacy file formats.
 *
 *  @param file  File cookie from a prior GrannyOpenFile call.
 *  @param name  Path to the .grn file to open.
 *  @param out   Receives the animation handle on success.
 *  @return Result code: GrannyOK on success, or an error code.
 */
extern "C" int GrannyOpenAnimation_Impl(uint32_t file, const char *name,
                                   granny_animation *out) {
  granny::ResultContextPush("GrannyOpenAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyOpenAnimation@12 file=0x%08X path=0x%08X", file, (unsigned)(uintptr_t)name);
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
  if (name == nullptr) {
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

  granny::FileReader *reader = nullptr;
  if (!granny::FileSystemOpenByName(session->FileSystem, &reader, name)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToReadFromFile);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  granny::FileLocation loc;
  granny::LocationStatus status = granny::FileLocationInit(&loc, reader);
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

  if (loc.SectionTable[0].Tag != kModernSectionTag) {
    granny::Animation *anim = granny::AnimationCreate();
    if (anim == nullptr) {
      granny::FileLocationDestroy(&loc);
      granny::FileReaderRelease(reader);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    granny::SectionContext ctx = {0, nullptr, 0, nullptr};
    const bool parsed = granny::OldParseAnimation(loc, anim, ctx);
    granny::FileLocationDestroy(&loc);
    granny::FileReaderRelease(reader);
    granny::SectionContextDestroy(ctx);
    if (!parsed || (anim->Duration == 0.0 && anim->TrackCount == 0 && anim->InterleavedTrackCount == 0)) {
      granny::AnimationRelease(anim);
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
      granny::AnimationRelease(anim);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    node->Object = anim;
    uint32_t cookie = 0;
    if (!granny::GenerateCookie(session->Animations, node, cookie)) {
      std::free(node);
      granny::AnimationRelease(anim);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
  out->ObjectCookie = cookie;
  if (!granny::RegistryInsert(session->Animations, cookie, node)) {
    std::free(node);
    granny::AnimationRelease(anim);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
#ifdef GRANNY_LOG
  granny::LoggerMapFileCookie(file, name);
  granny::LoggerSetFileIsAnimation(file, true);
#endif
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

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

  granny::Animation *anim = granny::AnimationCreate();
  if (anim == nullptr) {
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
    fault = true;
  }
  while (!fault && granny::StreamHasMore(stream)) {
    const uint32_t tag = granny::StreamTag(stream);
    switch (tag) {
    case kChunkStringTable:
      ok = granny::ParseStringTableChunk(ctx, stream);
      break;
    case kChunkModelTable:
      ok = ParseAnimModelTable(anim, stream);
      break;
    case kChunkGroupName:
      ok = ParseAnimGroupName(anim, ctx, stream);
      break;
    case kChunkAnimationData:
      ok = ParseAnimData(anim, stream);
      break;
    default:
      break;
    }
    if (!ok) {
      break;
    }
    granny::StreamAdvance(stream);
  }
  granny::FileLocationDestroy(&loc);
  granny::FileReaderRelease(reader);
  granny::SectionContextDestroy(ctx);
  if (fault) {
    granny::AnimationRelease(anim);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnknownError);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (!ok) {
    granny::AnimationRelease(anim);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyUnableToParseFile);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  granny_handle_node *node =
      static_cast<granny_handle_node *>(std::calloc(1, sizeof(granny_handle_node)));
  if (node == nullptr) {
    granny::AnimationRelease(anim);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  node->Object = anim;

  uint32_t cookie = 0;
  if (!granny::GenerateCookie(session->Animations, node, cookie)) {
    std::free(node);
    granny::AnimationRelease(anim);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->ObjectCookie = cookie;
  if (!granny::RegistryInsert(session->Animations, cookie, node)) {
    std::free(node);
    granny::AnimationRelease(anim);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
#ifdef GRANNY_LOG
  granny::LoggerMapFileCookie(file, name);
  granny::LoggerSetFileIsAnimation(file, true);
#endif
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** @brief Internal implementation of GrannyCloseAnimation.
 *
 *  Removes the animation from the session registry, releases the
 *  animation object, and frees the handle node.
 *
 *  @param handle  Animation handle consisting of file and object cookies.
 *  @return Result code: GrannyOK on success, or GrannyInvalidHandle.
 */
static int GrannyCloseAnimation_Impl(granny_animation handle) {
  granny::ResultContextPush("GrannyCloseAnimation");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyCloseAnimation@8 hi=0x%08X lo=0x%08X", handle.FileCookie, handle.ObjectCookie);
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
  if (!granny::RegistryRemove(session->Animations, handle.ObjectCookie,
                              &entry)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node =
      static_cast<granny_handle_node *>(entry->Value);
  if (node != nullptr) {
    granny::Animation *anim =
        static_cast<granny::Animation *>(node->Object);
    // The engine uses reference counting (RefCountDecrement, 0x0)
    // to keep animation data alive while controls still reference it. Here,
    // explicitly sever the link: walk every control in the file's List2 and
    // nullify any Animation pointer matching the animation about to be freed.
    // ControlAdvanceTime checks `control->Animation == nullptr` and early-outs,
    // ensuring closed animations safely cease evaluation.
    if (anim != nullptr && session->File != nullptr) {
      granny::FileListEntry *sentinel =
          reinterpret_cast<granny::FileListEntry *>(
              &session->File->List2Head);
      for (granny::FileListEntry *fe = session->File->List2Head;
           fe != sentinel; fe = fe->Next) {
        granny::Control *ctrl =
            static_cast<granny::Control *>(fe->Item);
        if (ctrl != nullptr && ctrl->Animation == anim) {
          ctrl->Animation = nullptr;
        }
      }
    }
    granny::AnimationRelease(anim);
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

/** @brief Open an animation from a .grn file.
 *
 *  Loads the named file, parses animation chunks, and returns a handle
 *  for use with the animation and control APIs. Supports both modern
 *  (0xCA5E0100 section tag) and legacy file formats.
 *
 *  @param file  File cookie from a prior GrannyOpenFile call.
 *  @param name  Null-terminated path to the .grn file.
 *  @param out   Receives the animation handle on success.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyOpenAnimation(uint32_t file, const char *name, granny_animation *out) {


  __try {
    return GrannyOpenAnimation_Impl(file, name, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Close an animation handle.
 *
 *  Releases all resources associated with the animation and removes
 *  it from the session's registry.
 *
 *  @param handle  Animation handle consisting of file and object cookies.
 *  @return Result code: GrannyOK (0) on success.
 */
int __stdcall GrannyCloseAnimation(granny_animation handle) {


  __try {
    return GrannyCloseAnimation_Impl(handle);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
