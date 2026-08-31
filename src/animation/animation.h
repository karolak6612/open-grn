/**
 * @file animation.h
 * @brief Animation object and track-group management.
 *
 * Defines the Animation struct that holds animation data loaded from
 * .grn files, including track groups, bone names, and per-bone tracks.
 */
#ifndef GRANNY_RUNTIME_ANIMATION_H
#define GRANNY_RUNTIME_ANIMATION_H

#include <cstdint>

#include "granny_string.h"

#pragma pack(push, 4)

namespace granny {

struct SplitTrack;
struct InterleavedTrack;

/**
 * @brief Animation data object containing track groups and bone tracks.
 *
 * Registered for animation handles. Contains file-info strings,
 * track-group slots, group names, and per-bone split/interleaved tracks.
 */
struct Animation {
  GrannyString *Name;        ///< Animation name string.
  GrannyString *FileName;    ///< Source file name string.
  GrannyString *ExtendedName;///< Extended name string.
  uint8_t Pad0C[0x10 - 0x0C];
  uint32_t GroupCount;       ///< Number of active track-group slots.
  uint32_t GroupCapacity;    ///< Allocated track-group slot capacity.
  uint8_t *Groups;           ///< Raw track-group slot array (0x50 bytes each).
  uint32_t NameCount;        ///< Number of active group names.
  uint32_t NameCapacity;     ///< Allocated group name capacity.
  GrannyString **Names;      ///< Array of retained group name strings.
  double Duration;           ///< Maximum animation duration.
  float ToolPosition[3];     ///< Tool coordinate system position (zeros).
  float ToolMatrix[9];       ///< Tool coordinate system matrix (identity).
  uint32_t TrackCount;       ///< Number of active split tracks.
  uint32_t TrackCapacity;    ///< Allocated split track capacity.
  SplitTrack **Tracks;       ///< Per-bone split tracks (channelId-1 indexed).
  uint32_t InterleavedTrackCount;    ///< Number of active interleaved tracks.
  uint32_t InterleavedTrackCapacity; ///< Allocated interleaved track capacity.
  InterleavedTrack **InterleavedTracks; ///< Per-bone interleaved tracks.
  uint32_t FileOrderCount;            ///< File-order split track count.
  uint32_t FileOrderCapacity;         ///< File-order split track capacity.
  SplitTrack **FileOrderTracks;       ///< File-order split track pointers.
  uint32_t FileOrderInterleavedCount; ///< File-order interleaved track count.
  uint32_t FileOrderInterleavedCapacity; ///< File-order interleaved capacity.
  InterleavedTrack **FileOrderInterleavedTracks; ///< File-order interleaved tracks.
};

/**
 * @brief Creates a zero-initialized animation object.
 * @return Pointer to new animation, or nullptr on OOM.
 */
Animation *AnimationCreate();

/**
 * @brief Releases an animation and all owned resources.
 * @param anim Animation to release (safe to pass nullptr).
 */
void AnimationRelease(Animation *anim);

/**
 * @brief Ensures the track-group vector can hold at least @p count slots.
 * @param anim Animation object.
 * @param count Minimum required slot count.
 * @return true on success, false on OOM.
 */
bool AnimationEnsureGroups(Animation *anim, uint32_t count);

/**
 * @brief Ensures the group-name vector can hold at least @p count strings.
 * @param anim Animation object.
 * @param count Minimum required name count.
 * @return true on success, false on OOM.
 */
bool AnimationEnsureNames(Animation *anim, uint32_t count);

/**
 * @brief Stores a retained name at the given group-name index.
 * @param anim Animation object.
 * @param index Group name index.
 * @param name New name string (ownership transferred).
 * @return true on success, false if index is out of range.
 */
bool AnimationSetGroupName(Animation *anim, uint32_t index,
                           GrannyString *name);

/**
 * @brief Updates the animation duration if @p duration is larger.
 * @param anim Animation object.
 * @param duration Duration value to compare against current.
 */
void AnimationUpdateDuration(Animation *anim, double duration);

/**
 * @brief Ensures the split-track vector can hold at least @p count slots.
 * @param anim Animation object.
 * @param count Minimum required slot count.
 * @return true on success, false on OOM.
 */
bool AnimationEnsureTracks(Animation *anim, uint32_t count);

/**
 * @brief Stores a split track at the given index, releasing any previous.
 * @param anim Animation object.
 * @param index Track index (channelId-1).
 * @param track Split track to store (ownership transferred).
 * @return true on success, false if index is out of range.
 */
bool AnimationSetTrack(Animation *anim, uint32_t index, SplitTrack *track);

/**
 * @brief Ensures the interleaved-track vector can hold at least @p count slots.
 * @param anim Animation object.
 * @param count Minimum required slot count.
 * @return true on success, false on OOM.
 */
bool AnimationEnsureInterleavedTracks(Animation *anim, uint32_t count);

/**
 * @brief Stores an interleaved track at the given index, releasing any previous.
 * @param anim Animation object.
 * @param index Track index (channelId-1).
 * @param track Interleaved track to store (ownership transferred).
 * @return true on success, false if index is out of range.
 */
bool AnimationSetInterleavedTrack(Animation *anim, uint32_t index,
                                   InterleavedTrack *track);

/**
 * @brief Ensures the file-order split-track vector can hold at least @p count slots.
 * @param anim Animation object.
 * @param count Minimum required slot count.
 * @return true on success, false on OOM.
 */
bool AnimationEnsureFileOrderTracks(Animation *anim, uint32_t count);

/**
 * @brief Stores a file-order split track at the given index.
 * @param anim Animation object.
 * @param index File-order track index.
 * @param track Split track pointer (non-owning share).
 * @return true on success, false if index is out of range.
 */
bool AnimationSetFileOrderTrack(Animation *anim, uint32_t index,
                                SplitTrack *track);

/**
 * @brief Ensures the file-order interleaved-track vector can hold at least @p count slots.
 * @param anim Animation object.
 * @param count Minimum required slot count.
 * @return true on success, false on OOM.
 */
bool AnimationEnsureFileOrderInterleavedTracks(Animation *anim, uint32_t count);

/**
 * @brief Stores a file-order interleaved track at the given index.
 * @param anim Animation object.
 * @param index File-order track index.
 * @param track Interleaved track pointer (non-owning share).
 * @return true on success, false if index is out of range.
 */
bool AnimationSetFileOrderInterleavedTrack(Animation *anim, uint32_t index,
                                           InterleavedTrack *track);

} // namespace granny

#pragma pack(pop)

#endif /* GRANNY_RUNTIME_ANIMATION_H */
