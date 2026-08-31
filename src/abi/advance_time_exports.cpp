/**
 * @file advance_time_exports.cpp
 * @brief File-level time advancement export.
 *
 * Provides GrannyAdvanceTime which advances a file's current playback
 * time by a delta and updates all active controls and sequences.
 */
#include <windows.h>
#include <granny/abi/granny_types.h>

#include "control.h"
#include "file_object.h"
#include "model.h"
#include "registry.h"
#include <cstdio>

#include "result_context.h"
#include "session.h"
#include "transform_math.h"
#include "logger.h"

namespace {

/**
 * @brief Looks up a file handle in the registry and returns its session.
 *
 * @param file_cookie Registry cookie identifying the open file.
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

template <typename Fn>
static void RegistryForEach(granny_registry_node *node, Fn &&fn) {
  if (node == nullptr) return;
  RegistryForEach(node->Left, fn);
  fn(node);
  RegistryForEach(node->Right, fn);
}

} // namespace

extern "C" {

/**
 * @brief Internal implementation of GrannyAdvanceTime.
 *
 * Advances the file's playback time by @p dt, then walks the file's
 * active controls and advances each one using the pre- and post-advance
 * time values.
 *
 * @param file Registry cookie of the open file.
 * @param dt   Time delta to advance (in seconds).
 * @return Result code: 0 on success, 6 for invalid handle.
 */
int GrannyAdvanceTime_Impl(uint32_t file, double dt) {
  granny::ResultContextPush("GrannyAdvanceTime");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAdvanceTime@12 file=0x%08X dt=%f", file, dt);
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
  // _GrannyAdvanceTime@12  narrows granny_real64 to float:
  // Session_AdvanceTime  dt parameter is float, matching specification.
  const double advance = static_cast<float>(dt);
  const double old_time = granny::FileObjectDuration(session->File);
  granny::FileObjectAdvance(session->File, advance);
  const double new_time = granny::FileObjectDuration(session->File);

  granny::FileObject *file_obj = session->File;
  granny::FileListEntry *sentinel =
      reinterpret_cast<granny::FileListEntry *>(&file_obj->List2Head);
  uint32_t controls_advanced = 0;
  for (granny::FileListEntry *entry = file_obj->List2Head; entry != sentinel;
       entry = entry->Next) {
    if (entry->Item != nullptr) {
      granny::ControlAdvanceTime(
          static_cast<granny::Control *>(entry->Item), old_time, new_time);
      controls_advanced++;
    }
  }

  // SequenceWalkUpdate : Recompute bone world matrices for all open sequences.
  // SequenceUpdate  stamps each model so each model is recomputed once per frame.
  granny::ModelBeginUpdateFrame();
  static uint32_t s_sequences_updated;
  s_sequences_updated = 0;
  auto update_sequence_model = [](granny_registry_node *node) {
    if (node == nullptr || node->Value == nullptr) return;
    granny_handle_node *h = static_cast<granny_handle_node *>(node->Value);
    granny::Model *m = static_cast<granny::Model *>(h->Object);
    granny::ModelRecomputeHierarchyForFrame(m);
    s_sequences_updated++;
  };
  RegistryForEach(session->Sequences.Root, update_sequence_model);

  {
    char target[64];
    char ours[96];
    char details[128];
    std::snprintf(target, sizeof(target), "file=0x%08X", file);
    std::snprintf(ours, sizeof(ours), "dt=%.4f t=%.3f", dt, new_time);
    std::snprintf(details, sizeof(details),
                  "controls=%u seqs_recomputed=%u registry_count=%u",
                  controls_advanced, s_sequences_updated, session->Sequences.Count);
  }

  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u controls=%u old_t=%f new_t=%f",
                        _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError,
                        controls_advanced, old_time, new_time);
  #endif
    return _gr_log_rc;
  }
}

/** @name SEH-guarded export wrapper
 *  @{
 *  Converts faults into result codes so the caller survives access
 *  violations on bad pointers.
 */

/**
 * @brief SEH-guarded wrapper for advancing file playback time.
 *
 * @param file Registry cookie of the open file.
 * @param dt   Time delta to advance (in seconds).
 * @return Result code: 0 on success, or GrannyUnknownError on exception.
 */
int __stdcall GrannyAdvanceTime(uint32_t file, double dt) {


  __try {
    return GrannyAdvanceTime_Impl(file, dt);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @} */

} // extern "C"
