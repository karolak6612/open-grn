/**
 * @file sequence_exports.cpp
 * @brief Sequence lifecycle and bone-query export implementations.
 *
 * Provides the ABI entry points for opening, closing, and querying
 * sequence handles, including bone count and bone-index-by-name lookups.
 */

#include <windows.h>
#include <cstdlib>

#include <granny/abi/granny_types.h>

#include "control.h"
#include "cookie.h"
#include "file_object.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"

namespace {

/** Look up an active session by its file registry cookie.
 *  @param file_cookie  Registry cookie for the open file.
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

/** Look up a model by its object cookie within a session.
 *  @param session       Active session owning the model tree.
 *  @param model_cookie  Object cookie of the model.
 *  @return Pointer to the model, or nullptr if not found.
 */
granny::Model *FindModel(granny::Session *session, uint32_t model_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Models, model_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Model *>(handle->Object);
}

/** Look up a sequence model by its object cookie within a session.
 *  @param session         Active session owning the sequence tree.
 *  @param sequence_cookie  Object cookie of the sequence.
 *  @return Pointer to the model, or nullptr if not found.
 */
granny::Model *FindSequenceModel(granny::Session *session,
                                 uint32_t sequence_cookie) {
  granny_registry_node *node =
      granny::RegistryFind(session->Sequences, sequence_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  return static_cast<granny::Model *>(handle->Object);
}

/** Register a sequence model in the session's sequence tree.
 *  @param session  Active session owning the file.
 *  @param file     File cookie (unused, kept for API consistency).
 *  @param seq_model Model to register (takes ownership).
 *  @param out      Output handle receiving the new cookie.
 *  @param tree     Registry tree for sequence handles.
 *  @return 0 on success, error code on failure.
 */
int RegisterSequence(granny::Session *session, uint32_t file,
                     granny::Model *seq_model, granny_sequence *out,
                     granny_registry &tree) {
  granny::FileListEntry *entry =
      granny::FileObjectListAppend(session->File, seq_model);
  if (entry == nullptr) {
    granny::ModelRelease(seq_model);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny_handle_node *node = static_cast<granny_handle_node *>(
      std::calloc(1, sizeof(granny_handle_node)));
  if (node == nullptr) {
    granny::FileObjectListRemove(session->File, seq_model);
    granny::ModelRelease(seq_model);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  node->Object = seq_model;

  uint32_t cookie = 0;
  if (!granny::GenerateCookie(tree, node, cookie)) {
    std::free(node);
    granny::FileObjectListRemove(session->File, seq_model);
    granny::ModelRelease(seq_model);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfHandles);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->ObjectCookie = cookie;
  if (!granny::RegistryInsert(tree, cookie, node)) {
    std::free(node);
    granny::FileObjectListRemove(session->File, seq_model);
    granny::ModelRelease(seq_model);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  (void)file;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

} // namespace

extern "C" {

/** Open a sequence from an existing model handle.
 *  Creates a deep copy of the model as a new sequence object.
 *  @param model_handle  Handle to the source model.
 *  @param out           Receives the new sequence handle.
 *  @return 0 on success, error code on failure.
 */
int GrannyOpenSequence_Impl(granny_model model_handle,
                                 granny_sequence *out) {
  granny::ResultContextPush("GrannyOpenSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyOpenSequence@12 model_hi=0x%08X model_lo=0x%08X", model_handle.FileCookie, model_handle.ObjectCookie);
    // handle/path detailed logging below (per-function)
  #endif

  granny::Session *session = FindSession(model_handle.FileCookie);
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
  // The output handle's file cookie is populated immediately upon validating the session,
  // prior to object lookup.
  out->FileCookie = model_handle.FileCookie;

  granny::Model *model = FindModel(session, model_handle.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->FileCookie = model_handle.FileCookie;

  granny::Model *copy = granny::ModelCopy(model);
  if (copy == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  int rc = RegisterSequence(session, model_handle.FileCookie, copy, out,
                          session->Sequences);
  if (rc == 0 && out != nullptr) {
    const char *mname = (model->FileName && model->FileName->Data) ? model->FileName->Data : ((model->Name && model->Name->Data) ? model->Name->Data : "<model>");
  }
  return rc;
}

/** Open an empty (invisible) sequence in the given file.
 *  @param file  File cookie of the session.
 *  @param out   Receives the new sequence handle.
 *  @return 0 on success, error code on failure.
 */
int GrannyOpenInvisibleSequence_Impl(uint32_t file,
                                          granny_sequence *out) {
  granny::ResultContextPush("GrannyOpenInvisibleSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyOpenInvisibleSequence@8");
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
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  out->FileCookie = file;

  granny::Model *seq_model = granny::ModelCreate();
  if (seq_model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOutOfMemory);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  return RegisterSequence(session, file, seq_model, out, session->Sequences);
}

/** Close and release a sequence handle.
 *  @param handle  Sequence handle to close.
 *  @return 0 on success, error code on failure.
 */
int GrannyCloseSequence_Impl(granny_sequence handle) {
  granny::ResultContextPush("GrannyCloseSequence");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyCloseSequence@8 hi=0x%08X lo=0x%08X", handle.FileCookie, handle.ObjectCookie);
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
  if (!granny::RegistryRemove(session->Sequences, handle.ObjectCookie,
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
    granny::Model *seq_model =
        static_cast<granny::Model *>(node->Object);
    if (session->File != nullptr && seq_model != nullptr) {
      granny::ModelUnlinkReferences(session, seq_model);

      granny::FileListEntry *sentinel =
          reinterpret_cast<granny::FileListEntry *>(&session->File->List2Head);
      granny::FileListEntry *entry_ctrl = session->File->List2Head;
      while (entry_ctrl != sentinel && entry_ctrl != nullptr) {
        granny::FileListEntry *next_ctrl = entry_ctrl->Next;
        granny::Control *ctrl = static_cast<granny::Control *>(entry_ctrl->Item);
        if (ctrl != nullptr && ctrl->Arg6C == seq_model) {
          std::vector<uint32_t> keys_to_remove;
          granny::RegistryForEach(session->Controls.Root, [&](granny_registry_node *curr) {
            granny_handle_node *hnode = static_cast<granny_handle_node *>(curr->Value);
            if (hnode != nullptr && hnode->Object == ctrl) {
              keys_to_remove.push_back(curr->Key);
            }
          });
          for (uint32_t k : keys_to_remove) {
            granny_registry_node *dummy = nullptr;
            if (granny::RegistryRemove(session->Controls, k, &dummy)) {
              if (dummy != nullptr) {
                std::free(dummy->Value);
                std::free(dummy);
              }
            }
          }
          granny::FileObjectList2Remove(session->File, ctrl);
          granny::ControlRelease(ctrl);
        }
        entry_ctrl = next_ctrl;
      }
    }
    granny::FileObjectListRemove(session->File, seq_model);
    granny::ModelRelease(seq_model);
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

/** Get the number of bones in a sequence's model.
 *  @param handle  Sequence handle.
 *  @param out     Receives the bone count.
 *  @return 0 on success, error code on failure.
 */
int GrannyGetBoneCount_Impl(granny_sequence handle, uint32_t *out) {
  granny::ResultContextPush("GrannyGetBoneCount");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetBoneCount@12");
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
  if (out == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Model *model = FindSequenceModel(session, handle.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = granny::ModelBoneCount(model);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/** Find a bone index by name in a sequence.
 *  @param handle  Sequence handle.
 *  @param name    Null-terminated bone name to search for.
 *  @param out     Receives the bone index (0 if not found).
 *  @return 0 on success, 9 (GrannyInvalidString) if not found.
 */
int GrannyGetBoneIndexFromName_Impl(granny_sequence handle,
                                         const char *name, uint32_t *out) {
  granny::ResultContextPush("GrannyGetBoneIndexFromName");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetBoneIndexFromName@16");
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
  granny::Model *model = FindSequenceModel(session, handle.ObjectCookie);
  if (model == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidHandle);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  uint32_t index = 0;
  if (!granny::ModelFindBoneByName(model, name, index)) {
    *out = 0;
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidString);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  *out = index;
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

/** @copydoc GrannyOpenSequence_Impl */
int __stdcall GrannyOpenSequence(granny_model model_handle, granny_sequence *out) {


  __try {
    return GrannyOpenSequence_Impl(model_handle, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannyOpenInvisibleSequence_Impl */
int __stdcall GrannyOpenInvisibleSequence(uint32_t file, granny_sequence *out) {


  __try {
    return GrannyOpenInvisibleSequence_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannyCloseSequence_Impl */
int __stdcall GrannyCloseSequence(granny_sequence handle) {


  __try {
    return GrannyCloseSequence_Impl(handle);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannyGetBoneCount_Impl */
int __stdcall GrannyGetBoneCount(granny_sequence handle, uint32_t *out) {


  __try {
    return GrannyGetBoneCount_Impl(handle, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
/** @copydoc GrannyGetBoneIndexFromName_Impl */
int __stdcall GrannyGetBoneIndexFromName(granny_sequence handle, const char *name, uint32_t *out) {


  __try {
    return GrannyGetBoneIndexFromName_Impl(handle, name, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
