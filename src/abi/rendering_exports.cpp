/** @file rendering_exports.cpp
 *  @brief Rendering lock export for sequence rendering.
 *
 *  Provides LockSequenceForRendering to acquire exclusive rendering
 *  access to a sequence's model and mesh data.
 */

#include <windows.h>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "control.h"
#include "file_object.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/** @brief Look up a session by its file cookie.
 *  @param file_cookie File registry cookie.
 *  @return Pointer to the session, or nullptr if not found.
 */
granny::Session *FindSession(uint32_t file_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(granny::FileRegistry(), file_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  return static_cast<granny::Session *>(node->Value);
}

/** @brief Look up a sequence model by its cookie within a session.
 *  @param session Session that owns the sequence.
 *  @param seq_cookie Sequence registry cookie.
 *  @return Pointer to the Model, or nullptr if not found.
 */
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

/** @brief Acquire the rendering lock for a sequence.
 *
 *  Locks the sequence's model for rendering, storing the model pointer,
 *  flags, mesh data, and rendering state in the session. The lock must
 *  be released before locking another sequence.
 *
 *  @param sequence Sequence handle (file cookie + object cookie).
 *  @param flags Rendering flags (bits 0-5 valid, bits 6-31 must be zero).
 *  @param[out] out Pointer to receive the locked sequence handle.
 *  @return GrannyOK on success, or an error code (GrannyInvalidHandle,
 *          GrannyInvalidFlags, GrannyInvalidPointer, GrannyInvalidCall).
 */
int GrannyLockSequenceForRendering_Impl(granny_sequence sequence,
                                             uint32_t flags,
                                             granny_sequence *out) {
  granny::ResultContextPush("GrannyLockSequenceForRendering");
  #ifdef GRANNY_LOG
    {
      const char* path = granny::LoggerLookupFileCookie(sequence.FileCookie);
      granny::LoggerWrite("ENTRY GrannyLockSequenceForRendering@16 seq=0x%08X:0x%08X file=0x%08X path=%s flags=0x%02X out=0x%08X", (unsigned)sequence.FileCookie, (unsigned)sequence.ObjectCookie, (unsigned)sequence.FileCookie, path ? path : "<unknown>", (unsigned)flags, (unsigned)(uintptr_t)out);
    }
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(sequence.FileCookie);
  if (session == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if ((flags & 0xFFFFFFC0u) != 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidFlags);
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
  granny::Model *model = FindSequenceModel(session, sequence.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (session->TextureStateFlag != 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  session->TextureStateFlag = reinterpret_cast<uintptr_t>(model);
  session->RenderingFlags = flags;
  // No hierarchy recompute here: LockRenderingAcquire  only
  // stashes the model, flags, mesh vector and resets the pass index. Bone
  // world transforms are rebuilt by SequenceUpdate during AdvanceTime.
  session->RenderingModel5C =
      *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(model) + 0x5C);
  session->RenderingMesh = model->Meshes;
  session->RenderingStateCount = 0;
  session->RenderingLockedState = nullptr;
  session->RenderingStateSlot = 0;
  *out = sequence;

  // Skeleton-placement telemetry. Engine renders the scratch vertices with an
  // identity world matrix, so a mesh only appears where it belongs if the
  // sequence's placement has already reached the bone WORLD transforms
  // (slot +0xEC). Sample the whole chain here, where the model is in hand.
  {
    const float *placement =
        reinterpret_cast<const float *>(reinterpret_cast<const uint8_t *>(model) + 0x1C);
    float root_local[3] = {0.0f, 0.0f, 0.0f};
    float root_world[3] = {0.0f, 0.0f, 0.0f};
    if (model->Slots != nullptr && model->RootSlotIndex < model->SlotCount) {
      const uint8_t *root = model->Slots +
                            static_cast<size_t>(model->RootSlotIndex) * 300;
      // The two transforms use DIFFERENT layouts, per TransformRebuild:
      //   +0xAC (local SRT)  = position[3], quaternion[4], scaleShear[9]
      //   +0xEC (world)      = quaternion[4], translation[3], matrix3x3[9]
      // so the translation sits at +0xAC[0] but at +0xEC[4].
      std::memcpy(root_local, root + 0xAC, sizeof(root_local));
      std::memcpy(root_world, root + 0xEC + 4 * sizeof(float), sizeof(root_world));
    }
    // Report the skeleton provider model root translation for worn equipment tracking.
    const granny::Model *provider = model;
    const bool worn = (model->WearNext != nullptr &&
        model->WearNext != reinterpret_cast<const uint8_t *>(&model->WearNext));
    if (worn) provider = reinterpret_cast<const granny::Model *>(model->WearNext);
    float provider_root[3] = {0.0f, 0.0f, 0.0f};
    if (provider->Slots != nullptr && provider->RootSlotIndex < provider->SlotCount) {
      const uint8_t *proot = provider->Slots +
                             static_cast<size_t>(provider->RootSlotIndex) * 300;
      std::memcpy(provider_root, proot + 0xEC + 4 * sizeof(float), sizeof(provider_root));
    }
    const char *mname = (model->FileName && model->FileName->Data)
                            ? model->FileName->Data
                            : ((model->Name && model->Name->Data) ? model->Name->Data : "<model>");
    // Controls are owned by the file object, not the model, so count the ones
    // bound to this model: a sequence with zero controls never runs
    // ControlAdvanceTime and so never re-composes model+0x1C into the root.
    uint32_t control_count = 0;
    if (session->File != nullptr) {
      granny::FileObject *fobj = session->File;
      granny::FileListEntry *sentinel =
          reinterpret_cast<granny::FileListEntry *>(&fobj->List2Head);
      for (granny::FileListEntry *e = fobj->List2Head; e != sentinel && e != nullptr;
           e = e->Next) {
        const granny::Control *c = static_cast<const granny::Control *>(e->Item);
        if (c != nullptr && c->Arg6C == static_cast<const void *>(model)) ++control_count;
      }
    }
    const char *pname = worn
        ? ((provider->FileName && provider->FileName->Data) ? provider->FileName->Data : "<worn-parent>")
        : "self";
  }
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    {
      uint32_t meshCount = model->MeshCount;
      const char* path = granny::LoggerLookupFileCookie(sequence.FileCookie);
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u lockOut=0x%08X:0x%08X file=0x%08X path=%s flags=0x%02X meshes=%u meshPtr=0x%08X stateCount=%u model5C=0x%08X", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError, (unsigned)sequence.FileCookie, (unsigned)sequence.ObjectCookie, (unsigned)sequence.FileCookie, path ? path : "<unknown>", (unsigned)flags, (unsigned)meshCount, (unsigned)(uintptr_t)model->Meshes, (unsigned)session->RenderingStateCount, (unsigned)session->RenderingModel5C);
      __try { granny::LoggerHexDump("MODEL_HDR", model, 0xAC); } __except(1) { granny::LoggerWrite("MODEL_HDR bad"); }
      {
        uint8_t* sess = reinterpret_cast<uint8_t*>(session);
        uint32_t sessVals[8]={0};
        __try { sessVals[0]=*reinterpret_cast<uint32_t*>(sess+0x17C); sessVals[1]=*reinterpret_cast<uint32_t*>(sess+0x180); sessVals[2]=*reinterpret_cast<uint32_t*>(sess+0x184); sessVals[3]=*reinterpret_cast<uint32_t*>(sess+0x188); sessVals[4]=*reinterpret_cast<uint32_t*>(sess+0x18C); sessVals[5]=*reinterpret_cast<uint32_t*>(sess+0x190); sessVals[6]=*reinterpret_cast<uint32_t*>(sess+0x194); sessVals[7]=*reinterpret_cast<uint32_t*>(sess+0x198); } __except(1) {}
        granny::LoggerWrite("SESS lock ModelPtr=0x%08X Flags=0x%08X Model5C=0x%08X MeshVec=0x%08X StateCount=%u LockedState=0x%08X StateSlot=0x%08X SlotPtr=0x%08X", sessVals[0],sessVals[1],sessVals[2],sessVals[3],sessVals[4],sessVals[5],sessVals[6],sessVals[7]);
        __try { granny::LoggerHexDump("SESS_HDR", sess+0x17C, 32); } __except(1) {}
      }
      if (model->Meshes != nullptr && meshCount > 0) {
        for (uint32_t mi=0; mi<meshCount && mi<4; ++mi) {
          uint8_t* m = reinterpret_cast<uint8_t*>(model->Meshes) + mi*0x30;
          char tag[16]; snprintf(tag,sizeof(tag),"MESH%u",mi);
          __try { granny::LoggerHexDump(tag, m, 0x30); } __except(1) { granny::LoggerWrite("%s bad",tag); }
          uint32_t ch0=0,ch1=0,ch2=0; uint32_t p0=0,p1=0,p2=0;
          __try { ch0 = *reinterpret_cast<uint32_t*>(m + 0x18); p0 = *reinterpret_cast<uint32_t*>(m + 0x1C); } __except(1) {}
          __try { ch1 = *reinterpret_cast<uint32_t*>(m + 0x20); p1 = *reinterpret_cast<uint32_t*>(m + 0x24); } __except(1) {}
          __try { ch2 = *reinterpret_cast<uint32_t*>(m + 0x28); p2 = *reinterpret_cast<uint32_t*>(m + 0x2C); } __except(1) {}
          granny::LoggerWrite("%s ch0=%u ch1=%u ch2=%u p0=0x%08X p1=0x%08X p2=0x%08X", tag,ch0,ch1,ch2,p0,p1,p2);
          if (p0) { __try { granny::LoggerHexDump("VTX0", reinterpret_cast<void*>(p0), 64); } __except(1) { granny::LoggerWrite("VTX0 bad ptr 0x%08X", p0); } }
          if (p1) { __try { granny::LoggerHexDump("VTX1", reinterpret_cast<void*>(p1), 64); } __except(1) { granny::LoggerWrite("VTX1 bad ptr 0x%08X", p1); } }
          if (p2) { __try { granny::LoggerHexDump("VTX2", reinterpret_cast<void*>(p2), 64); } __except(1) { granny::LoggerWrite("VTX2 bad ptr 0x%08X", p2); } }
          uint32_t idxCnt=0, idxPtr=0;
          __try { idxCnt = *reinterpret_cast<uint32_t*>(m + 0x30); idxPtr = *reinterpret_cast<uint32_t*>(m + 0x34); } __except(1) {}
          __try {
            uint8_t* meshVec = reinterpret_cast<uint8_t*>(model->Meshes);
            uint32_t* idxArr = *reinterpret_cast<uint32_t**>(m + 0x28);
            (void)idxArr;
          } __except(1) {}
          if (idxPtr && idxCnt && idxCnt < 10000) { __try { granny::LoggerHexDump("IDX", reinterpret_cast<void*>(idxPtr), idxCnt*2>64?64:idxCnt*2); } __except(1) { granny::LoggerWrite("IDX bad ptr 0x%08X cnt %u", idxPtr, idxCnt); } }
        }
      } else {
        granny::LoggerWrite("MESH0 null or meshes==0");
      }
    }
  #endif
    return _gr_log_rc;
  }
}

/** @brief SEH-guarded wrapper: each exported symbol catches structured
 *  exceptions and returns GrannyUnknownError instead of faulting.
 */

/** @brief Lock a sequence for rendering (acquire rendering lock).
 *  @param sequence Sequence handle (file cookie + object cookie).
 *  @param flags Rendering flags (bits 0-5 valid, bits 6-31 must be zero).
 *  @param[out] out Pointer to receive the locked sequence handle.
 *  @return GrannyOK on success, or an error code.
 */
int __stdcall GrannyLockSequenceForRendering(granny_sequence sequence, uint32_t flags, granny_sequence *out) {


  __try {
    return GrannyLockSequenceForRendering_Impl(sequence, flags, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
