/** @file session.cpp
 *  @brief Session implementation.
 */
#include "session.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "file_object.h"
#include "registry.h"
#include "texture_queue.h"
#include "model.h"
#include "pose.h"
#include "animation.h"
#include "control.h"

// Granny result codes (GrannyOK = 0, etc.).
#include <granny/abi/granny_types.h>

namespace granny {

/** @brief Heap-allocated intersection state stored via Session::IntersectionLockBuffer.
 *
 *  Holds the sorted ray-triangle results and tracks which ones have
 *  been consumed by GetNextIntersection.
 */
struct IntersectionState {
  RayIntersection *Results; ///< Heap array of intersection results.
  uint32_t Count;           ///< Total number of results.
  uint32_t NextIndex;       ///< Index of the next result to return.
  /// The ray, kept alive for the life of the lock: the record handed out by
  /// Session_GetNextIntersection does not COPY the ray, it points at a
  /// Session-resident copy..
  float RayOrigin[3];
  float RayDirection[3];
};

/**
 * @brief Creates and initializes a new session.
 *
 * Allocates a session with default preferences, texture manager, mesh queue,
 * and file object. Returns nullptr on allocation failure.
 *
 * @return Pointer to the newly created session, or nullptr on failure.
 */
Session *CreateSession() {
  Session *session =
      static_cast<Session *>(std::calloc(1, sizeof(Session)));
  if (session == nullptr) {
    return nullptr;
  }
  session->Pref0 = 1;
  session->Pref1 = 1;
  session->Pref2 = 1;
  session->Pref3 = 1;
  session->TextureManager = TextureQueueCreate();
  if (session->TextureManager == nullptr) {
    std::free(session);
    return nullptr;
  }
  MeshQueue *mesh_queue = new (std::nothrow) MeshQueue();
  if (mesh_queue == nullptr) {
    TextureQueueDestroy(static_cast<TextureQueue *>(session->TextureManager));
    std::free(session);
    return nullptr;
  }
  mesh_queue->NewNext = 0;
  mesh_queue->NewPrev = 0;
  mesh_queue->List2Head = 0;
  mesh_queue->List2Prev = 0;
  mesh_queue->List3Head = 0;
  mesh_queue->List3Prev = 0;
  session->MeshManager = mesh_queue;
  session->File = FileObjectCreate();
  if (session->File == nullptr) {
    TextureQueueDestroy(static_cast<TextureQueue *>(session->TextureManager));
    std::free(session);
    return nullptr;
  }
  return session;
}

/** @brief Destroys a session and all objects registered in its trees.
 *  @param session Pointer to the session to destroy (may be nullptr).
 */
void DestroySession(Session *session) {
  granny_registry *const trees[] = {
      &session->Models, &session->Animations, &session->Sequences,
      &session->Controls, &session->Poses,
  };
  for (granny_registry *tree : trees) {
    while (tree->Root != nullptr) {
      granny_registry_node *node = RegistryRightmost(*tree);
      if (node->Parent != nullptr) {
        if (node->Parent->Left == node) {
          node->Parent->Left = node->Left;
        } else {
          node->Parent->Right = node->Left;
        }
        if (node->Left != nullptr) {
          node->Left->Parent = node->Parent;
        }
      } else {
        tree->Root = node->Left;
        if (node->Left != nullptr) {
          node->Left->Parent = nullptr;
        }
      }
      tree->Count -= 1;
      if (node->Value != nullptr) {
        granny_handle_node *handle =
            static_cast<granny_handle_node *>(node->Value);
        if (tree == &session->Models) {
          ModelRelease(static_cast<Model *>(handle->Object));
        } else if (tree == &session->Poses) {
          PoseRelease(static_cast<Pose *>(handle->Object));
        } else if (tree == &session->Animations) {
          AnimationRelease(static_cast<Animation *>(handle->Object));
        } else if (tree == &session->Sequences || tree == &session->Controls) {
          // Sequence and Control objects are owned by session->File (List1 and List2).
        } else {
          std::free(handle->Object);
        }
        std::free(handle);
      }
      std::free(node);
    }
  }
  if (session->FileSystem != nullptr) {
    DestroyFileSystem(session->FileSystem);
    session->FileSystem = nullptr;
  }
  if (session->TextureManager != nullptr) {
    TextureQueueDestroy(
        static_cast<TextureQueue *>(session->TextureManager));
    session->TextureManager = nullptr;
  }
  if (session->File != nullptr) {
    FileObjectDestroy(session->File);
    session->File = nullptr;
  }
  if (session->IntersectionLockBuffer != nullptr) {
    IntersectionState *state =
        static_cast<IntersectionState *>(session->IntersectionLockBuffer);
    delete[] state->Results;
    delete state;
    session->IntersectionLockBuffer = nullptr;
  }
  MeshQueue *mesh_queue = static_cast<MeshQueue *>(session->MeshManager);
  if (mesh_queue != nullptr) {
    granny::MeshQueueNode *node =
        reinterpret_cast<granny::MeshQueueNode *>(mesh_queue->NewNext);
    while (node != nullptr) {
      granny::MeshQueueNode *next =
          reinterpret_cast<granny::MeshQueueNode *>(node->Next);
      delete node->Mesh;
      delete node;
      node = next;
    }
    node = reinterpret_cast<granny::MeshQueueNode *>(mesh_queue->List2Head);
    while (node != nullptr) {
      granny::MeshQueueNode *next =
          reinterpret_cast<granny::MeshQueueNode *>(node->Next);
      delete node->Mesh;
      delete node;
      node = next;
    }
    delete mesh_queue;
    session->MeshManager = nullptr;
  }
  std::free(reinterpret_cast<void *>(
      static_cast<uintptr_t>(session->PositionScratchPtr)));
  std::free(reinterpret_cast<void *>(
      static_cast<uintptr_t>(session->NormalScratchPtr)));
  std::free(session);
}

/** @brief Reads a preference slot value.
 *  @param session Pointer to the session.
 *  @param index Preference index (0-3).
 *  @return The preference value.
 */
uint32_t SessionGetPreference(const Session *session, uint32_t index) {
  switch (index) {
  case 0: return session->Pref0;
  case 1: return session->Pref1;
  case 2: return session->Pref2;
  default: return session->Pref3;
  }
}

/** @brief Writes a preference slot value.
 *  @param session Pointer to the session.
 *  @param index Preference index (0-3).
 *  @param value Value to store. Preferences 0-2 accept only 0/1.
 *  @return true on success, false if flag value is invalid.
 */
bool SessionSetPreference(Session *session, uint32_t index, uint32_t value) {
  if (index == 3) {
    session->Pref3 = (value != 0) ? 1u : 0u;
    return true;
  }
  if (value != 0 && value != 1) {
    return false;
  }
  switch (index) {
  case 0: session->Pref0 = value; break;
  case 1: session->Pref1 = value; break;
  default: session->Pref2 = value; break;
  }
  return true;
}

// ---------------------------------------------------------------------------
// Ray intersection state
// ---------------------------------------------------------------------------

/** @brief Comparison functor for sorting intersections by distance (ascending). */
static bool IntersectionByDistance(const RayIntersection &a,
                                  const RayIntersection &b) {
  return a.Distance < b.Distance;
}

/** @brief Looks up the Model* from a sequence cookie.
 *  @param session Pointer to the session.
 *  @param seq_cookie Sequence registry cookie.
 *  @return Pointer to the model, or nullptr if not found.
 */
static Model *FindSequenceModel(Session *session, uint32_t seq_cookie) {
  granny_registry_node *node =
      RegistryFind(session->Sequences, seq_cookie);
  if (node == nullptr) {
    return nullptr;
  }
  granny_handle_node *handle =
      static_cast<granny_handle_node *>(node->Value);
  if (handle == nullptr) {
    return nullptr;
  }
  return static_cast<Model *>(handle->Object);
}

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
                                   const float direction[3], void *out) {
  if (session == nullptr || out == nullptr) {
    return GrannyInvalidPointer;
  }
  if (session->IntersectionLockBuffer != nullptr) {
    return GrannyInvalidCall;
  }
  Model *model = FindSequenceModel(session, seq_handle[1]);
  if (model == nullptr) {
    return GrannyInvalidHandle;
  }
  float dir[3] = {direction[0], direction[1], direction[2]};
  float len_sq = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
  if (len_sq > 1e-10f) {
    float inv_len = 1.0f / std::sqrt(len_sq);
    dir[0] *= inv_len;
    dir[1] *= inv_len;
    dir[2] *= inv_len;
  } else {
    dir[0] = 0.0f; dir[1] = 0.0f; dir[2] = 1.0f;
  }
  RayIntersectionLock lock;
  RayIntersectModel(model, origin, dir, lock);
  const float stored_origin[3] = {origin[0], origin[1], origin[2]};
  const float stored_dir[3] = {dir[0], dir[1], dir[2]};
  std::sort(lock.Results.begin(), lock.Results.end(), IntersectionByDistance);
  IntersectionState *state = new (std::nothrow) IntersectionState();
  if (state == nullptr) {
    return GrannyInvalidCall;
  }
  const uint32_t count = static_cast<uint32_t>(lock.Results.size());
  if (count > 0) {
    state->Results = new (std::nothrow) RayIntersection[count];
    if (state->Results == nullptr) {
      delete state;
      return GrannyInvalidCall;
    }
    std::memcpy(state->Results, lock.Results.data(),
                count * sizeof(RayIntersection));
  } else {
    state->Results = nullptr;
  }
  state->Count = count;
  state->NextIndex = 0;
  // Keep the ray alive for the lock's lifetime; the delivered record points
  // at these, it does not copy them.
  for (int c = 0; c < 3; ++c) {
    state->RayOrigin[c] = stored_origin[c];
    state->RayDirection[c] = stored_dir[c];
  }
  session->IntersectionLockBuffer = state;
  session->IntersectionCount = count;
  session->IntersectionSentinel[0] = nullptr;
  session->IntersectionSentinel[1] = nullptr;
  uint32_t *out_dw = static_cast<uint32_t *>(out);
  out_dw[0] = seq_handle[0];
  out_dw[1] = seq_handle[1];
  return GrannyOK;
}

