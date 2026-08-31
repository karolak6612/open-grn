/**
 * @file split_track.cpp
 * @brief Split-track implementation for keyframe animation sampling.
 *
 * Construction parses a SPLIT-format record into padded time/value arrays.
 * Sampling uses bracket-search with weighted blending at the track's
 * interpolation order (copy/linear/quadratic/cubic).
 */
#include "split_track.h"

#include "transform_math.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace granny {

namespace {

constexpr uint32_t kMaxKeyCount = 1000000u;
constexpr uint32_t kPrefixPad = 3;
constexpr uint32_t kSuffixPad = 2;

/**
 * @brief Computes linear interpolation weights for two bracketing keyframes.
 * @param t0 Time of the earlier keyframe.
 * @param t1 Time of the later keyframe.
 * @param t Query time.
 * @param w0 Output weight for the earlier keyframe.
 * @param w1 Output weight for the later keyframe.
 */
void WeightsLinear(float t0, float t1, float t, float &w0, float &w1) {
  float f = (t - t0) / (t1 - t0);
  w1 = f;
  w0 = 1.0f - f;
}

/**
 * @brief Computes quadratic interpolation weights for three bracketing keyframes.
 * @param t0 Time of the first keyframe.
 * @param t1 Time of the second keyframe.
 * @param t2 Time of the third keyframe.
 * @param t3 Extrapolated time for the third weight.
 * @param t Query time.
 * @param w0 Output weight for the first keyframe.
 * @param w1 Output weight for the second keyframe.
 * @param w2 Output weight for the third keyframe.
 */
void WeightsQuadratic(float t0, float t1, float t2, float t3, float t,
                       float &w0, float &w1, float &w2) {
  float f1 = (t - t1) / (t2 - t1);
  float f2 = (t - t0) / (t2 - t0);
  float g = (f2 + f1) - f2 * f1;
  float h = ((t - t1) / (t3 - t1)) * f1;
  w2 = h;
  w1 = g - h;
  w0 = 1.0f - g;
}

/**
 * @brief Computes cubic interpolation weights for four bracketing keyframes.
 * @param t0 Time of the first keyframe.
 * @param t1 Time of the second keyframe.
 * @param t2 Time of the third keyframe.
 * @param t3 Time of the fourth keyframe.
 * @param t4 Extrapolated time for the fourth weight.
 * @param t5 Extrapolated time for the fifth weight.
 * @param t Query time.
 * @param w0 Output weight for the first keyframe.
 * @param w1 Output weight for the second keyframe.
 * @param w2 Output weight for the third keyframe.
 * @param w3 Output weight for the fourth keyframe.
 */
void WeightsCubic(float t0, float t1, float t2, float t3, float t4, float t5,
                   float t, float &w0, float &w1, float &w2, float &w3) {
  float c2 = (t - t2) / (t3 - t2);
  float c1 = (t - t1) / (t3 - t1);
  float c3 = (t - t2) / (t4 - t2);
  float c0 = (t - t0) / (t3 - t0);
  float c1b = (t - t1) / (t4 - t1);
  float c4 = (t - t2) / (t5 - t2);
  float g = (1.0f - c1) * (1.0f - c2);
  float h = c3 * c2;
  w0 = (1.0f - c0) * g;
  float m = (1.0f - c3) * c2 + (1.0f - c2) * c1;
  w1 = g * c0 + (1.0f - c1b) * m;
  w2 = m * c1b + (1.0f - c4) * h;
  w3 = h * c4;
}

/**
 * @brief Finds the bracket index for a query time in a padded time array.
 * @param times Padded time array (3 leading, N real, 2 trailing entries).
 * @param count Total padded count.
 * @param t Query time.
 * @return Index of the first time entry >= t.
 */
uint32_t FindBracketIndex(const float *times, uint32_t count, double t) {
  uint32_t idx = kPrefixPad;
  if (count <= kPrefixPad) {
    return idx;
  }
  uint32_t bound = count - kPrefixPad;
  if (kPrefixPad < bound) {
    // Binary search for the first keyframe time >= t in [kPrefixPad, bound).
    const float tf = static_cast<float>(t);
    uint32_t lo = kPrefixPad;
    uint32_t hi = bound;
    while (lo < hi) {
      const uint32_t mid = lo + ((hi - lo) >> 1);
      if (times[mid] < tf) {
        lo = mid + 1;
      } else {
        hi = mid;
      }
    }
    idx = lo;
  }
  return idx;
}

/**
 * @brief Samples a single component (position/quaternion/scale-shear).
 * @param mode Interpolation mode (0=copy, 1=linear, 2=quadratic, 3=cubic).
 * @param times Padded time array.
 * @param timeCount Total padded time count.
 * @param values Padded value array.
 * @param t Query time.
 * @param stride Number of floats per value.
 * @param out Output buffer (stride floats).
 */
void SampleComponent(uint32_t mode, const float *times, uint32_t timeCount,
                      const float *values, double t, uint32_t stride,
                      float *out) {
  uint32_t idx = FindBracketIndex(times, timeCount, t);
  const float *tp = times + idx;
  const float *vp = values + static_cast<size_t>(idx) * stride;

  if (stride == 4) {
    switch (mode) {
    case 0: {
      for (uint32_t i = 0; i < 4; ++i) {
        out[i] = vp[i];
      }
      return;
    }
    case 1: {
      float w0, w1;
      WeightsLinear(tp[-1], tp[0], static_cast<float>(t), w0, w1);
      const float *p0 = vp - 4;
      const float *p1 = vp;
      float dot = p0[0]*p1[0] + p0[1]*p1[1] + p0[2]*p1[2] + p0[3]*p1[3];
      float sign = (dot < 0.0f) ? -1.0f : 1.0f;
      for (uint32_t i = 0; i < 4; ++i) {
        out[i] = w1 * p1[i] + (w0 * sign) * p0[i];
      }
      return;
    }
    case 2: {
      float w0, w1, w2;
      WeightsQuadratic(tp[-2], tp[-1], tp[0], tp[1], static_cast<float>(t), w0,
                       w1, w2);
      const float *p0 = vp - 8;
      const float *p1 = vp - 4;
      const float *p2 = vp;
      float d1 = p1[0]*p2[0] + p1[1]*p2[1] + p1[2]*p2[2] + p1[3]*p2[3];
      float s1 = (d1 < 0.0f) ? -1.0f : 1.0f;
      float d0 = p0[0]*p2[0] + p0[1]*p2[1] + p0[2]*p2[2] + p0[3]*p2[3];
      float s0 = (d0 < 0.0f) ? -1.0f : 1.0f;
      for (uint32_t i = 0; i < 4; ++i) {
        out[i] = w2 * p2[i] + (w1 * s1) * p1[i] + (w0 * s0) * p0[i];
      }
      return;
    }
    case 3: {
      float w0, w1, w2, w3;
      WeightsCubic(tp[-3], tp[-2], tp[-1], tp[0], tp[1], tp[2],
                   static_cast<float>(t), w0, w1, w2, w3);
      const float *p0 = vp - 12;
      const float *p1 = vp - 8;
      const float *p2 = vp - 4;
      const float *p3 = vp;
      float d2 = p2[0]*p3[0] + p2[1]*p3[1] + p2[2]*p3[2] + p2[3]*p3[3];
      float s2 = (d2 < 0.0f) ? -1.0f : 1.0f;
      float d1 = p1[0]*p3[0] + p1[1]*p3[1] + p1[2]*p3[2] + p1[3]*p3[3];
      float s1 = (d1 < 0.0f) ? -1.0f : 1.0f;
      float d0 = p0[0]*p3[0] + p0[1]*p3[1] + p0[2]*p3[2] + p0[3]*p3[3];
      float s0 = (d0 < 0.0f) ? -1.0f : 1.0f;
      for (uint32_t i = 0; i < 4; ++i) {
        out[i] = w3 * p3[i] + (w2 * s2) * p2[i] + (w1 * s1) * p1[i] +
                 (w0 * s0) * p0[i];
      }
      return;
    }
    default:
      for (uint32_t i = 0; i < 4; ++i) {
        out[i] = 0.0f;
      }
      return;
    }
  }

  switch (mode) {
  case 0: {
    for (uint32_t i = 0; i < stride; ++i) {
      out[i] = vp[i];
    }
    return;
  }
  case 1: {
    float w0, w1;
    WeightsLinear(tp[-1], tp[0], static_cast<float>(t), w0, w1);
    for (uint32_t i = 0; i < stride; ++i) {
      out[i] = w1 * vp[i] + w0 * vp[i - static_cast<ptrdiff_t>(stride)];
    }
    return;
  }
  case 2: {
    float w0, w1, w2;
    WeightsQuadratic(tp[-2], tp[-1], tp[0], tp[1], static_cast<float>(t), w0,
                      w1, w2);
    for (uint32_t i = 0; i < stride; ++i) {
      ptrdiff_t s = static_cast<ptrdiff_t>(stride);
      out[i] = w2 * vp[i] + w1 * vp[i - s] + w0 * vp[i - 2 * s];
    }
    return;
  }
  case 3: {
    float w0, w1, w2, w3;
    WeightsCubic(tp[-3], tp[-2], tp[-1], tp[0], tp[1], tp[2],
                 static_cast<float>(t), w0, w1, w2, w3);
    for (uint32_t i = 0; i < stride; ++i) {
      ptrdiff_t s = static_cast<ptrdiff_t>(stride);
      out[i] = w3 * vp[i] + w2 * vp[i - s] + w1 * vp[i - 2 * s] +
               w0 * vp[i - 3 * s];
    }
    return;
  }
  default:
    for (uint32_t i = 0; i < stride; ++i) {
      out[i] = 0.0f;
    }
    return;
  }
}

/**
 * @brief Builds a padded time array with extrapolated leading and duplicated trailing entries.
 * @param src Source time data pointer.
 * @param n Number of real time samples.
 * @param pair Output SplitTrackTimes structure.
 * @return True on success, false on allocation failure.
 */
bool BuildTimesPair(const uint8_t *src, uint32_t n, SplitTrackTimes &pair) {
  if (n == 0) {
    pair.Count = 0;
    pair.Times = nullptr;
    return true;
  }
  uint32_t padded = n + kPrefixPad + kSuffixPad;
  float *buf = static_cast<float *>(std::malloc(sizeof(float) * padded));
  if (buf == nullptr) {
    return false;
  }
  std::memcpy(buf + kPrefixPad, src, static_cast<size_t>(n) * 4);
  float t0 = buf[kPrefixPad];
  buf[2] = t0 - 1.0f;
  float t0m2 = buf[2] - 1.0f;
  buf[1] = t0m2;
  buf[0] = t0m2 - 1.0f;
  float last = buf[kPrefixPad + n - 1];
  buf[kPrefixPad + n] = last;
  buf[kPrefixPad + n + 1] = last;
  pair.Count = padded;
  pair.Times = buf;
  return true;
}

/**
 * @brief Builds a padded value array with duplicated leading/trailing entries.
 * @param src Source value data pointer.
 * @param n Number of real value samples.
 * @param stride Number of floats per value.
 * @param outCount Output total padded count.
 * @param outValues Output allocated value array.
 * @return True on success, false on allocation failure.
 */
bool BuildValues(const uint8_t *src, uint32_t n, uint32_t stride,
                  uint32_t &outCount, float *&outValues) {
  if (n == 0) {
    outCount = 0;
    outValues = nullptr;
    return true;
  }
  uint32_t padded = n + kPrefixPad + kSuffixPad;
  float *buf = static_cast<float *>(
      std::malloc(sizeof(float) * static_cast<size_t>(padded) * stride));
  if (buf == nullptr) {
    return false;
  }
  std::memcpy(buf + static_cast<size_t>(kPrefixPad) * stride, src,
              static_cast<size_t>(n) * stride * 4);

  if (stride == 4 && n > 1) {
    for (uint32_t i = 1; i < n; ++i) {
      float *prev = buf + static_cast<size_t>(kPrefixPad + i - 1) * 4;
      float *cur = buf + static_cast<size_t>(kPrefixPad + i) * 4;
      float dot = prev[0] * cur[0] + prev[1] * cur[1] + prev[2] * cur[2] + prev[3] * cur[3];
      if (dot < 0.0f) {
        cur[0] = -cur[0];
        cur[1] = -cur[1];
        cur[2] = -cur[2];
        cur[3] = -cur[3];
      }
    }
  }

  const float *first = buf + static_cast<size_t>(kPrefixPad) * stride;
  for (uint32_t p = 0; p < kPrefixPad; ++p) {
    std::memcpy(buf + static_cast<size_t>(p) * stride, first, stride * 4);
  }
  const float *lastSample =
      buf + static_cast<size_t>(kPrefixPad + n - 1) * stride;
  for (uint32_t p = 0; p < kSuffixPad; ++p) {
    std::memcpy(buf + static_cast<size_t>(kPrefixPad + n + p) * stride,
                lastSample, stride * 4);
  }
  outCount = padded;
  outValues = buf;
  return true;
}

} // namespace

