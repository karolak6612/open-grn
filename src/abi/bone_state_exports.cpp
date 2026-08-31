/** @file
 * @brief Bone state query exports.
 *
 * Provides exported functions for retrieving the transform state of a
 * single bone or an accumulated bone tree from a sequence model.
 */
#include <windows.h>
#include <cmath>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "transform_math.h"
#include "logger.h"

namespace {

/** @brief Look up a session by its file cookie.
 *  @param file_cookie The file registry key.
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

/** @brief Look up a sequence model by its object cookie.
 *  @param session  Active session owning the sequence.
 *  @param seq_cookie Sequence registry key.
 *  @return Pointer to the model, or nullptr if not found.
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

/** @brief Populate a bone state buffer from a model slot.
 *
 * Shared implementation for both single-bone and tree-variant queries.
 * Fills header fields, string data pointers, parent index, local and
 * world transforms, and optionally radius / bounding-box / inverse-box
 * fields selected by the flags bitmask.
 *
 * @param session   Active session (for transform context).
 * @param state     Destination 0xDC-byte state buffer.
 * @param sequence  Sequence handle providing file/object cookies.
 * @param bone_index  Index of the bone to query.
 * @param flags     Bitmask selecting which state fields to fill.
 * @param model     Model owning the bone slot.
 * @param tree      If true, accumulate over the parent chain.
 * @return GrannyOK on success.
 */
int FillBoneState(granny::Session *session, uint8_t *state,
                  granny_sequence sequence, uint32_t bone_index,
                  uint32_t flags, const granny::Model *model, bool tree) {
  uint8_t *slot = model->Slots + static_cast<size_t>(bone_index) * 300;

  uint32_t file = sequence.FileCookie;
  uint32_t cookie = sequence.ObjectCookie;
  std::memcpy(state + 0x00, &file, 4);
  std::memcpy(state + 0x04, &cookie, 4);
  std::memcpy(state + 0x08, &bone_index, 4);
  std::memcpy(state + 0x0C, &flags, 4);
  // Slot string data pointers (+0x10..0x18; InternalDispatch reads *(*(slot)+8)).
  // The tree query fills only the first slot string.
  int strings = tree ? 1 : 3;
  for (int i = 0; i < strings; ++i) {
    granny::GrannyString *str = *reinterpret_cast<granny::GrannyString **>(
        slot + i * 4);
    const char *data = (str != nullptr) ? str->Data : nullptr;
    std::memcpy(state + 0x10 + i * 4, &data, 4);
  }
  // The parent index (the engine computes it from the slot's parent
  // pointer; the +0x24 field is equivalent, clamped to 0).
  uint32_t parent = 0;
  std::memcpy(&parent, slot + 0x24, 4);
  if (parent >= granny::ModelBoneCount(model)) {
    parent = 0;
  }
  std::memcpy(state + 0x1C, &parent, 4);

  float local[16];
  std::memcpy(local, slot + 0xAC, sizeof(local));
  float world[16];
  std::memcpy(world, slot + 0xEC, sizeof(world));
  granny::TransformStateBuild(session, state, local, world);

  // Flags 0x20 and 0x40 summarise the WHOLE SUBTREE rooted at the queried
  // bone, not just that bone - Session_GetBoneTreeState  walks it
  // depth-first through the slot's +0x1C first-child / +0x20 next-sibling /
  // +0x24 parent index links (0 = none) and accumulates as it goes. Reporting
  // only the queried bone yields a zero radius and a degenerate box, and a
  // consumer that culls on those drops the entire model.
  if ((flags & (0x20u | 0x40u)) != 0) {
    const float *root_pos = reinterpret_cast<const float *>(slot + 0xFC);
    float radius = 0.0f;
    float box[6];
    std::memcpy(box, granny::kBoxInitMin, 12);
    std::memcpy(box + 3, granny::kBoxInitMax, 12);

    const uint32_t bone_total = granny::ModelBoneCount(model);
    const uint8_t *cur = slot;
    uint32_t guard = 0;
    for (;;) {
      if ((flags & 0x20u) != 0) {
        // r = max|e * rowSum(worldMat3x3)| + |bonePos - rootPos|
        float e;
        std::memcpy(&e, cur + 0x0C, 4);
        float acc[3];
        for (int row = 0; row < 3; ++row) {
          const float *m = reinterpret_cast<const float *>(cur + 0x108 + row * 12);
          acc[row] = e * m[0] + e * m[1] + e * m[2];
        }
        float m = std::fabs(acc[0]);
        if (m < std::fabs(acc[1])) m = std::fabs(acc[1]);
        if (m < std::fabs(acc[2])) m = std::fabs(acc[2]);
        const float *p = reinterpret_cast<const float *>(cur + 0xFC);
        const float dx = p[0] - root_pos[0];
        const float dy = p[1] - root_pos[1];
        const float dz = p[2] - root_pos[2];
        const float r = m + std::sqrt(dx * dx + dy * dy + dz * dz);
        if (radius < r) radius = r;
      }
      if ((flags & 0x40u) != 0) {
        // The per-axis extent is the slot's +0x10 block (piVar7 + 4 as an
        // int*), NOT +0x04 - reading +0x04 picks up the bind quaternion and
        // produces a box a couple of units wide around the origin.
        granny::BoxAccumulate(box, box + 3,
                              reinterpret_cast<const float *>(cur + 0xFC),
                              reinterpret_cast<const float *>(cur + 0x108),
                              reinterpret_cast<const float *>(cur + 0x10));
      }

      // Depth-first step: descend to the first child, else advance to the
      // next sibling, else climb until a parent has one. Finishing back at
      // the start slot ends the walk.
      uint32_t next = 0;
      std::memcpy(&next, cur + 0x1C, 4);
      if (next == 0) {
        for (;;) {
          if (cur == slot) { next = 0; break; }
          uint32_t sib = 0;
          std::memcpy(&sib, cur + 0x20, 4);
          if (sib != 0) { next = sib; break; }
          uint32_t par = 0;
          std::memcpy(&par, cur + 0x24, 4);
          if (par >= bone_total) { next = 0; break; }
          cur = model->Slots + static_cast<size_t>(par) * 300;
        }
      }
      if (next == 0 || next >= bone_total) break;
      cur = model->Slots + static_cast<size_t>(next) * 300;
      if (cur == slot) break;
      if (++guard > bone_total + 1) break;  // malformed links: never spin
    }

    if ((flags & 0x20u) != 0) {
      std::memcpy(state + 0xA8, &radius, 4);
    }
    if ((flags & 0x40u) != 0) {
      std::memcpy(state + 0xAC, box, 12);
      std::memcpy(state + 0xB8, box + 3, 12);
    }
  }
  if ((flags & 0x80) != 0) {
    // The engine copies the slot's raw +0x10 block (the default
    // bounding-box maximum) and the state's own +0x20 block.
    std::memcpy(state + 0xD0, slot + 0x10, 12);
    std::memcpy(state + 0xC4, state + 0x20, 12);
  }
   { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    if (_gr_log_rc == 0 && state != nullptr) {
      granny::LoggerDumpBoneState(tree ? "BONE_TREE" : "BONE", state, 0xDC);
    }
  #endif
    return _gr_log_rc;
  }
}

} // namespace

