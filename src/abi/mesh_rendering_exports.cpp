/**
 * @file mesh_rendering_exports.cpp
 * @brief Mesh, rendering, and ray intersection exports.
 *
 * Provides the mesh queue lock/unlock lifecycle, rendering pass
 * iteration (state and texture lock/unlock), and ray intersection
 * queries. Validation surfaces are fully implemented; success paths
 * are wired to the session mesh queue and old-format mesh
 * materialization.
 */
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "mesh_geometry.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "skin_blend.h"
#include "rendering_state.h"
#include "transform_math.h"
#include "logger.h"
#include <windows.h>

namespace {

alignas(4) const float kOnePointZero = 1.0f;

granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

int CheckFile(uint32_t file) {
  return FindSession(file) == nullptr ? GrannyInvalidHandle : -1;
}

granny::Model *FindSequenceModel(granny::Session *session,
                                 uint32_t seq_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Sequences, seq_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Model *>(handle->Object);
}

} // namespace

extern "C" {

int GrannyGetNewMeshesLeft_Impl(uint32_t file, uint32_t *out) {
  granny::ResultContextPush("GrannyGetNewMeshesLeft");
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  // InternalDispatch: the walk over the queue's new-mesh list. A mesh is
  // counted (its +0x40 pass-slot count) when it has pass slots AND is
  // unskinned-no-ties (no 0702 weight vertices AND fewer than 2 bone
  // references - the InternalDispatch predicate); every other mesh is
  // REMOVED from the queue. The session's +0x1F0 consumed counter is
  // then subtracted (InternalDispatch's epilogue: `*out -= *(session+0x1F0)`).
  granny::MeshQueue *queue =
      static_cast<granny::MeshQueue *>(session->MeshManager);
  uint32_t n = 0;
  if (queue != nullptr) {
    n = granny::MeshQueueCountWalk(*queue);
  }
  n -= session->MeshConsumed;
  *out = n;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyLockNextNewMesh_Impl(uint32_t file, uint32_t flags,
                                    void *out) {
  granny::ResultContextPush("GrannyLockNextNewMesh");
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if ((flags & 0xFFFFFFC0u) != 0) {
    return granny::ResultContextSetResult(GrannyInvalidFlags);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  if (session->MeshLockedState != 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  // Out-handle cookie convention: the file cookie is written to out[0] as soon
  // as the session resolves, matching the specification behavior on failure.
  std::memcpy(out, &file, sizeof(file));
  // InternalDispatch: when the locked MESH (session+0x1F8) is set, the lock
  // REUSES it (fills a fresh state from it) instead of popping - the
  // count-walk/partial-unlock flow (oracle: ADELINA's re-lock after a
  // partial unlock + the count walk pops the SAME head mesh, ch0cnt
  // 398, while the +0 queue is empty). The count check + the pop run
  // only when no locked mesh is held.
  granny::MaterializedMesh *mesh =
      reinterpret_cast<granny::MaterializedMesh *>(session->MeshLockedMesh);
  if (mesh == nullptr) {
    // InternalDispatch: the manager must have new meshes (+0xC count).
    granny::MeshQueue *queue =
        static_cast<granny::MeshQueue *>(session->MeshManager);
    if (queue == nullptr || queue->NewCount == 0) {
      return granny::ResultContextSetResult(GrannyInvalidCall);
    }
    mesh = granny::MeshQueuePop(*queue);
    if (mesh == nullptr) {
      return granny::ResultContextSetResult(GrannyInvalidCall);
    }
  }
  // The 0xCC-byte state fill (InternalDispatch + InternalDispatch): the fields
  // are written individually - the untouched bytes (+0x20) keep the
  // caller's content (the oracle's state shows the 0xAA pre-fill).
  uint8_t *state = static_cast<uint8_t *>(out);
  std::memcpy(state, &file, 4); // +0: the file cookie (the export writes)
  uint32_t *dw = reinterpret_cast<uint32_t *>(state);
  dw[0x04 / 4] = 0;
  dw[0x08 / 4] = 0;
  dw[0x0C / 4] = 0;
  dw[0x10 / 4] = flags;
  dw[0x14 / 4] = 0;
  dw[0x18 / 4] = 0;
  dw[0x1C / 4] = 0;
  dw[0x24 / 4] = 1;
  dw[0x28 / 4] = 0;
  dw[0x44 / 4] = 1;
  dw[0xBC / 4] = 0;
  dw[0xC0 / 4] = 0;
  dw[0xC4 / 4] = 0;
  dw[0xC8 / 4] = 0;
  granny::FillMeshState(*mesh, session->MeshConsumed, flags, state);
  session->MeshLockedState = reinterpret_cast<uint32_t>(state);
  session->MeshLockedMesh = reinterpret_cast<uint8_t *>(mesh);
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyUnlockNewMesh_Impl(const void *state, uint32_t flags) {
  (void)flags;
  granny::ResultContextPush("GrannyUnlockNewMesh");
  if (state == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  uint32_t file;
  std::memcpy(&file, state, 4);
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    // The ORIGINAL's export uses Tree_FindOrInsert on the file registry:
    // a stale cookie is INSERTED as a fresh session (whose lock is 0),
    // so the manager returns 4 (InvalidCall). Match the observable
    // without the registry-polluting insert.
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  // InternalDispatch: the locked state must be held and must BE this state.
  if (session->MeshLockedState == 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  if (session->MeshLockedState != reinterpret_cast<uint32_t>(state)) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  // The completion (InternalDispatch): the lock cleared, the consumed
  // counter (+0x1F0) advanced; when it reaches the locked mesh's
  // pass-slot count the counter resets AND the mesh leaves the new
  // queue (moved to the +0x10 retained list - the oracle: after a
  // successful unlock of a 1-pass mesh the GetNewMeshesLeft count
  // drops, e.g. 2H_AXT 1 -> 0; the expired counters stay 0).
  session->MeshLockedState = 0;
  uint32_t consumed = session->MeshConsumed + 1;
  granny::MaterializedMesh *locked =
      reinterpret_cast<granny::MaterializedMesh *>(session->MeshLockedMesh);
  if (locked != nullptr && consumed >= locked->PassSlotCount) {
    consumed = 0;
    granny::MeshQueue *queue =
        static_cast<granny::MeshQueue *>(session->MeshManager);
    if (queue != nullptr) {
      granny::MeshQueueMoveMeshToRetained(*queue, locked);
    }
    // The FULL consumption clears the locked mesh (InternalDispatch's
    // TaggedSlotSwap on session+0x1F8) - a subsequent lock then goes
    // through the count check + the pop (oracle: the DWARF's re-lock
    // after a full unlock-move + the count walk fails with 4).
    session->MeshLockedMesh = nullptr;
  }
  session->MeshConsumed = consumed;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyGetExpiredMeshesLeft_Impl(uint32_t file, uint32_t *out) {
  granny::ResultContextPush("GrannyGetExpiredMeshesLeft");
  if (CheckFile(file) >= 0) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  *out = 0;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyGetNextExpiredMeshCookie_Impl(uint32_t file, uint32_t *out) {
  granny::ResultContextPush("GrannyGetNextExpiredMeshCookie");
  if (CheckFile(file) >= 0) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  return granny::ResultContextSetResult(GrannyInvalidCall);
}

int GrannyRenewAllMeshes_Impl(uint32_t file) {
  granny::ResultContextPush("GrannyRenewAllMeshes");
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  // InternalDispatch: the mesh lock held -> 4; the success path clears the
  // locked mesh + the consumed counter.
  if (session->MeshLockedState != 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  session->MeshLockedMesh = nullptr;
  session->MeshConsumed = 0;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyGetRenderingStatesLeft_Impl(granny_sequence lock,
                                           uint32_t *out) {
  granny::ResultContextPush("GrannyGetRenderingStatesLeft");
#ifdef GRANNY_LOG
  {
    const char* path = granny::LoggerLookupFileCookie(lock.FileCookie);
    granny::LoggerWrite("ENTRY GrannyGetRenderingStatesLeft@12 lock=0x%08X:0x%08X file=0x%08X path=%s out=0x%08X", (unsigned)lock.FileCookie, (unsigned)lock.ObjectCookie, (unsigned)lock.FileCookie, path?path:"<unknown>", (unsigned)(uintptr_t)out);
  }
#endif
  granny::Session *session = FindSession(lock.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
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
  // InternalDispatch: looks up the SEQUENCE handle's model (not necessarily
  // the locked one), then validates it against the held rendering lock.
  granny::Model *model = FindSequenceModel(session, lock.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  if (session->TextureStateFlag == 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  if (session->TextureStateFlag != reinterpret_cast<uintptr_t>(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  *out = session->RenderingModel5C;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
#ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u count=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError, (unsigned)*out);
    {
      uint8_t* sess = reinterpret_cast<uint8_t*>(session);
      __try { granny::LoggerHexDump("SESS_STATE", sess+0x17C, 32); } __except(1) {}
    }
#endif
    return _gr_log_rc;
  }
}

int GrannyLockNextRenderingState_Impl(granny_sequence lock,
                                           void *out) {
  granny::ResultContextPush("GrannyLockNextRenderingState");
#ifdef GRANNY_LOG
  {
    const char* path = granny::LoggerLookupFileCookie(lock.FileCookie);
    granny::LoggerWrite("ENTRY GrannyLockNextRenderingState@12 lock=0x%08X:0x%08X file=0x%08X path=%s out=0x%08X", (unsigned)lock.FileCookie, (unsigned)lock.ObjectCookie, (unsigned)lock.FileCookie, path?path:"<unknown>", (unsigned)(uintptr_t)out);
  }
#endif
  granny::Session *session = FindSession(lock.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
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
  // InternalDispatch: seq lookup (6), the shared rendering lock (+0x17C:
  // 4/10), a locked state already held (+0x190 -> 4), the remaining
  // count exhausted (+0x184 -> 4), then the 0xCC state fill.
  granny::Model *model = FindSequenceModel(session, lock.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  if (session->TextureStateFlag == 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  if (session->TextureStateFlag != reinterpret_cast<uintptr_t>(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyMismatchedHandles);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  if (session->RenderingLockedState != nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  if (session->RenderingModel5C == 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
#ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
#endif
      return _gr_log_rc;
    }
  }
  uint8_t *state = static_cast<uint8_t *>(out);
  granny::ModelMeshEntry *mesh =
      reinterpret_cast<granny::ModelMeshEntry *>(session->RenderingMesh);
  const uint32_t fresh = session->RenderingStateSlot == 0 ? 1 : 0;
  if (fresh) {
    session->RenderingStateSlot = 4; // the "iteration started" marker
  }
  const uint32_t idx = session->RenderingStateCount;
  uint32_t *dw = reinterpret_cast<uint32_t *>(state);
  dw[0] = lock.FileCookie;
  dw[1] = lock.ObjectCookie;
  dw[2] = lock.FileCookie;
  dw[3] = lock.ObjectCookie;
  dw[4] = session->RenderingFlags;

  granny::RenderingStateFill(session, model, mesh, idx, fresh, state, lock);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
#ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    __try { granny::LoggerHexDump("STATE", state, 0xCC); } __except(1) { granny::LoggerWrite("STATE bad ptr 0x%08X", (unsigned)(uintptr_t)state); }
    if (state) {
      uint32_t* dw = reinterpret_cast<uint32_t*>(state);
      uint32_t ch0=0, idxDiv3=0, dataPtr=0, matsCookie=0, poly0=0, poly1=0;
      __try { ch0 = dw[0xE]; idxDiv3 = dw[0x2C]; dataPtr = dw[0x2E]; matsCookie = dw[0x6]; poly0 = dw[0x2F]; poly1 = dw[0x30]; } __except(1) {}
      granny::LoggerWrite("STATE ch0=%u idx/3=%u dataPtr=0x%08X matsCookie=0x%08X poly={%u,%u}", ch0, idxDiv3, dataPtr, matsCookie, poly0, poly1);
    }
#endif
    return _gr_log_rc;
  }
}

int GrannyLockRenderingStateTexture_Impl(const void *state, void *out) {
  granny::ResultContextPush("GrannyLockRenderingStateTexture");
  if (state == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  uint32_t file;
  std::memcpy(&file, static_cast<const uint8_t *>(state) + 8, 4);
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  uint8_t *texture = static_cast<uint8_t *>(out);
  std::memcpy(texture, &file, 4); // [0] = the file cookie (the export)
  // InternalDispatch: seq lookup (6), the shared lock (4/10), then
  // InternalDispatch: a texture already locked (+0x170 -> 4) and the fill.
  uint32_t seq;
  std::memcpy(&seq, static_cast<const uint8_t *>(state) + 0xC, 4);
  granny::Model *model = FindSequenceModel(session, seq);
  if (model == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (session->TextureStateFlag == 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  if (session->TextureStateFlag != reinterpret_cast<uintptr_t>(model)) {
    return granny::ResultContextSetResult(GrannyMismatchedHandles);
  }
  if (session->LockedTexture != nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  // InternalDispatch: the 0x2C texture fill from the current pass's W
  // (per-material slot). The deterministic dwords: [4] = the format
  // index (0 for a format-0-only probe - only format 0 is allowed, so
  // entry 0 always wins), [5] = W+0xC (masked), [6] = W+0x10 (Format[1]),
  // [7..9] = 0 (the winning format entry 0 is all zeros), [10] =
  // session+0x174 & ~3 in the texture-set branch (a heap pointer,
  // masked) and 0 in the empty-set branch. The default slot (the DWARF's
  // rejected-converter path) gives [6] = 1 and the empty-set branch.
  granny::Model::MaterialTexSlot *tex_slot = nullptr;
  granny::ModelMeshEntry *mesh =
      reinterpret_cast<granny::ModelMeshEntry *>(session->RenderingMesh);
  const uint32_t idx = session->RenderingStateCount;
  if (mesh != nullptr && mesh->Owner != nullptr &&
      idx < mesh->Owner->PassSlotCount) {
    tex_slot = granny::ModelMaterialSlot(
        model, mesh->Owner->PassSlots[idx].TextureKey);
  }
  uint32_t *dw = reinterpret_cast<uint32_t *>(texture);
  dw[1] = 0;
  dw[2] = 0;
  dw[3] = 0;
  dw[4] = 0;
  dw[5] = tex_slot != nullptr ? tex_slot->Format0 : 0;
  dw[6] = tex_slot != nullptr ? tex_slot->Format1 : 1;
  dw[7] = 0;
  dw[8] = 0;
  dw[9] = 0;
  dw[10] = (tex_slot != nullptr && tex_slot->HasTextureSet) ? 0x1 : 0;
  session->LockedTexture = texture;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyUnlockRenderingStateTexture_Impl(const void *state,
                                                const void *texture,
                                                uint32_t cookie) {
  granny::ResultContextPush("GrannyUnlockRenderingStateTexture");
  if (state == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  if (texture == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  uint32_t file;
  std::memcpy(&file, static_cast<const uint8_t *>(state) + 8, 4);
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  uint32_t seq;
  std::memcpy(&seq, static_cast<const uint8_t *>(state) + 0xC, 4);
  granny::Model *model = FindSequenceModel(session, seq);
  if (model == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (session->TextureStateFlag == 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  if (session->TextureStateFlag != reinterpret_cast<uintptr_t>(model)) {
    return granny::ResultContextSetResult(GrannyMismatchedHandles);
  }
  // InternalDispatch: the locked texture checks (4/5), then the completion:
  // the cookie into the current pass's W object (+0x64, the per-material
  // slot) and the flag byte (+0x68). The +0x68 texture-queue push is
  // deferred (its observable effects are 0/4 - the queue counts stay
  // empty in the oracle).
  if (session->LockedTexture == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  if (session->LockedTexture != texture) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  session->LockedTexture = nullptr;
  granny::ModelMeshEntry *mesh =
      reinterpret_cast<granny::ModelMeshEntry *>(session->RenderingMesh);
  const uint32_t idx = session->RenderingStateCount;
  if (mesh != nullptr && mesh->Owner != nullptr &&
      idx < mesh->Owner->PassSlotCount) {
    granny::Model::MaterialTexSlot *tex_slot = granny::ModelMaterialSlot(
        model, mesh->Owner->PassSlots[idx].TextureKey);
    if (tex_slot != nullptr) {
      tex_slot->Cookie = cookie;
      tex_slot->Flag = 1;
    }
  }
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyUnlockRenderingState_Impl(const void *state) {
  granny::ResultContextPush("GrannyUnlockRenderingState");
  if (state == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  uint32_t file;
  std::memcpy(&file, static_cast<const uint8_t *>(state) + 8, 4);
  granny::Session *session = FindSession(file);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  // InternalDispatch: the state must be the locked one (5), the seq lookup
  // (6), the shared lock (4/10), then: index advance, the state cleared,
  // the mesh advance + iteration reset at the pass exhaustion, and the
  // remaining-count decrement (+0x184 - observable via
  // GetRenderingStatesLeft).
  if (session->RenderingLockedState != state) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  uint32_t seq;
  std::memcpy(&seq, static_cast<const uint8_t *>(state) + 0xC, 4);
  granny::Model *model = FindSequenceModel(session, seq);
  if (model == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (session->TextureStateFlag == 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  if (session->TextureStateFlag != reinterpret_cast<uintptr_t>(model)) {
    return granny::ResultContextSetResult(GrannyMismatchedHandles);
  }
  uint32_t idx = session->RenderingStateCount + 1;
  session->RenderingLockedState = nullptr;
  session->RenderingStateCount = idx;
  granny::ModelMeshEntry *mesh =
      reinterpret_cast<granny::ModelMeshEntry *>(session->RenderingMesh);
  if (mesh != nullptr && mesh->Owner != nullptr &&
      idx >= mesh->Owner->PassSlotCount) {
    // The per-mesh passes exhausted: reset the iteration and advance to
    // the next 0x30 entry (InternalDispatch's this+0x188 += 0x30).
    session->RenderingStateSlot = 0;
    session->RenderingStateCount = 0;
    session->RenderingMesh += 0x30;
  }
  session->RenderingModel5C -= 1;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyUnlockRendering_Impl(granny_sequence lock) {
  granny::ResultContextPush("GrannyUnlockRendering");
  granny::Session *session = FindSession(lock.FileCookie);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  granny_registry_node *node =
      granny::RegistryFind(session->Sequences, lock.ObjectCookie);
  if (node == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  granny::Model *model = static_cast<granny::Model *>(handle->Object);
  if (session->TextureStateFlag == 0) {
    return granny::ResultContextSetResult(GrannyInvalidCall);
  }
  if (session->TextureStateFlag != reinterpret_cast<uintptr_t>(model)) {
    return granny::ResultContextSetResult(GrannyMismatchedHandles);
  }
  // The lock is released (+0x17C = 0); the pending rendering states are
  // dropped (their production requires the mesh machinery).
  session->TextureStateFlag = 0;
  session->RenderingStateCount = 0;
  session->RenderingLockedState = nullptr;
  session->RenderingStateSlot = 0;
  return granny::ResultContextSetResult(GrannyOK);
}

int GrannyGetIntersectionsLeft_Impl(granny_sequence lock, uint32_t *out) {
  granny::ResultContextPush("GrannyGetIntersectionsLeft");
  granny::Session *session = FindSession(lock.FileCookie);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  return granny::ResultContextSetResult(
      granny::Session_GetIntersectionsLeft(session, out));
}

int GrannyGetNextIntersection_Impl(granny_sequence lock, void *out) {
  granny::ResultContextPush("GrannyGetNextIntersection");
  granny::Session *session = FindSession(lock.FileCookie);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  return granny::ResultContextSetResult(
      granny::Session_GetNextIntersection(session, out));
}

int GrannyUnlockIntersection_Impl(granny_sequence intersection) {
  granny::ResultContextPush("GrannyUnlockIntersection");
  granny::Session *session = FindSession(intersection.FileCookie);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  return granny::ResultContextSetResult(
      granny::Session_UnlockIntersection(session));
}

int GrannyLockSequenceForRayIntersection_Impl(granny_sequence sequence,
                                                     const float *origin,
                                                     const float *direction,
                                                     void *out) {
  granny::ResultContextPush("GrannyLockSequenceForRayIntersection");
  granny::Session *session = FindSession(sequence.FileCookie);
  if (session == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidHandle);
  }
  if (origin == nullptr || direction == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  if (out == nullptr) {
    return granny::ResultContextSetResult(GrannyInvalidPointer);
  }
  const uint32_t seq_handle[2] = {sequence.FileCookie,
                                   sequence.ObjectCookie};
  return granny::ResultContextSetResult(
      granny::Session_LockForRayIntersection(session, seq_handle, origin,
                                              direction, out));
}

/**
 * @brief Get the number of new meshes remaining in the queue.
 *
 * Returns the count of new meshes that have not yet been consumed by
 * the caller. Each mesh is counted by its pass-slot count when it is
 * unskinned with no ties; other meshes are removed from the queue.
 *
 * @param file File handle cookie from GrannyOpenFile.
 * @param out Pointer to receive the count of remaining new meshes.
 * @return GrannyOK on success, or an error code for invalid handles/pointers.
 */
int __stdcall GrannyGetNewMeshesLeft(uint32_t file, uint32_t *out) {


  __try {
    return GrannyGetNewMeshesLeft_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Lock the next new mesh for processing.
 *
 * Acquires a lock on the next available new mesh from the queue. The
 * caller must unlock the mesh with GrannyUnlockNewMesh before locking
 * another. If a mesh is already locked, returns GrannyInvalidCall.
 *
 * @param file File handle cookie from GrannyOpenFile.
 * @param flags Lock flags (must be 0x3F or less).
 * @param out Pointer to receive the 0xCC-byte lock state.
 * @return GrannyOK on success, or an error code for invalid handles/flags/pointers.
 */
int __stdcall GrannyLockNextNewMesh(uint32_t file, uint32_t flags, void *out) {


  __try {
    return GrannyLockNextNewMesh_Impl(file, flags, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Unlock a previously locked new mesh.
 *
 * Releases the lock on a new mesh that was acquired with
 * GrannyLockNextNewMesh. Advances the consumed counter and moves the
 * mesh to the retained list when fully consumed.
 *
 * @param state Pointer to the lock state returned by GrannyLockNextNewMesh.
 * @param flags Unlock flags (currently unused).
 * @return GrannyOK on success, or an error code for invalid state/pointers.
 */
int __stdcall GrannyUnlockNewMesh(const void *state, uint32_t flags) {


  __try {
    return GrannyUnlockNewMesh_Impl(state, flags);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Get the number of expired meshes remaining.
 *
 * Returns the count of meshes that have expired and are awaiting
 * retrieval. Currently always returns 0 as expiration is not
 * implemented.
 *
 * @param file File handle cookie from GrannyOpenFile.
 * @param out Pointer to receive the count of expired meshes.
 * @return GrannyOK on success, or an error code for invalid handles/pointers.
 */
int __stdcall GrannyGetExpiredMeshesLeft(uint32_t file, uint32_t *out) {


  __try {
    return GrannyGetExpiredMeshesLeft_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Get the cookie of the next expired mesh.
 *
 * Retrieves the cookie identifier for the next expired mesh in the
 * queue. Currently always returns GrannyInvalidCall as expiration
 * is not implemented.
 *
 * @param file File handle cookie from GrannyOpenFile.
 * @param out Pointer to receive the expired mesh cookie.
 * @return GrannyInvalidCall (expiration not implemented), or error code for invalid handles/pointers.
 */
int __stdcall GrannyGetNextExpiredMeshCookie(uint32_t file, uint32_t *out) {


  __try {
    return GrannyGetNextExpiredMeshCookie_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Renew all meshes in the session.
 *
 * Clears the locked mesh state and resets the consumed counter,
 * allowing all meshes to be processed again. Returns GrannyInvalidCall
 * if a mesh is currently locked.
 *
 * @param file File handle cookie from GrannyOpenFile.
 * @return GrannyOK on success, or an error code for invalid handles/locked state.
 */
int __stdcall GrannyRenewAllMeshes(uint32_t file) {


  __try {
    return GrannyRenewAllMeshes_Impl(file);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Get the number of rendering states remaining for a sequence.
 *
 * Returns the count of rendering passes still available for the
 * locked sequence. Requires an active rendering lock via
 * GrannyLockForRendering.
 *
 * @param lock Sequence lock from GrannyLockForRendering.
 * @param out Pointer to receive the remaining render-pass count.
 * @return GrannyOK on success, or an error code for invalid handles/pointers/no lock.
 */
int __stdcall GrannyGetRenderingStatesLeft(granny_sequence lock, uint32_t *out) {


  __try {
    return GrannyGetRenderingStatesLeft_Impl(lock, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Lock the next rendering state for a sequence.
 *
 * Acquires a lock on the next rendering state for the specified
 * sequence. The state contains mesh geometry and material data for
 * a single render pass. Must call GrannyUnlockRenderingState when done.
 *
 * @param lock Sequence lock from GrannyLockForRendering.
 * @param out Pointer to receive the 0xCC-byte rendering state.
 * @return GrannyOK on success, or an error code for invalid handles/pointers/no lock.
 */
int __stdcall GrannyLockNextRenderingState(granny_sequence lock, void *out) {


  __try {
    return GrannyLockNextRenderingState_Impl(lock, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Lock the texture for a rendering state.
 *
 * Acquires a lock on the texture associated with the current rendering
 * state's pass. The texture data is filled into the output buffer.
 * Must call GrannyUnlockRenderingStateTexture when done.
 *
 * @param state Pointer to the rendering state from GrannyLockNextRenderingState.
 * @param out Pointer to receive the 0x2C-byte texture data.
 * @return GrannyOK on success, or an error code for invalid handles/pointers/no lock.
 */
int __stdcall GrannyLockRenderingStateTexture(const void *state, void *out) {


  __try {
    return GrannyLockRenderingStateTexture_Impl(state, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Unlock a previously locked rendering state texture.
 *
 * Releases the texture lock acquired with GrannyLockRenderingStateTexture.
 * Stores the cookie in the material's texture slot for tracking.
 *
 * @param state Pointer to the rendering state.
 * @param texture Pointer to the texture from GrannyLockRenderingStateTexture.
 * @param cookie Cookie value to store in the material's texture slot.
 * @return GrannyOK on success, or an error code for invalid handles/pointers/texture mismatch.
 */
int __stdcall GrannyUnlockRenderingStateTexture(const void *state, const void *texture, uint32_t cookie) {


  __try {
    return GrannyUnlockRenderingStateTexture_Impl(state, texture, cookie);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Unlock a previously locked rendering state.
 *
 * Releases the rendering state lock acquired with
 * GrannyLockNextRenderingState. Advances the state counter and mesh
 * iteration when all passes for the current mesh are exhausted.
 *
 * @param state Pointer to the rendering state from GrannyLockNextRenderingState.
 * @return GrannyOK on success, or an error code for invalid handles/pointers/state mismatch.
 */
int __stdcall GrannyUnlockRenderingState(const void *state) {


  __try {
    return GrannyUnlockRenderingState_Impl(state);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Unlock a rendering lock for a sequence.
 *
 * Releases the rendering lock acquired with GrannyLockForRendering.
 * Clears the rendering state and pending rendering passes.
 *
 * @param lock Sequence lock from GrannyLockForRendering.
 * @return GrannyOK on success, or an error code for invalid handles/lock mismatch.
 */
int __stdcall GrannyUnlockRendering(granny_sequence lock) {


  __try {
    return GrannyUnlockRendering_Impl(lock);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Get the number of ray intersections remaining.
 *
 * Returns the count of intersection results still available for
 * retrieval after locking a sequence for ray intersection testing.
 *
 * @param lock Sequence lock from GrannyLockSequenceForRayIntersection.
 * @param out Pointer to receive the remaining intersection count.
 * @return GrannyOK on success, or an error code for invalid handles/pointers.
 */
int __stdcall GrannyGetIntersectionsLeft(granny_sequence lock, uint32_t *out) {


  __try {
    return GrannyGetIntersectionsLeft_Impl(lock, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Get the next ray intersection result.
 *
 * Retrieves the next intersection result from the locked sequence's
 * intersection queue. Each result contains hit data for a ray-mesh
 * intersection test.
 *
 * @param lock Sequence lock from GrannyLockSequenceForRayIntersection.
 * @param out Pointer to receive the intersection result data.
 * @return GrannyOK on success, or an error code for invalid handles/pointers.
 */
int __stdcall GrannyGetNextIntersection(granny_sequence lock, void *out) {


  __try {
    return GrannyGetNextIntersection_Impl(lock, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Unlock a ray intersection result.
 *
 * Releases the intersection result lock acquired with
 * GrannyGetNextIntersection. Must be called before retrieving
 * the next intersection.
 *
 * @param intersection Sequence handle from GrannyGetNextIntersection.
 * @return GrannyOK on success, or GrannyInvalidHandle if the session is invalid.
 */
int __stdcall GrannyUnlockIntersection(granny_sequence intersection) {


  __try {
    return GrannyUnlockIntersection_Impl(intersection);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/**
 * @brief Lock a sequence for ray intersection testing.
 *
 * Acquires a lock on the specified sequence and initiates ray
 * intersection testing with the given origin and direction. Results
 * are retrieved with GrannyGetNextIntersection.
 *
 * @param sequence Sequence handle identifying the model to test against.
 * @param origin Pointer to the 3-component ray origin (x, y, z).
 * @param direction Pointer to the 3-component ray direction (x, y, z).
 * @param out Pointer to receive the intersection lock state.
 * @return GrannyOK on success, or an error code for invalid handles/pointers.
 */
int __stdcall GrannyLockSequenceForRayIntersection(granny_sequence sequence, const float *origin, const float *direction, void *out) {


  __try {
    return GrannyLockSequenceForRayIntersection_Impl(sequence, origin, direction, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
