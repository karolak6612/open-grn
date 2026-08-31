/**
 * @file texture_exports.cpp
 * @brief Texture format policy and pending-texture management exports.
 */

#include <windows.h>
#include <cstdlib>
#include <cstring>

#include <granny/abi/granny_types.h>

#include "old_texture.h"
#include "model.h"
#include "registry.h"
#include "result_context.h"
#include "session.h"
#include "logger.h"
#include "texture_queue.h"

namespace {

/** @brief Looks up a session by its file cookie in the global registry.
 *  @param file_cookie The file handle cookie to look up.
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

// The 44-byte granny_new_texture struct (first dword = file cookie).
#pragma pack(push, 4)
struct NewTexture {
  uint32_t FileCookie;
  uint32_t Fields[10];
};
#pragma pack(pop)
static_assert(sizeof(NewTexture) == 44, "granny_new_texture is 44 bytes");

} // namespace

extern "C" {

/**
 * @brief Enables a texture format for the session.
 * @param file File handle cookie.
 * @param format Texture format index (0-15).
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex).
 */
static int GrannyAllowTextureFormat_Impl(uint32_t file, uint32_t format) {
  granny::ResultContextPush("GrannyAllowTextureFormat");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyAllowTextureFormat@8");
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
  if (format > 15) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  session->FormatAllowed[format] = 1;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Disables a texture format for the session.
 * @param file File handle cookie.
 * @param format Texture format index (0-15).
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidIndex).
 */
static int GrannyDisallowTextureFormat_Impl(uint32_t file, uint32_t format) {
  granny::ResultContextPush("GrannyDisallowTextureFormat");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyDisallowTextureFormat@8");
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
  if (format > 15) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidIndex);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  session->FormatAllowed[format] = 0;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Returns the number of pending new textures.
 * @param file File handle cookie.
 * @param out Receives the count of textures pending lock.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidPointer).
 */
static int GrannyGetNewTexturesLeft_Impl(uint32_t file, uint32_t *out) {
  granny::ResultContextPush("GrannyGetNewTexturesLeft");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetNewTexturesLeft@8");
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
  *out = granny::TextureQueueNewCount(
      static_cast<granny::TextureQueue *>(session->TextureManager));
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Locks the next pending texture for format negotiation.
 * @param file File handle cookie.
 * @param out Receives the 44-byte new texture descriptor.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidPointer,
 *         GrannyInvalidCall, GrannyNoTextureFormats).
 */