/**
 * @brief Creates a split track from a binary record.
 *
 * Parses the 0x34-byte header (interpolation modes, key counts, selectors)
 * followed by padded time arrays and value data for position, quaternion,
 * and scale-shear channels.
 *
 * @param record Pointer to the split track binary record.
 * @param record_size Size of the record payload in bytes.
 * @return Newly allocated SplitTrack, or nullptr on invalid input or OOM.
 */
SplitTrack *SplitTrackCreate(const uint8_t *record, size_t record_size) {
  if (record == nullptr || record_size < 0x34) {
    return nullptr;
  }
  uint32_t posMode, quatMode, scaleMode;
  uint32_t tc, rc, sc;
  uint32_t posSel, quatSel, scaleSel;
  std::memcpy(&posMode, record + 0x0C, 4);
  std::memcpy(&quatMode, record + 0x10, 4);
  std::memcpy(&scaleMode, record + 0x14, 4);
  std::memcpy(&tc, record + 0x18, 4);
  std::memcpy(&rc, record + 0x1C, 4);
  std::memcpy(&sc, record + 0x20, 4);
  std::memcpy(&posSel, record + 0x24, 4);
  std::memcpy(&quatSel, record + 0x28, 4);
  std::memcpy(&scaleSel, record + 0x2C, 4);

  if (tc > kMaxKeyCount || rc > kMaxKeyCount || sc > kMaxKeyCount) {
    return nullptr;
  }
  if (posSel > 2 || quatSel > 2 || scaleSel > 2) {
    return nullptr;
  }

  const size_t timesBytes = (static_cast<size_t>(tc) + rc + sc) * 4;
  const size_t translationBytes = static_cast<size_t>(tc) * 12;
  const size_t rotationBytes = static_cast<size_t>(rc) * 16;
  const size_t scaleBytes = static_cast<size_t>(sc) * 36;
  if (record_size < 0x34 ||
      record_size - 0x34 < timesBytes + translationBytes + rotationBytes +
                                scaleBytes) {
    return nullptr;
  }

  const uint8_t *timesBase = record + 0x34;
  const uint8_t *translationBase = timesBase + timesBytes;

  SplitTrack *track =
      static_cast<SplitTrack *>(std::calloc(1, sizeof(SplitTrack)));
  if (track == nullptr) {
    return nullptr;
  }

  track->PositionMode = posMode;
  track->PositionSelector = posSel;
  track->QuaternionMode = quatMode;
  track->QuaternionSelector = quatSel;
  track->ScaleShearMode = scaleMode;
  track->ScaleShearSelector = scaleSel;

  const uint32_t counts[3] = {tc, rc, sc};
  const uint8_t *cursor = timesBase;
  for (int i = 0; i < 3; ++i) {
    if (!BuildTimesPair(cursor, counts[i], track->Times[i])) {
      SplitTrackRelease(track);
      return nullptr;
    }
    cursor += static_cast<size_t>(counts[i]) * 4;
  }

  const uint32_t posCount = counts[posSel];
  const uint32_t quatCount = counts[quatSel];
  const uint8_t *posSrc = translationBase;
  const uint8_t *quatSrc = translationBase + static_cast<size_t>(posCount) * 12;
  const uint8_t *scaleSrc =
      quatSrc + static_cast<size_t>(quatCount) * 16;

  if (!BuildValues(posSrc, tc, 3, track->PositionValueCount,
                    track->PositionValues) ||
      !BuildValues(quatSrc, rc, 4, track->QuaternionValueCount,
                    track->QuaternionValues) ||
      !BuildValues(scaleSrc, sc, 9, track->ScaleShearValueCount,
                    track->ScaleShearValues)) {
    SplitTrackRelease(track);
    return nullptr;
  }

  return track;
}

