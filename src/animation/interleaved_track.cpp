/**
 * @file interleaved_track.cpp
 * @brief Interleaved-track implementation for step-sampled animation.
 *
 * Construction parses a SPLIT-record with format-flag 0 into a flat
 * frame array. Sampling returns the first frame whose time >= query
 * time (step/nearest-forward lookup).
 */
#include "interleaved_track.h"

#include "transform_math.h"

#include <cstdlib>
#include <cstring>

namespace granny {

namespace {
constexpr size_t kFrameSize = 0x44;      ///< Frame size: time + pos + quat + mat.
constexpr size_t kFrameHeaderSkip = 0x0C; ///< Header: channelId + unknown + formatFlag.
} // namespace

/**
 * @brief Creates an interleaved track from a binary record.
 *
 * Parses the record header and copies fixed-size frames (time + position +
 * quaternion + scale-shear) into a flat byte array.
 *
 * @param record Pointer to the interleaved track binary record.
 * @param record_size Size of the record payload in bytes.
 * @return Newly allocated InterleavedTrack, or nullptr on invalid input or OOM.
 */
InterleavedTrack *InterleavedTrackCreate(const uint8_t *record,
                                         size_t record_size) {
  if (record == nullptr || record_size < kFrameHeaderSkip) {
    return nullptr;
  }
  const size_t payload_size = record_size - kFrameHeaderSkip;
  const uint32_t frame_count =
      static_cast<uint32_t>(payload_size / kFrameSize);
  InterleavedTrack *track = static_cast<InterleavedTrack *>(
      std::malloc(sizeof(InterleavedTrack)));
  if (track == nullptr) {
    return nullptr;
  }
  track->FrameCount = frame_count;
  track->FrameData = nullptr;
  if (frame_count != 0) {
    track->FrameData = static_cast<uint8_t *>(
        std::malloc(static_cast<size_t>(frame_count) * kFrameSize));
    if (track->FrameData == nullptr) {
      std::free(track);
      return nullptr;
    }
    std::memcpy(track->FrameData, record + kFrameHeaderSkip,
               static_cast<size_t>(frame_count) * kFrameSize);
  }
  return track;
}

/**
 * @brief Releases an interleaved track and all allocated memory.
 *
 * Safe to call with nullptr. The caller must not use the track
 * pointer after this call.
 *
 * @param track Interleaved track to release, or nullptr.
 */
void InterleavedTrackRelease(InterleavedTrack *track) {
  if (track == nullptr) {
    return;
  }
  std::free(track->FrameData);
  std::free(track);
}

/**
 * @brief Returns the duration of the interleaved track.
 *
 * Duration is the timestamp of the last frame. Returns 0 for an
 * empty or null track.
 *
 * @param track Interleaved track to query.
 * @return Duration in seconds, or 0 if empty/null.
 */
double InterleavedTrackGetDuration(const InterleavedTrack *track) {
  if (track == nullptr || track->FrameCount == 0) {
    return 0.0;
  }
  const uint8_t *last =
      track->FrameData + static_cast<size_t>(track->FrameCount - 1) * kFrameSize;
  float time;
  std::memcpy(&time, last, sizeof(time));
  return static_cast<double>(time);
}

/**
 * @brief Samples the interleaved track at a given time using step lookup.
 *
 * Returns the first frame whose time is >= the query time. If no such
 * frame exists, the last frame is returned.
 *
 * @param track Interleaved track to sample.
 * @param t Query time.
 * @param out Output buffer for 16 floats: {position[3], quaternion[4], scaleShear[9]}.
 * @return True if a frame was copied to out, false for an empty track.
 */
bool InterleavedTrackSample(const InterleavedTrack *track, double t,
                            float *out) {
  if (track == nullptr || track->FrameCount == 0) {
    return false;
  }
  uint32_t index = 0;
  const uint8_t *frame = track->FrameData;
  while (index < track->FrameCount) {
    float time;
    std::memcpy(&time, frame, sizeof(time));
    if (static_cast<float>(t) <= time) {
      break;
    }
    ++index;
    frame += kFrameSize;
  }
  if (index == track->FrameCount) {
    index = track->FrameCount - 1;
  }
  const uint8_t *selected = track->FrameData + static_cast<size_t>(index) * kFrameSize;
  std::memcpy(out, selected + 0x04, 3 * sizeof(float));      // position
  std::memcpy(out + 3, selected + 0x10, 4 * sizeof(float));  // quaternion
  std::memcpy(out + 7, selected + 0x20, 9 * sizeof(float));  // scaleShear
  return true;
}

/**
 * @brief Applies a coordinate-system transform to all frames in-place.
 *
 * Each frame's position, quaternion, and scale-shear are composed
 * with the provided SRT transform via ComposeLocalSRT.
 *
 * @param track Interleaved track whose frames to transform (nullptr-safe).
 * @param position Translation component of the transform.
 * @param matrix Rotation/scale matrix component (row-major 3x3).
 * @param inv Precomputed inverse of the matrix component.
 */
void InterleavedTrackTransform(InterleavedTrack *track,
                               const float position[3], const float matrix[9],
                               const float inv[9]) {
  if (track == nullptr || track->FrameData == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < track->FrameCount; ++i) {
    uint8_t *frame = track->FrameData + static_cast<size_t>(i) * kFrameSize;
    ComposeLocalSRT(reinterpret_cast<float *>(frame + 0x04),
                    reinterpret_cast<float *>(frame + 0x10),
                    reinterpret_cast<float *>(frame + 0x20),
                    position, matrix, inv);
  }
}

} // namespace granny
