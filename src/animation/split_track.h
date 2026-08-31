/**
 * @file split_track.h
 * @brief Split-channel per-bone animation track object.
 *
 * The split-channel track stores position, quaternion, and scale-shear
 * components as separate padded arrays with shared time arrays, enabling
 * efficient bracket-search and weighted-blend sampling at different
 * interpolation orders (copy/linear/quadratic/cubic).
 */
#ifndef GRANNY_RUNTIME_SPLIT_TRACK_H
#define GRANNY_RUNTIME_SPLIT_TRACK_H

#include <cstddef>
#include <cstdint>

#pragma pack(push, 4)

namespace granny {

/**
 * @brief Shared time array for a track component group.
 *
 * Contains `Count` time values: 3 extrapolated leading entries,
 * real samples, then 2 duplicated trailing entries for bracket-search padding.
 */
struct SplitTrackTimes {
  uint32_t Count; ///< Number of time entries (including padding).
  float *Times;   ///< Pointer to the padded time array.
};

/**
 * @brief Split-channel per-bone animation track.
 *
 * Stores position (stride 3), quaternion (stride 4), and scale-shear
 * (stride 9) components as separate padded value arrays, each with its
 * own time array, interpolation mode, and time-array selector.
 */
struct SplitTrack {
  void *VTable;                 ///< Virtual table pointer.
  SplitTrackTimes Times[3];     ///< Three shared time arrays.
  uint32_t PositionMode;        ///< Interpolation mode (0=copy, 1=linear, 2=quadratic, 3=cubic).
  uint32_t PositionSelector;    ///< Index into Times[] for position sampling.
  uint32_t PositionValueCount;  ///< Padded position value count.
  float *PositionValues;        ///< Padded position values (stride 3).
  uint32_t QuaternionMode;      ///< Interpolation mode for quaternion.
  uint32_t QuaternionSelector;  ///< Index into Times[] for quaternion sampling.
  uint32_t QuaternionValueCount; ///< Padded quaternion value count.
  float *QuaternionValues;      ///< Padded quaternion values (stride 4).
  uint32_t ScaleShearMode;      ///< Interpolation mode for scale-shear.
  uint32_t ScaleShearSelector;  ///< Index into Times[] for scale-shear sampling.
  uint32_t ScaleShearValueCount; ///< Padded scale-shear value count.
  float *ScaleShearValues;      ///< Padded scale-shear values (stride 9).
};

static_assert(sizeof(SplitTrack) == 0x4C, "SplitTrack is 0x4C bytes");
static_assert(offsetof(SplitTrack, Times) == 0x04, "Times at +0x04");
static_assert(offsetof(SplitTrack, PositionMode) == 0x1C, "PositionMode at +0x1C");
static_assert(offsetof(SplitTrack, PositionSelector) == 0x20, "PositionSelector at +0x20");
static_assert(offsetof(SplitTrack, PositionValueCount) == 0x24, "PositionValueCount at +0x24");
static_assert(offsetof(SplitTrack, PositionValues) == 0x28, "PositionValues at +0x28");
static_assert(offsetof(SplitTrack, QuaternionMode) == 0x2C, "QuaternionMode at +0x2C");
static_assert(offsetof(SplitTrack, QuaternionSelector) == 0x30, "QuaternionSelector at +0x30");
static_assert(offsetof(SplitTrack, QuaternionValueCount) == 0x34, "QuaternionValueCount at +0x34");
static_assert(offsetof(SplitTrack, QuaternionValues) == 0x38, "QuaternionValues at +0x38");
static_assert(offsetof(SplitTrack, ScaleShearMode) == 0x3C, "ScaleShearMode at +0x3C");
static_assert(offsetof(SplitTrack, ScaleShearSelector) == 0x40, "ScaleShearSelector at +0x40");
static_assert(offsetof(SplitTrack, ScaleShearValueCount) == 0x44, "ScaleShearValueCount at +0x44");
static_assert(offsetof(SplitTrack, ScaleShearValues) == 0x48, "ScaleShearValues at +0x48");

/**
 * @brief Creates a split-track from a SPLIT-format record.
 * @param record Pointer to the record data (offset 0 = channelId).
 * @param record_size Size of the record payload for bounds checking.
 * @return Newly allocated track, or nullptr on OOM/malformed data.
 */
SplitTrack *SplitTrackCreate(const uint8_t *record, size_t record_size);

/**
 * @brief Releases a split-track and its allocated memory.
 * @param track Track to release (nullptr-safe).
 */
void SplitTrackRelease(SplitTrack *track);

/**
 * @brief Applies a coordinate-system transform to all keyframes in-place.
 * @param track Track whose keyframes to transform.
 * @param position Position component of the transform.
 * @param matrix Rotation/scale matrix component of the transform.
 * @param inv Precomputed inverse of the matrix component.
 */
void SplitTrackTransform(SplitTrack *track, const float position[3],
                         const float matrix[9], const float inv[9]);

/**
 * @brief Returns the duration of the track.
 * @param track Track to query.
 * @return The last real time in the position channel, or 0 for an empty track.
 */
double SplitTrackGetDuration(const SplitTrack *track);

/**
 * @brief Samples the track at a given time.
 * @param track Track to sample.
 * @param t Query time.
 * @param out Output buffer for 16 floats: {position[3], quaternion[4], scaleShear[9]}.
 * @return True if at least one component was written.
 */
bool SplitTrackSample(const SplitTrack *track, double t, float *out);

} // namespace granny

#pragma pack(pop)

#endif /* GRANNY_RUNTIME_SPLIT_TRACK_H */