/**
 * @brief Releases a split track and all allocated memory.
 * @param track Split track to release (nullptr-safe).
 */
void SplitTrackRelease(SplitTrack *track) {
  if (track == nullptr) {
    return;
  }
  std::free(track->Times[0].Times);
  std::free(track->Times[1].Times);
  std::free(track->Times[2].Times);
  std::free(track->PositionValues);
  std::free(track->QuaternionValues);
  std::free(track->ScaleShearValues);
  std::free(track);
}

/**
 * @brief Returns the duration of the track.
 * @param track Split track to query.
 * @return The last position keyframe's time, or 0.0 for an empty track.
 */
double SplitTrackGetDuration(const SplitTrack *track) {
  const SplitTrackTimes &pair = track->Times[0];
  if (pair.Count <= kPrefixPad) {
    return 0.0;
  }
  return static_cast<double>(pair.Times[pair.Count - 1 - kSuffixPad]);
}

/**
 * @brief Samples the track at a given time using weighted interpolation.
 *
 * Outputs 16 floats: position[3], quaternion[4] (normalized), and
 * scaleShear[9] (row-major 3x3 identity on missing channels).
 *
 * @param track Split track to sample.
 * @param t Query time.
 * @param out Output buffer for 16 floats.
 * @return True if any channel was sampled, false for an empty track.
 */
