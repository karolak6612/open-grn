/**
 * @file track_sampler.cpp
 * @brief Track sampling, root track evaluation, and control evaluation implementations.
 */
#include "track_sampler.h"

#include <cstdlib>
#include "split_track.h"
#include "interleaved_track.h"
#include "granny_string.h"
#include "model.h"
#include "transform_math.h"
#include <cmath>
#include <cstring>

namespace granny {

bool GroupTrackSample(const Animation *anim, uint32_t track_index,
                      double t, float out[16]) {
  if (anim == nullptr) return false;
  if ((anim->Groups == nullptr || track_index >= anim->GroupCount)) {
    if (anim->FileOrderTracks != nullptr && track_index < anim->FileOrderCount &&
        anim->FileOrderTracks[track_index] != nullptr) {
      return SplitTrackSample(anim->FileOrderTracks[track_index], t, out);
    }
    if (anim->FileOrderInterleavedTracks != nullptr &&
        track_index < anim->FileOrderInterleavedCount &&
        anim->FileOrderInterleavedTracks[track_index] != nullptr) {
      return InterleavedTrackSample(anim->FileOrderInterleavedTracks[track_index], t, out);
    }
    return false;
  }
  const uint8_t *group = anim->Groups + static_cast<size_t>(track_index) * 0x50;
  const uint32_t *head = *reinterpret_cast<const uint32_t *const *>(group);
  if (head == reinterpret_cast<const uint32_t *>(group)) {
    return false;
  }

  const float *prev_time = nullptr;
  const float *cur_time = nullptr;
  const uint32_t *node = head;
  uint32_t loop_guard = 0;
  do {
    if (cur_time != nullptr || ++loop_guard > 10000) {
      break;
    }
    const float *node_time = reinterpret_cast<const float *>(node + 2);
    float node_t = *node_time;
    if (node_t < t) {
      prev_time = node_time;
    }
    if (!(node_t < t)) {
      cur_time = node_time;
    }
    node = reinterpret_cast<const uint32_t *>(*node);
  } while (node != nullptr && node != reinterpret_cast<const uint32_t *>(group));

  if (prev_time == nullptr) {
    if (cur_time == nullptr) {
      return false;
    }
    const float *xf = cur_time + 1;
    for (int i = 0; i < 16; ++i) {
      out[i] = xf[i];
    }
    return true;
  }
  if (cur_time == nullptr) {
    const float *xf = prev_time + 1;
    for (int i = 0; i < 16; ++i) {
      out[i] = xf[i];
    }
    return true;
  }

  float prev_t = *prev_time;
  float cur_t = *cur_time;
  float delta = cur_t - prev_t;
  const float *prev_xf = prev_time + 1;
  const float *cur_xf = cur_time + 1;

  if (std::fabs(delta) < 1e-6f) {
    for (int i = 0; i < 16; ++i) {
      out[i] = cur_xf[i];
    }
    return true;
  }

  for (int i = 0; i < 16; ++i) {
    out[i] = prev_xf[i];
  }
  float blend = (static_cast<float>(t) - prev_t) / delta;
  TransformBlend(out, blend, cur_xf);
  return true;
}

bool SampleRootTrack(const Animation *anim, double t, bool loop,
                     float out[16]) {
  if (anim == nullptr) return false;
  if (loop && anim->Duration != 0.0) {
    t = std::fmod(t, anim->Duration);
  }
  if (anim->FileOrderCount > 0 && anim->FileOrderTracks != nullptr &&
      anim->FileOrderTracks[0] != nullptr) {
    return SplitTrackSample(anim->FileOrderTracks[0], t, out);
  }
  if (anim->FileOrderInterleavedCount > 0 &&
      anim->FileOrderInterleavedTracks != nullptr &&
      anim->FileOrderInterleavedTracks[0] != nullptr) {
    return InterleavedTrackSample(anim->FileOrderInterleavedTracks[0], t, out);
  }
  if (anim->TrackCount > 0 && anim->Tracks != nullptr &&
      anim->Tracks[0] != nullptr) {
    if (SplitTrackSample(anim->Tracks[0], t, out)) {
      return true;
    }
  }
  if (anim->InterleavedTrackCount > 0 && anim->InterleavedTracks != nullptr &&
      anim->InterleavedTracks[0] != nullptr) {
    return InterleavedTrackSample(anim->InterleavedTracks[0], t, out);
  }
  return GroupTrackSample(anim, 0, t, out);
}

void ControlEvaluateTracks(Control *control, double t, float weight) {
  if (control == nullptr || weight <= 0.0f) {
    return;
  }
  Animation *anim = control->Animation;
  Model *model = static_cast<Model *>(control->Arg6C);
  if (anim == nullptr || model == nullptr ||
      (anim->Tracks == nullptr && anim->InterleavedTracks == nullptr)) {
    return;
  }
  // Slot -> track index binding is cached per control to avoid redundant string compares per frame.
  const uint32_t kNoTrack = 0xFFFFFFFFu;
  if (control->SlotTrackBinding == nullptr ||
      control->SlotTrackBindingCount != model->SlotCount) {
    std::free(control->SlotTrackBinding);
    control->SlotTrackBindingCount = 0;
    control->SlotTrackBinding = static_cast<uint32_t *>(
        std::malloc(static_cast<size_t>(model->SlotCount) * sizeof(uint32_t)));
    if (control->SlotTrackBinding == nullptr) return;
    control->SlotTrackBindingCount = model->SlotCount;

    const uint32_t split_limit =
        anim->NameCount < anim->TrackCount ? anim->NameCount : anim->TrackCount;
    const uint32_t interleaved_limit =
        anim->NameCount < anim->InterleavedTrackCount
            ? anim->NameCount
            : anim->InterleavedTrackCount;
    const uint32_t name_limit =
        split_limit > interleaved_limit ? split_limit : interleaved_limit;

    for (uint32_t i = 0; i < model->SlotCount; ++i) {
      control->SlotTrackBinding[i] = kNoTrack;
      if (i == model->RootSlotIndex) continue;
      uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
      GrannyString *bone_name = *reinterpret_cast<GrannyString **>(slot);
      if (bone_name == nullptr || bone_name->Data == nullptr) continue;
      for (uint32_t j = 0; j < name_limit; ++j) {
        if (anim->Names[j] == nullptr ||
            StringCompare(bone_name, anim->Names[j]->Data) != 0) {
          continue;
        }
        control->SlotTrackBinding[i] = j;
        break;
      }
    }
  }

  const uint32_t split_limit =
      anim->NameCount < anim->TrackCount ? anim->NameCount : anim->TrackCount;
  const uint32_t interleaved_limit =
      anim->NameCount < anim->InterleavedTrackCount
          ? anim->NameCount
          : anim->InterleavedTrackCount;

  for (uint32_t i = 0; i < model->SlotCount; ++i) {
    const uint32_t j = control->SlotTrackBinding[i];
    if (j == kNoTrack) continue;
    uint8_t *slot = model->Slots + static_cast<size_t>(i) * 300;
    SplitTrack *track = nullptr;
    InterleavedTrack *itrack = nullptr;
    if (j < split_limit && anim->Tracks[j] != nullptr) {
      track = anim->Tracks[j];
    } else if (j < interleaved_limit && anim->InterleavedTracks[j] != nullptr) {
      itrack = anim->InterleavedTracks[j];
    }
    if (track == nullptr && itrack == nullptr) {
      continue;
    }
    float sample[16];
    if (track != nullptr) {
      if (!SplitTrackSample(track, t, sample)) {
        continue;
      }
    } else if (!InterleavedTrackSample(itrack, t, sample)) {
      continue;
    }
    float *dst = reinterpret_cast<float *>(slot + 0xAC);
    if (weight >= 1.0f) {
      std::memcpy(dst, sample, sizeof(sample));
    } else {
      TransformBlend(dst, weight, sample);
    }
  }
}

} // namespace granny
