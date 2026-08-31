/** @file session.h
 *  @brief Session object (0x270 bytes) created by GrannyOpenVersion.
 *
 *  Layout recovered from the standard. The five per-type registries
 *  live at the documented offsets. Only fields needed by implemented
 *  exports are populated.
 */
#ifndef GRANNY_RUNTIME_SESSION_H
#define GRANNY_RUNTIME_SESSION_H

#include <cstdint>

#include <granny/internal/layouts.h>

#include "file_object.h"
#include "file_system.h"
#include "mesh_geometry.h"

#include <cstddef>

namespace granny {

/** @brief Session object holding all runtime state for an open file.
 *
 *  Created by GrannyOpenVersion and destroyed by GrannyClose.
 *  Contains registries for models, animations, sequences, controls,
 *  and poses, plus rendering and texture management state.
 */
struct Session {
  uint8_t Pad00[0x10];
  FileSystem *FileSystem; ///< +0x10 File-system callbacks.
  uint8_t Pad14[0x30 - 0x14];
  void *TextureConverter; ///< +0x30 Registered texture converter (null default).
  uint8_t Pad34[0x48 - 0x34];
  void *TextureHandler;   ///< +0x48 Registered texture handler (null default).
  uint8_t Pad4C[0x68 - 0x4C];
  void *TextureManager;   ///< +0x68 Texture queue object.
  void *ChunkContext;     ///< +0x6C Chunk/type-system context.
  void *MeshManager;      ///< +0x70 Mesh queue (created at session init).
  uint8_t Pad74[0x78 - 0x74];
  FileObject *File;       ///< +0x78 File object (0x38 bytes).
  granny_registry Models;     ///< +0x7C Model handle registry.
  uint8_t Pad84[0x88 - 0x84];
  granny_registry Animations; ///< +0x88 Animation handle registry.
  uint8_t Pad90[0x94 - 0x90];
  granny_registry Sequences;  ///< +0x94 Sequence handle registry.
  uint8_t Pad9C[0xA0 - 0x9C];
  granny_registry Controls;   ///< +0xA0 Control handle registry (12-byte handles).
  uint8_t PadA8[0xAC - 0xA8];
  granny_registry Poses;      ///< +0xAC Pose handle registry.
  uint8_t PadB4[0xB8 - 0xB4];
  void *IntersectionLockBuffer; ///< +0xB8 Non-null when a ray intersection lock is active.
  uint8_t PadBC[0x110 - 0xBC];
  void *IntersectionSentinel[2]; ///< +0x110 Linked-list sentinel (layout compat).
  uint8_t Pad118[0x16C - 0x118];
  uint32_t IntersectionCount;  ///< +0x16C Remaining intersections in active lock.
  uint8_t *LockedTexture;     ///< +0x170 Locked new-texture struct.
  void *ConversionContext;    ///< +0x174 Tagged conversion registry.
  void *TextureSet;           ///< +0x178 Tagged texture-set registry.
  uint32_t TextureStateFlag;  ///< +0x17C Shared lock state (texture/rendering).
  uint32_t RenderingFlags;    ///< +0x180 Rendering flags.
  uint32_t RenderingModel5C;  ///< +0x184 Locked model's render count.
  uint8_t *RenderingMesh;     ///< +0x188 Current model mesh entry pointer.
  uint32_t RenderingStateCount; ///< +0x18C Current render-pass index.
  uint8_t *RenderingLockedState; ///< +0x190 Locked rendering state (0 = none).
  uint32_t RenderingStateSlot; ///< +0x194 Per-lock state slot.
  uint8_t Pad198[0x1A0 - 0x198];
  uint32_t PositionScratchCount; ///< +0x1A0 Skin-blend position scratch count.
  uint32_t PositionScratchPtr;   ///< +0x1A4 Skin-blend position scratch pointer.
  uint32_t NormalScratchCount;   ///< +0x1A8 Skin-blend normal scratch count.
  uint32_t NormalScratchPtr;     ///< +0x1AC Skin-blend normal scratch pointer.
  float UnskinnedMatrix[16];  ///< +0x1B0 4x4 transform matrix for unskinned Direct3D rendering.
  uint32_t MeshConsumed;      ///< +0x1F0 Consumed-mesh counter.
  uint32_t MeshLockedState;   ///< +0x1F4 Locked mesh state pointer.
  uint8_t *MeshLockedMesh;    ///< +0x1F8 Locked mesh pointer.
  uint8_t Pad1FC[0x200 - 0x1FC];
  uint32_t FormatAllowed[16]; ///< +0x200 Allowed texture formats (default 0).
  uint32_t Pref0;             ///< +0x240 Preference 0 (boolean, default 1).
  uint32_t Pref1;             ///< +0x244 Preference 1 (boolean, default 1).
  uint32_t Pref2;             ///< +0x248 Preference 2 (boolean, default 1).
  uint32_t Pref3;             ///< +0x24C Preference 3 (boolean, default 1).
  uint32_t UserData[8];       ///< +0x250 8 user-data dwords (Get/SetUserData).
};

static_assert(sizeof(Session) == GRANNY_SESSION_SIZE, "session is 0x270 bytes");
static_assert(offsetof(Session, UnskinnedMatrix) == 0x1B0, "UnskinnedMatrix at session+0x1B0");
static_assert(offsetof(Session, FormatAllowed) == 0x200, "FormatAllowed at session+0x200");
static_assert(offsetof(Session, LockedTexture) == 0x170, "LockedTexture at session+0x170");
static_assert(offsetof(Session, TextureStateFlag) == 0x17C, "TextureStateFlag at session+0x17C");

/** @brief Creates a zero-initialized session with empty registries.
 *  @return Pointer to the new session, or nullptr on allocation failure.
 */
Session *CreateSession();

/** @brief Destroys a session and all objects registered in its trees.
 *  @param session Pointer to the session to destroy (may be nullptr).
 */
void DestroySession(Session *session);

/** @brief Reads a preference slot value.
 *  @param session Pointer to the session.
 *  @param index Preference index (0-3).
 *  @return The preference value.
 */
uint32_t SessionGetPreference(const Session *session, uint32_t index);

/** @brief Writes a preference slot value.
 *  @param session Pointer to the session.
 *  @param index Preference index (0-3).
 *  @param value Value to store. Preferences 0-2 accept only 0/1.
 *  @return true on success, false if flag value is invalid.
 */
bool SessionSetPreference(Session *session, uint32_t index, uint32_t value);

/** @brief Locks a ray against all meshes in a sequence's model.
 *  @param session Pointer to the session.
 *  @param seq_handle 2-element sequence handle {file cookie, seq cookie}.
 *  @param origin Ray origin [x, y, z].
 *  @param direction Ray direction [x, y, z] (will be normalized).
 *  @param out Caller-provided lock output buffer.
 *  @return GrannyOK on success, or an error code.
 */
int Session_LockForRayIntersection(Session *session,
                                   const uint32_t seq_handle[2],
                                   const float origin[3],
                                   const float direction[3], void *out);

/** @brief Returns the number of remaining intersections in the active lock.
 *  @param session Pointer to the session.
 *  @param count_out Receives the intersection count.
 *  @return GrannyOK or GrannyInvalidCall (no lock active).
 */
int Session_GetIntersectionsLeft(Session *session, uint32_t *count_out);

/** @brief Pops the next closest intersection from the active lock.
 *  @param session Pointer to the session.
 *  @param out Receives a 0x28-byte (10-DWORD) intersection record.
 *  @return GrannyOK, GrannyInvalidCall, or GrannyInvalidPointer.
 */
int Session_GetNextIntersection(Session *session, void *out);

/** @brief Releases the active ray intersection lock and frees results.
 *  @param session Pointer to the session.
 *  @return GrannyOK or GrannyInvalidCall (no lock active).
 */
int Session_UnlockIntersection(Session *session);

} // namespace granny

#endif /* GRANNY_RUNTIME_SESSION_H */