bool SplitTrackSample(const SplitTrack *track, double t, float *out) {
  bool wrote = false;

  const SplitTrackTimes &posTimes = track->Times[track->PositionSelector];
  if (posTimes.Count != 0 && track->PositionValueCount != 0) {
    SampleComponent(track->PositionMode, posTimes.Times, posTimes.Count,
                     track->PositionValues, t, 3, out + 0);
    wrote = true;
  } else {
    out[0] = out[1] = out[2] = 0.0f;
  }

  const SplitTrackTimes &quatTimes = track->Times[track->QuaternionSelector];
  if (quatTimes.Count != 0 && track->QuaternionValueCount != 0) {
    float q[4];
    SampleComponent(track->QuaternionMode, quatTimes.Times, quatTimes.Count,
                     track->QuaternionValues, t, 4, q);
    float len_sq = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (len_sq > 1e-12f) {
      float inv_len = 1.0f / std::sqrt(len_sq);
      out[3] = q[0] * inv_len;
      out[4] = q[1] * inv_len;
      out[5] = q[2] * inv_len;
      out[6] = q[3] * inv_len;
    } else {
      out[3] = out[4] = out[5] = 0.0f;
      out[6] = 1.0f;
    }
    wrote = true;
  } else {
    out[3] = out[4] = out[5] = 0.0f;
    out[6] = 1.0f;
  }

  const SplitTrackTimes &scaleTimes = track->Times[track->ScaleShearSelector];
  if (scaleTimes.Count != 0 && track->ScaleShearValueCount != 0) {
    SampleComponent(track->ScaleShearMode, scaleTimes.Times, scaleTimes.Count,
                     track->ScaleShearValues, t, 9, out + 7);
    wrote = true;
  } else {
    out[7] = out[11] = out[15] = 1.0f;
    out[8] = out[9] = out[10] = out[12] = out[13] = out[14] = 0.0f;
  }

  return wrote;
}