extern "C" {

/** @brief Internal implementation of GrannyGetBoneState.
 *
 *  @param sequence  Sequence handle (file cookie + object cookie).
 *  @param bone_index  Index of the bone to query.
 *  @param flags     Bitmask of state fields to populate.
 *  @param out       Destination buffer (0xDC bytes).
 *  @return Result code.
 */
static int GrannyGetBoneState_Impl(granny_sequence sequence,
                                 uint32_t bone_index, uint32_t flags,
                                 void *out) {
  granny::ResultContextPush("GrannyGetBoneState");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetBoneState@20");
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
  if ((flags & 0xFFFFFE00u) != 0) {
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
  if (bone_index >= granny::ModelBoneCount(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  return FillBoneState(session, static_cast<uint8_t *>(out), sequence,
                       bone_index, flags, model, false);
}

/** @brief Internal implementation of GrannyGetBoneTreeState.
 *
 *  @param sequence  Sequence handle (file cookie + object cookie).
 *  @param bone_index  Index of the bone to query.
 *  @param flags     Bitmask of state fields to populate.
 *  @param out       Destination buffer (0xDC bytes).
 *  @return Result code.
 */
static int GrannyGetBoneTreeState_Impl(granny_sequence sequence,
                                     uint32_t bone_index, uint32_t flags,
                                     void *out) {
  granny::ResultContextPush("GrannyGetBoneTreeState");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetBoneTreeState@20");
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
  if ((flags & 0xFFFFFE00u) != 0) {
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
  if (bone_index >= granny::ModelBoneCount(model)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  return FillBoneState(session, static_cast<uint8_t *>(out), sequence,
                       bone_index, flags, model, true);
}

// SEH exception handling: The specification installs an MSVC __try/__except
// frame in each exported function to convert memory faults into GrannyUnknownError (1)
// rather than terminating the host process on invalid input pointers.
//
// Each body is compiled as a plain <Name>_Impl and the exported symbol is a
// thin guarded wrapper without C++ unwinding frames.

/** @brief Retrieves the bone transform state for a given bone in a sequence.
 *
 * @param sequence The sequence handle (file cookie + object cookie).
 * @param bone_index Index of the bone to query.
 * @param flags Bitmask specifying which state fields to populate.
 * @param out Pointer to the 220-byte state buffer to fill.
 * @return GrannyOK on success, or an error code for invalid handles,
 *         out-of-range bones, or invalid flags.
 */
int __stdcall GrannyGetBoneState(granny_sequence sequence, uint32_t bone_index, uint32_t flags, void *out) {


  __try {
    return GrannyGetBoneState_Impl(sequence, bone_index, flags, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/** @brief Retrieves the accumulated bone tree state for a given bone.
 *
 * The tree variant accumulates the transform state over the bone's
 * parent chain rather than returning only the local state.
 *
 * @param sequence The sequence handle (file cookie + object cookie).
 * @param bone_index Index of the bone to query.
 * @param flags Bitmask specifying which state fields to populate.
 * @param out Pointer to the 220-byte state buffer to fill.
 * @return GrannyOK on success, or an error code for invalid handles,
 *         out-of-range bones, or invalid flags.
 */
int __stdcall GrannyGetBoneTreeState(granny_sequence sequence, uint32_t bone_index, uint32_t flags, void *out) {


  __try {
    return GrannyGetBoneTreeState_Impl(sequence, bone_index, flags, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
