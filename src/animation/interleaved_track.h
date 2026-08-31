/**
 * @file interleaved_track.h
 * @brief Interleaved-format per-bone animation track.
 *
 * The interleaved track stores keyframes as fixed-size frames with
 * embedded time, position, quaternion, and scale-shear data. Sampling
 * uses step/nearest-forward lookup (lower_bound), not interpolation.
 */
#ifndef GRANNY_RUNTIME_INTERLEAVED_TRACK_H
#define GRANNY_RUNTIME_INTERLEAVED_TRACK_H

#include <cstddef>
#include <cstdint>

namespace granny {

/**
 * @brief Interleaved animation track with fixed-size frames.
 *
 * Each frame is 0x44 bytes: {time f32, position Vec3, quaternion xyzw,
 * scaleShear row-major 3x3}. FrameData is a flat byte array of
 * FrameCount * 0x44 bytes.
 */
struct InterleavedTrack {
  uint32_t FrameCount; ///< Number of animation frames.
  uint8_t *FrameData;  ///< Raw frame data (FrameCount * 0x44 bytes).
};

/**
 * @brief Creates an interleaved track from a record.
 * @param record Pointer to the record data (offset 0 = channelId).
 * @param record_size Size of the record payload for bounds checking.
 * @return Newly allocated track, or nullptr on OOM.
 */
InterleavedTrack *InterleavedTrackCreate(const uint8_t *record,
                                         size_t record_size);

/**
 * @brief Releases an interleaved track and its allocated memory.
 * @param track Track to release (nullptr-safe).
 */
void InterleavedTrackRelease(InterleavedTrack *track);

/**
 * @brief Applies a coordinate-system transform to all frames in-place.
 * @param track Track whose frames to transform.
 * @param position Position component of the transform.
 * @param matrix Rotation/scale matrix component of the transform.
 * @param inv Precomputed inverse of the matrix component.
 */
void InterleavedTrackTransform(InterleavedTrack *track,
                               const float position[3], const float matrix[9],
                               const float inv[9]);

/**
 * @brief Returns the duration of the track.
 * @param track Track to query.
 * @return The last frame's time, or 0 for an empty track.
 */
double InterleavedTrackGetDuration(const InterleavedTrack *track);

/**
 * @brief Samples the track at a given time using step lookup.
 * @param track Track to sample.
 * @param t Query time.
 * @param out Output buffer for 16 floats: {position[3], quaternion[4], scaleShear[9]}.
 * @return True if a frame was copied to out, false for empty track.
 */
bool InterleavedTrackSample(const InterleavedTrack *track, double t,
                            float *out);

} // namespace granny

#endif /* GRANNY_RUNTIME_INTERLEAVED_TRACK_H */