/**
 * @brief Applies a coordinate-system transform to all keyframe values in-place.
 *
 * Transforms every position, quaternion, and scale-shear value using the
 * provided position, rotation/scale matrix, and its inverse.
 *
 * @param track Split track whose values to transform (nullptr-safe).
 * @param position Translation component of the transform.
 * @param matrix Rotation/scale matrix component (row-major 3x3).
 * @param inv Precomputed inverse of the matrix component.
 */
void SplitTrackTransform(SplitTrack *track, const float position[3],
                          const float matrix[9], const float inv[9]) {
  if (track == nullptr) {
    return;
  }
  if (track->PositionValues != nullptr) {
    for (uint32_t i = 0; i < track->PositionValueCount; ++i) {
      ComposeLocalSRT(track->PositionValues + i * 3, nullptr, nullptr,
                      position, matrix, inv);
    }
  }
  if (track->QuaternionValues != nullptr) {
    for (uint32_t i = 0; i < track->QuaternionValueCount; ++i) {
      ComposeLocalSRT(nullptr, track->QuaternionValues + i * 4, nullptr,
                      position, matrix, inv);
    }
  }
  if (track->ScaleShearValues != nullptr) {
    for (uint32_t i = 0; i < track->ScaleShearValueCount; ++i) {
      ComposeLocalSRT(nullptr, nullptr, track->ScaleShearValues + i * 9,
                      position, matrix, inv);
    }
  }
}

} // namespace granny