/** @brief Returns the number of remaining intersections in the active lock.
 *  @param session Pointer to the session.
 *  @param count_out Receives the intersection count.
 *  @return GrannyOK or GrannyInvalidCall (no lock active).
 */
int Session_GetIntersectionsLeft(Session *session, uint32_t *count_out) {
  if (session == nullptr || count_out == nullptr) {
    return GrannyInvalidPointer;
  }
  if (session->IntersectionLockBuffer == nullptr) {
    return GrannyInvalidCall;
  }
  *count_out = session->IntersectionCount;
  return GrannyOK;
}

/** @brief Pops the next closest intersection from the active lock.
 *  @param session Pointer to the session.
 *  @param out Receives a 0x28-byte (10-DWORD) intersection record.
 *  @return GrannyOK, GrannyInvalidCall, or GrannyInvalidPointer.
 */
int Session_GetNextIntersection(Session *session, void *out) {
  if (session == nullptr || out == nullptr) {
    return GrannyInvalidPointer;
  }
  if (session->IntersectionLockBuffer == nullptr) {
    return GrannyInvalidCall;
  }
  IntersectionState *state =
      static_cast<IntersectionState *>(session->IntersectionLockBuffer);
  if (state == nullptr || state->NextIndex >= state->Count) {
    return GrannyInvalidCall;
  }
  const RayIntersection &ri = state->Results[state->NextIndex];
  uint32_t *dw = static_cast<uint32_t *>(out);
  float *fw = reinterpret_cast<float *>(dw);
  // Copy ray intersection record:
  //   [0..2] hit position
  //   [3..5] interpolated, normalised surface normal
  //   [6]    0            (local_48 in Session_LockForRayIntersection)
  //   [7]    POINTER to the stored ray origin    (this+0xD8 = this+0xE4)
  //   [8]    1            (local_40)
  //   [9]    POINTER to the stored ray direction (this+0xE0 = this+0x104)
  // Note: Distance, backface flag, and sequence cookies are stored internally
  // and are not part of the 10-dword delivered record.
  fw[0] = ri.Position[0];
  fw[1] = ri.Position[1];
  fw[2] = ri.Position[2];
  fw[3] = ri.Normal[0];
  fw[4] = ri.Normal[1];
  fw[5] = ri.Normal[2];
  dw[6] = 0;
  dw[7] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(state->RayOrigin));
  dw[8] = 1;
  dw[9] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(state->RayDirection));
  state->NextIndex += 1;
  session->IntersectionCount -= 1;
  return GrannyOK;
}

/** @brief Releases the active ray intersection lock and frees results.
 *  @param session Pointer to the session.
 *  @return GrannyOK or GrannyInvalidCall (no lock active).
 */
int Session_UnlockIntersection(Session *session) {
  if (session == nullptr) {
    return GrannyInvalidPointer;
  }
  if (session->IntersectionLockBuffer == nullptr) {
    return GrannyInvalidCall;
  }
  IntersectionState *state =
      static_cast<IntersectionState *>(session->IntersectionLockBuffer);
  if (state != nullptr) {
    delete[] state->Results;
    delete state;
  }
  session->IntersectionLockBuffer = nullptr;
  session->IntersectionCount = 0;
  session->IntersectionSentinel[0] = nullptr;
  session->IntersectionSentinel[1] = nullptr;
  return GrannyOK;
}

} // namespace granny
