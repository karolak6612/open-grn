/**
 * @file animation.cpp
 * @brief Animation object implementation.
 */
#include "animation.h"

#include <cstdlib>
#include <cstring>

#include "interleaved_track.h"
#include "split_track.h"

namespace granny {

/** @brief Allocates and zero-initializes an animation object.
 *  @return Pointer to the new animation, or nullptr on OOM.
 */
Animation *AnimationCreate() {
  Animation *anim =
      static_cast<Animation *>(std::calloc(1, sizeof(Animation)));
  if (anim == nullptr) {
    return nullptr;
  }
  anim->ToolMatrix[0] = 1.0f;
  anim->ToolMatrix[4] = 1.0f;
  anim->ToolMatrix[8] = 1.0f;
  return anim;
}

/** @brief Releases an animation and all owned resources.
 *  @param anim Animation to release (safe to pass nullptr).
 */
void AnimationRelease(Animation *anim) {
  if (anim == nullptr) {
    return;
  }
  StringRelease(anim->Name);
  StringRelease(anim->FileName);
  StringRelease(anim->ExtendedName);
  if (anim->Names != nullptr) {
    for (uint32_t i = 0; i < anim->NameCount; ++i) {
      StringRelease(anim->Names[i]);
    }
  }
  if (anim->Tracks != nullptr) {
    for (uint32_t i = 0; i < anim->TrackCount; ++i) {
      SplitTrackRelease(anim->Tracks[i]);
    }
  }
  if (anim->InterleavedTracks != nullptr) {
    for (uint32_t i = 0; i < anim->InterleavedTrackCount; ++i) {
      InterleavedTrackRelease(anim->InterleavedTracks[i]);
    }
  }
  std::free(anim->Names);
  std::free(anim->Tracks);
  std::free(anim->InterleavedTracks);
  std::free(anim->Groups);
  std::free(anim->FileOrderTracks);
  std::free(anim->FileOrderInterleavedTracks);
  std::free(anim);
}

/** @brief Ensures the track-group vector can hold at least @p count slots.
 *  @param anim Animation object.
 *  @param count Minimum required slot count.
 *  @return true on success, false on OOM.
 */
/** @brief Ensures the animation has capacity for at least the given group count.
 *  @param anim   Animation to resize.
 *  @param count  Minimum group count required.
 *  @return true on success, false on OOM.
 */
bool AnimationEnsureGroups(Animation *anim, uint32_t count) {
  if (count <= anim->GroupCapacity) {
    if (count > anim->GroupCount) {
      anim->GroupCount = count;
    }
    return true;
  }
  uint32_t capacity = anim->GroupCapacity;
  if (capacity == 0) {
    capacity = 8;
  } else {
    capacity *= 2;
  }
  if (capacity < count) {
    capacity = count;
  }
  uint8_t *groups = static_cast<uint8_t *>(
      std::realloc(anim->Groups, static_cast<size_t>(capacity) * 0x50));
  if (groups == nullptr) {
    return false;
  }
  std::memset(groups + static_cast<size_t>(anim->GroupCapacity) * 0x50, 0,
              static_cast<size_t>(capacity - anim->GroupCapacity) * 0x50);
  anim->Groups = groups;
  anim->GroupCapacity = capacity;
  anim->GroupCount = count;
  return true;
}

/** @brief Ensures the group-name vector can hold at least @p count strings.
 *  @param anim Animation object.
 *  @param count Minimum required name count.
 *  @return true on success, false on OOM.
 */
/** @brief Ensures the animation has capacity for at least the given name count.
 *  @param anim   Animation to resize.
 *  @param count  Minimum name count required.
 *  @return true on success, false on OOM.
 */
bool AnimationEnsureNames(Animation *anim, uint32_t count) {
  if (count <= anim->NameCapacity) {
    if (count > anim->NameCount) {
      anim->NameCount = count;
    }
    return true;
  }
  uint32_t capacity = anim->NameCapacity;
  if (capacity == 0) {
    capacity = 8;
  } else {
    capacity *= 2;
  }
  if (capacity < count) {
    capacity = count;
  }
  GrannyString **names = static_cast<GrannyString **>(
      std::realloc(anim->Names,
                   static_cast<size_t>(capacity) * sizeof(GrannyString *)));
  if (names == nullptr) {
    return false;
  }
  for (uint32_t i = anim->NameCapacity; i < capacity; ++i) {
    names[i] = StringCreate("");
  }
  anim->Names = names;
  anim->NameCapacity = capacity;
  anim->NameCount = count;
  return true;
}

/** @brief Stores a retained name at the given group-name index.
 *  @param anim Animation object.
 *  @param index Group name index.
 *  @param name New name string (ownership transferred).
 *  @return true on success, false if index is out of range.
 */
/** @brief Assigns a name to an animation group.
 *  @param anim  Animation containing the group.
 *  @param index Group name index (must be less than NameCount).
 *  @param name  New name to assign (takes ownership).
 *  @return true on success, false if index is out of range.
 */
bool AnimationSetGroupName(Animation *anim, uint32_t index,
                           GrannyString *name) {
  if (index >= anim->NameCount) {
    return false;
  }
  StringRelease(anim->Names[index]);
  anim->Names[index] = name;
  return true;
}

/** @brief Updates the animation duration if @p duration is larger.
 *  @param anim Animation object.
 *  @param duration Duration value to compare against current.
 */
/** @brief Updates the animation's duration if the given value is larger.
 *  @param anim     Animation to update.
 *  @param duration New duration candidate.
 */
void AnimationUpdateDuration(Animation *anim, double duration) {
  if (anim->Duration < duration) {
    anim->Duration = duration;
  }
}

/** @brief Ensures the split-track vector can hold at least @p count slots.
 *  @param anim Animation object.
 *  @param count Minimum required slot count.
 *  @return true on success, false on OOM.
 */
bool AnimationEnsureTracks(Animation *anim, uint32_t count) {
  if (count <= anim->TrackCapacity) {
    if (count > anim->TrackCount) {
      anim->TrackCount = count;
    }
    return true;
  }
  uint32_t capacity = anim->TrackCapacity;
  if (capacity == 0) {
    capacity = 8;
  } else {
    capacity *= 2;
  }
  if (capacity < count) {
    capacity = count;
  }
  SplitTrack **tracks = static_cast<SplitTrack **>(
      std::realloc(anim->Tracks,
                   static_cast<size_t>(capacity) * sizeof(SplitTrack *)));
  if (tracks == nullptr) {
    return false;
  }
  for (uint32_t i = anim->TrackCapacity; i < capacity; ++i) {
    tracks[i] = nullptr;
  }
  anim->Tracks = tracks;
  anim->TrackCapacity = capacity;
  anim->TrackCount = count;
  return true;
}

/** @brief Stores a split track at the given index, releasing any previous.
 *  @param anim Animation object.
 *  @param index Track index (channelId-1).
 *  @param track Split track to store (ownership transferred).
 *  @return true on success, false if index is out of range.
 */
bool AnimationSetTrack(Animation *anim, uint32_t index, SplitTrack *track) {
  if (index >= anim->TrackCount) {
    return false;
  }
  SplitTrackRelease(anim->Tracks[index]);
  anim->Tracks[index] = track;
  return true;
}

/** @brief Ensures the interleaved-track vector can hold at least @p count slots.
 *  @param anim Animation object.
 *  @param count Minimum required slot count.
 *  @return true on success, false on OOM.
 */
bool AnimationEnsureInterleavedTracks(Animation *anim, uint32_t count) {
  if (count <= anim->InterleavedTrackCapacity) {
    if (count > anim->InterleavedTrackCount) {
      anim->InterleavedTrackCount = count;
    }
    return true;
  }
  uint32_t capacity = anim->InterleavedTrackCapacity;
  if (capacity == 0) {
    capacity = 8;
  } else {
    capacity *= 2;
  }
  if (capacity < count) {
    capacity = count;
  }
  InterleavedTrack **tracks = static_cast<InterleavedTrack **>(std::realloc(
      anim->InterleavedTracks,
      static_cast<size_t>(capacity) * sizeof(InterleavedTrack *)));
  if (tracks == nullptr) {
    return false;
  }
  for (uint32_t i = anim->InterleavedTrackCapacity; i < capacity; ++i) {
    tracks[i] = nullptr;
  }
  anim->InterleavedTracks = tracks;
  anim->InterleavedTrackCapacity = capacity;
  anim->InterleavedTrackCount = count;
  return true;
}

/** @brief Stores an interleaved track at the given index, releasing any previous.
 *  @param anim Animation object.
 *  @param index Track index (channelId-1).
 *  @param track Interleaved track to store (ownership transferred).
 *  @return true on success, false if index is out of range.
 */
bool AnimationSetInterleavedTrack(Animation *anim, uint32_t index,
                                   InterleavedTrack *track) {
  if (index >= anim->InterleavedTrackCount) {
    return false;
  }
  InterleavedTrackRelease(anim->InterleavedTracks[index]);
  anim->InterleavedTracks[index] = track;
  return true;
}

/** @brief Ensures the file-order split-track vector can hold at least @p count slots.
 *  @param anim Animation object.
 *  @param count Minimum required slot count.
 *  @return true on success, false on OOM.
 */
bool AnimationEnsureFileOrderTracks(Animation *anim, uint32_t count) {
  if (count <= anim->FileOrderCapacity) {
    if (count > anim->FileOrderCount) {
      anim->FileOrderCount = count;
    }
    return true;
  }
  uint32_t capacity = anim->FileOrderCapacity;
  if (capacity == 0) {
    capacity = 8;
  } else {
    capacity *= 2;
  }
  if (capacity < count) {
    capacity = count;
  }
  SplitTrack **tracks = static_cast<SplitTrack **>(
      std::realloc(anim->FileOrderTracks,
                   static_cast<size_t>(capacity) * sizeof(SplitTrack *)));
  if (tracks == nullptr) {
    return false;
  }
  for (uint32_t i = anim->FileOrderCapacity; i < capacity; ++i) {
    tracks[i] = nullptr;
  }
  anim->FileOrderTracks = tracks;
  anim->FileOrderCapacity = capacity;
  anim->FileOrderCount = count;
  return true;
}

/** @brief Stores a file-order split track at the given index.
 *  @param anim Animation object.
 *  @param index File-order track index.
 *  @param track Split track pointer (non-owning share).
 *  @return true on success, false if index is out of range.
 */
bool AnimationSetFileOrderTrack(Animation *anim, uint32_t index, SplitTrack *track) {
  if (index >= anim->FileOrderCount) {
    return false;
  }
  anim->FileOrderTracks[index] = track;
  return true;
}

/** @brief Ensures the file-order interleaved-track vector can hold at least @p count slots.
 *  @param anim Animation object.
 *  @param count Minimum required slot count.
 *  @return true on success, false on OOM.
 */
bool AnimationEnsureFileOrderInterleavedTracks(Animation *anim, uint32_t count) {
  if (count <= anim->FileOrderInterleavedCapacity) {
    if (count > anim->FileOrderInterleavedCount) anim->FileOrderInterleavedCount = count;
    return true;
  }
  uint32_t capacity = anim->FileOrderInterleavedCapacity;
  if (capacity == 0) capacity = 8; else capacity *= 2;
  if (capacity < count) capacity = count;
  InterleavedTrack **tracks = static_cast<InterleavedTrack **>(std::realloc(
      anim->FileOrderInterleavedTracks,
      static_cast<size_t>(capacity) * sizeof(InterleavedTrack *)));
  if (tracks == nullptr) return false;
  for (uint32_t i = anim->FileOrderInterleavedCapacity; i < capacity; ++i) tracks[i]=nullptr;
  anim->FileOrderInterleavedTracks = tracks;
  anim->FileOrderInterleavedCapacity = capacity;
  anim->FileOrderInterleavedCount = count;
  return true;
}

/** @brief Stores a file-order interleaved track at the given index.
 *  @param anim Animation object.
 *  @param index File-order track index.
 *  @param track Interleaved track pointer (non-owning share).
 *  @return true on success, false if index is out of range.
 */
bool AnimationSetFileOrderInterleavedTrack(Animation *anim, uint32_t index,
                                           InterleavedTrack *track) {
  if (index >= anim->FileOrderInterleavedCount) return false;
  anim->FileOrderInterleavedTracks[index] = track;
  return true;
}

} // namespace granny