static int GrannyLockNextNewTexture_Impl(uint32_t file, NewTexture *out) {
  granny::ResultContextPush("GrannyLockNextNewTexture");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyLockNextNewTexture@8");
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
  granny::TextureQueue *queue =
      static_cast<granny::TextureQueue *>(session->TextureManager);
  if (granny::TextureQueueNewCount(queue) == 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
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
  if (session->LockedTexture != nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // TextureLockFill : pop the next pending record and fill the caller's granny_new_texture:
  //   out[0]      = file cookie (already written above)
  //   out[1..3]   = texture name, filename, and description strings
  //   out[4]      = 0
  //   out[5..6]   = the texture object's +0xC / +0x10 dwords
  //   out[7..10]  = 0
  // and the lock is recorded so a second Lock without an intervening
  // Unlock returns GrannyInvalidCall (confirmed: rc=4 on the 2nd call).
  //
  // The NEW-texture count does NOT change here - it drops on Unlock
  // (confirmed: 8 -> 8 after lock, 8 -> 7 after unlock).
  //
  // Textures that DO carry embedded pixel data take the engine's
  // format-scoring branch instead and fail with GrannyOperationFailure
  // (0xC) while no format has been allowed - reproduced below, see the
  // `FormatValid` check. ZOMBIE.grn (a Bink/format-5 texture) returns
  // exactly that against the real DLL on a default session.
  granny::TextureQueueEntry *entry = granny::TextureQueuePeekNew(queue);
  if (entry == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::NewTextureRecord *rec =
      static_cast<granny::NewTextureRecord *>(entry->Item);

  // TextureLockFill writes the three retained strings UNCONDITIONALLY,
  // before it decides which branch to take - so even a FAILED lock hands
  // the caller readable name/filename/description pointers. Verified
  // against the engine on GRN_assets/ZOMBIE.grn (the mandatory
  // fixture): its lock fails, yet out[1..3] still come back as three
  // valid pointers rather than untouched. This matters for safety, not
  // just fidelity: Engine.exe's cGranny::bindTextures does
  // sprintf("%s.TGA", out[1]) on the struct regardless of the return
  // code, so leaving those slots untouched would have it format the
  // caller's uninitialized stack.
  if (rec != nullptr) {
    out->Fields[0] = reinterpret_cast<uint32_t>(rec->Name);
    out->Fields[1] = reinterpret_cast<uint32_t>(rec->FileName);
    out->Fields[2] = reinterpret_cast<uint32_t>(rec->Description);
  }

  // Which branch TextureLockFill takes next is decided by whether the
  // texture object still HOLDS pixel data (its +0x60 slot).
  // OldObjectRegistryMaterialize  FREES that data when the
  // format derivation rejects the code, so a rejected texture (the very
  // common format 7) reaches the cheap "no data" branch and succeeds,
  // while a texture whose format WAS derived keeps its data and must go
  // through format scoring + TextureConvertDispatch. With no format
  // allowed on the session (the default), that scoring matches nothing
  // and fails with GrannyNoTextureFormats.
  //
  // Confirmed both ways against the engine: ZOMBIE.grn (format 5,
  // derived) returns GrannyNoTextureFormats on a default session, while
  // a rejected-format model locks with rc=0.
  if (rec != nullptr && rec->Size != 0 && rec->FormatValid) {
    int winner = -1;
    int best = granny::TextureScoreWinner(rec->Format, session->FormatAllowed, &winner);
    (void)best;
    #ifdef GRANNY_LOG
    granny::LoggerWrite("TextureLockFill: rec=%p Size=%u FormatValid=%d winner=%d best=%d fmt_code=%u bink_hdr_size=%u",
        rec, rec->Size, (int)rec->FormatValid, winner, best, rec->FormatCode, rec->BinkHeaderSize);
    #endif
    if (winner < 0) {
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyNoTextureFormats);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    uint32_t code = rec->FormatCode;
    const uint32_t (*tbl)[14] = granny::TextureTable();
    const uint32_t *winnerTbl = tbl[winner];
    uint32_t bink_open_flags = 0x7C084000u;
    uint32_t copy_flags = 0;
    // Check if the texture has Bink data (BinkHeaderSize >= 4 and has Bink magic).
    // This is the actual indicator, not the winner index — the format scoring
    // may match a non-Bink table entry even when the texture IS Bink-compressed.
    bool has_bink_data = false;
    if (rec->BinkHeaderSize >= 4) {
      uint32_t magic = 0;
      std::memcpy(&magic, rec->BinkHeader, 4);
      has_bink_data = (magic == 0x664B4942u || magic == 0x674B4942u ||
                       magic == 0x684B4942u || magic == 0x694B4942u);
    }
    bool is_bink_winner = (winner == 2 || winner == 3 || winner == 4 || winner == 5) || has_bink_data;
    if (is_bink_winner) {
      uint32_t magic = 0;
      if (rec->BinkHeaderSize >= 4) std::memcpy(&magic, rec->BinkHeader, 4);
      bool is_bink_magic = (magic == 0x664B4942u || magic == 0x674B4942u || magic == 0x684B4942u || magic == 0x694B4942u);
      if (rec->BinkHeaderSize >= 4 && !is_bink_magic) {
        { int _gr_log_rc = granny::ResultContextSetResult(GrannyNoTextureFormats);
        #ifdef GRANNY_LOG
          granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
        #endif
          return _gr_log_rc;
        }
      }
      bool hasAlpha = (winnerTbl[13] != 0) || rec->HasAlpha;
      bool flag = winnerTbl[6] < winnerTbl[8];
      if (code == 2 || code == 3) flag = !flag;
      bink_open_flags = granny::BinkOpenFlagsFor(hasAlpha);
      copy_flags = granny::BinkCopyFlagsFor(hasAlpha, flag);
      uint32_t binkWidth = rec->Format[0] ? rec->Format[0] : rec->Width;
      uint32_t binkHeight = rec->Format[1] ? rec->Format[1] : rec->Height;
      uint32_t binkBpp = winnerTbl[5] ? winnerTbl[5] : rec->Format[5];
      if (binkBpp == 0) binkBpp = 4;
      const uint8_t* binkSrc = rec->BinkData ? rec->BinkData : rec->BinkHeader;
      uint32_t binkSz = rec->BinkSize ? rec->BinkSize : rec->BinkHeaderSize;
      if (!granny::BinkValidateHeader(binkSrc, binkSz)) {
        { int _gr_log_rc = granny::ResultContextSetResult(GrannyNoTextureFormats);
        #ifdef GRANNY_LOG
          granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
        #endif
          return _gr_log_rc;
        }
      }
      uint32_t expected = binkWidth * binkHeight * 4;
      if (expected > 0) {
        if (rec->DecodedRGBA) {
          std::free(rec->DecodedRGBA);
          rec->DecodedRGBA = nullptr;
          rec->DecodedSize = 0;
        }
        uint8_t* decoded = static_cast<uint8_t*>(std::malloc(expected));
        if (decoded == nullptr) {
          { int _gr_log_rc = granny::ResultContextSetResult(GrannyNoTextureFormats);
          #ifdef GRANNY_LOG
            granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
          #endif
            return _gr_log_rc;
          }
        }
        if (!granny::BinkDecodePixels(binkSrc, binkSz, binkWidth, binkHeight, bink_open_flags, copy_flags, decoded)) {
          std::free(decoded);
          { int _gr_log_rc = granny::ResultContextSetResult(GrannyNoTextureFormats);
          #ifdef GRANNY_LOG
            granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
          #endif
            return _gr_log_rc;
          }
        }
        rec->DecodedRGBA = decoded;
        rec->DecodedSize = expected;
      }
      uint32_t binkPitch = binkBpp * binkWidth;
      out->Fields[3] = static_cast<uint32_t>(winner);
      out->Fields[4] = binkWidth;
      out->Fields[5] = binkHeight;
      out->Fields[6] = binkBpp;
      out->Fields[7] = binkPitch;
      // Byte size = pitch * height, NOT the format table's column 4 (which is
      // Format table texture dimension calculations:
      // does height * pitch. Publishing 0 here tells a consumer the texture
      // has no bytes.
      out->Fields[8] = binkPitch * binkHeight;
      out->Fields[9] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rec->DecodedRGBA));
      session->LockedTexture = reinterpret_cast<uint8_t *>(out);
      { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
      #ifdef GRANNY_LOG
        granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
      #endif
        return _gr_log_rc;
      }
    }
    out->Fields[3] = static_cast<uint32_t>(winner);
    out->Fields[4] = winnerTbl[0] ? winnerTbl[0] : rec->Format[0];
    out->Fields[5] = winnerTbl[1] ? winnerTbl[1] : rec->Format[1];
    out->Fields[6] = winnerTbl[2] ? winnerTbl[2] : rec->Format[2];
    out->Fields[7] = winnerTbl[3] ? winnerTbl[3] : rec->Format[3];
    // Same pitch * height relationship as the BINK path above. NOTE: no
    // fixture in the corpus reaches this branch (Engine's textures are either
    // v8 == 7 and rejected outright, or BINK), so the width/height/bpp/pitch
    // assignments around it remain unverified against the oracle - do not
    // "correct" them on inference alone.
    out->Fields[8] = out->Fields[7] * out->Fields[5];
    out->Fields[9] = 0;
    session->LockedTexture = reinterpret_cast<uint8_t *>(out);
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }

  if (rec != nullptr) {
    out->Fields[3] = 0;
    // out[5]/out[6] are the texture object's +0xC/+0x10, which
    // OldRuntimeObjectCtor  fills by copying 14 dwords from
    // the Format[14] array DeriveTextureFormat produced - so they are
    // Format[0]/Format[1].
    // On the rejected-format path (code 7), the engine leaves Format[14]
    // untouched, returning default values {0, 1} across models.
    out->Fields[4] = rec->FormatValid ? rec->Format[0] : 0u;
    out->Fields[5] = rec->FormatValid ? rec->Format[1] : 1u;
    out->Fields[6] = 0;
    out->Fields[7] = 0;
    out->Fields[8] = 0;
    out->Fields[9] = 0;
  }
  session->LockedTexture = reinterpret_cast<uint8_t *>(out);
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Completes a texture lock and stores the decoded texture.
 * @param texture Pointer to the locked new texture structure.
 * @param user_texture Consumer-provided texture handle to store.
 * @return 0 on success, or an error code (GrannyInvalidPointer, GrannyInvalidHandle,
 *         GrannyInvalidCall).
 */
static int GrannyUnlockNewTexture_Impl(NewTexture *texture, uint32_t user_texture) {
  granny::ResultContextPush("GrannyUnlockNewTexture");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyUnlockNewTexture@8");
    // handle/path detailed logging below (per-function)
  #endif

  if (texture == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::Session *session = FindSession(texture->FileCookie);
  if (session == nullptr) {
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
  if (session->LockedTexture == nullptr) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  if (session->LockedTexture != reinterpret_cast<uint8_t *>(texture)) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidPointer);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  granny::TextureQueue *tq =
      static_cast<granny::TextureQueue *>(session->TextureManager);
  // Store decoded surface cookie:
  // texture object into the per-material texture node +0x64 and sets the
  // bound flag byte +0x68 for consumption by RenderingStateFill.
  {
    granny::TextureQueueEntry *entry = granny::TextureQueuePeekNew(tq);
    granny::NewTextureRecord *rec =
        entry != nullptr ? static_cast<granny::NewTextureRecord *>(entry->Item)
                         : nullptr;
    if (rec != nullptr && rec->Owner != nullptr) {
      granny::Model *owner_model = const_cast<granny::Model *>(
          static_cast<const granny::Model *>(rec->Owner));
      granny::Model::MaterialTexSlot *slot =
          granny::ModelMaterialSlot(owner_model, rec->SlotKey);
      if (slot != nullptr) {
        slot->Cookie = user_texture;  // node +0x64
        slot->Flag = 1;               // node +0x68
      }
      auto sync_sequence_texture = [rec, user_texture, owner_model](granny_registry_node *node) {
        if (node == nullptr || node->Value == nullptr) return;
        granny_handle_node *h = static_cast<granny_handle_node *>(node->Value);
        granny::Model *seq_m = static_cast<granny::Model *>(h->Object);
        if (seq_m != nullptr) {
          bool match = false;
          if (seq_m->MeshCount == owner_model->MeshCount && seq_m->SlotCount == owner_model->SlotCount) {
            if (seq_m->Name != nullptr && owner_model->Name != nullptr) {
              match = (std::strcmp(seq_m->Name->Data, owner_model->Name->Data) == 0);
            } else if (seq_m->FileName != nullptr && owner_model->FileName != nullptr) {
              match = (std::strcmp(seq_m->FileName->Data, owner_model->FileName->Data) == 0);
            } else {
              match = true;
            }
          }
          if (match) {
            granny::Model::MaterialTexSlot *seq_slot =
                granny::ModelMaterialSlot(seq_m, rec->SlotKey);
            if (seq_slot != nullptr) {
              seq_slot->Cookie = user_texture;
              seq_slot->Flag = 1;
            }
          }
        }
      };
      granny::RegistryForEach(session->Sequences.Root, sync_sequence_texture);
    }
    if (rec != nullptr) {
      const char *tname = rec->Name ? rec->Name : (rec->FileName ? rec->FileName : "<texture>");
    }
  }
  // TextureUnlockComplete appends completed texture to retained list (enabling GrannyRenewAllTextures).
  granny::TextureQueueRetainCurrent(tq);
  session->LockedTexture = nullptr;
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Returns the number of expired textures pending renewal.
 * @param file File handle cookie.
 * @param out Receives the count of expired textures.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidPointer).
 */
static int GrannyGetExpiredTexturesLeft_Impl(uint32_t file, uint32_t *out) {
  granny::ResultContextPush("GrannyGetExpiredTexturesLeft");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetExpiredTexturesLeft@8");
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
  *out = granny::TextureQueueExpiredCount(
      static_cast<granny::TextureQueue *>(session->TextureManager));
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOK);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Returns the cookie of the next expired texture.
 * @param file File handle cookie.
 * @param out Receives the expired texture cookie.
 * @return 0 on success, or an error code (GrannyInvalidHandle, GrannyInvalidPointer,
 *         GrannyInvalidCall, GrannyOperationFailure).
 */
static int GrannyGetNextExpiredTextureCookie_Impl(uint32_t file, uint32_t *out) {
  granny::ResultContextPush("GrannyGetNextExpiredTextureCookie");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyGetNextExpiredTextureCookie@8");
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
  granny::TextureQueue *queue =
      static_cast<granny::TextureQueue *>(session->TextureManager);
  if (granny::TextureQueueExpiredCount(queue) == 0) {
    { int _gr_log_rc = granny::ResultContextSetResult(GrannyInvalidCall);
    #ifdef GRANNY_LOG
      granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
    #endif
      return _gr_log_rc;
    }
  }
  // Cookie read requires produced textures (unreachable today).
  { int _gr_log_rc = granny::ResultContextSetResult(GrannyOperationFailure);
  #ifdef GRANNY_LOG
    granny::LoggerWrite("EXIT rc=%d last_result=%u last_error=%u", _gr_log_rc, granny::ResultContext().LastResult, granny::ResultContext().LastError);
  #endif
    return _gr_log_rc;
  }
}

/**
 * @brief Renews all expired textures, making them pending again.
 * @param file File handle cookie.
 * @return 0 on success, or GrannyInvalidHandle.
 */
static int GrannyRenewAllTextures_Impl(uint32_t file) {
  granny::ResultContextPush("GrannyRenewAllTextures");
  #ifdef GRANNY_LOG
    granny::LoggerWrite("ENTRY GrannyRenewAllTextures@4");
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
  // Moves retained textures back to pending queue.
  granny::TextureQueueRenewAll(
      static_cast<granny::TextureQueue *>(session->TextureManager));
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
 * @brief Enables a texture format for the session.
 *
 * Marks the specified format index as allowed for texture conversion.
 *
 * @param file File handle cookie.
 * @param format Texture format index (0-15).
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
int __stdcall GrannyAllowTextureFormat(uint32_t file, uint32_t format) {


  __try {
    return GrannyAllowTextureFormat_Impl(file, format);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Disables a texture format for the session.
 *
 * Marks the specified format index as disallowed for texture conversion.
 *
 * @param file File handle cookie.
 * @param format Texture format index (0-15).
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidIndex).
 */
int __stdcall GrannyDisallowTextureFormat(uint32_t file, uint32_t format) {


  __try {
    return GrannyDisallowTextureFormat_Impl(file, format);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Returns the number of pending new textures.
 *
 * @param file File handle cookie.
 * @param[out] out Receives the count of textures pending lock.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidPointer).
 */
int __stdcall GrannyGetNewTexturesLeft(uint32_t file, uint32_t *out) {


  __try {
    return GrannyGetNewTexturesLeft_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Locks the next pending texture for format negotiation.
 *
 * Fills the output structure with texture metadata and format information
 * based on the allowed format list. Must be followed by
 * GrannyUnlockNewTexture to complete the transaction.
 *
 * @param file File handle cookie.
 * @param[out] out Receives the 44-byte new texture descriptor.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidPointer, GrannyInvalidCall, GrannyNoTextureFormats).
 */
int __stdcall GrannyLockNextNewTexture(uint32_t file, NewTexture *out) {


  __try {
    return GrannyLockNextNewTexture_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Completes a texture lock and stores the decoded texture.
 *
 * Stores the consumer's decoded texture handle into the material slot
 * and moves the texture from pending to completed.
 *
 * @param texture Pointer to the locked new texture structure.
 * @param flag Consumer-provided texture handle to store.
 * @return 0 on success, or an error code (GrannyInvalidPointer,
 *         GrannyInvalidHandle, GrannyInvalidCall).
 */
int __stdcall GrannyUnlockNewTexture(NewTexture *texture, uint32_t flag) {


  __try {
    return GrannyUnlockNewTexture_Impl(texture, flag);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Returns the number of expired textures pending renewal.
 *
 * @param file File handle cookie.
 * @param[out] out Receives the count of expired textures.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidPointer).
 */
int __stdcall GrannyGetExpiredTexturesLeft(uint32_t file, uint32_t *out) {


  __try {
    return GrannyGetExpiredTexturesLeft_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Returns the cookie of the next expired texture.
 *
 * @param file File handle cookie.
 * @param[out] out Receives the expired texture cookie.
 * @return 0 on success, or an error code (GrannyInvalidHandle,
 *         GrannyInvalidPointer, GrannyInvalidCall, GrannyOperationFailure).
 */
int __stdcall GrannyGetNextExpiredTextureCookie(uint32_t file, uint32_t *out) {


  __try {
    return GrannyGetNextExpiredTextureCookie_Impl(file, out);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}

/**
 * @brief Renews all expired textures, making them pending again.
 *
 * Moves all completed textures back to the pending queue so they can
 * be re-locked and re-processed.
 *
 * @param file File handle cookie.
 * @return 0 on success, or GrannyInvalidHandle.
 */
int __stdcall GrannyRenewAllTextures(uint32_t file) {


  __try {
    return GrannyRenewAllTextures_Impl(file);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return GrannyUnknownError;
  }
}
} // extern "C"
