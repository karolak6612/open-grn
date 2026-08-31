/**
 * @file old_parse.cpp
 * @brief Old-format legacy chunk-stream parsing implementation.
 *
 * Implements the stream cursor navigation and animation parsing
 * for the old-format section layout.
 */

#include "old_parse.h"

#include <cstring>
#include <vector>

#include "animation.h"
#include "interleaved_track.h"
#include "logger.h"
#include "old_model.h"
#include "split_track.h"

namespace granny {

// The old-format chunk stream: same layout as the modern stream
// ({count@0, table@+0x10, {tag, data_off, size} entries}) but the
// advance is always flag-1 (index += size + 1).

/** @copydoc OldHasMore */
bool OldHasMore(const OldStream &s) {
  return s.index < s.total;
}

/** @copydoc OldTag */
uint32_t OldTag(const OldStream &s) {
  if (s.index * 0xC + 0x10 + 4 > s.section_size) {
    return 0;
  }
  uint32_t tag = 0;
  std::memcpy(&tag, s.base + 0x10 + s.index * 0xC, 4);
#ifdef GRANNY_LOG
  if (tag == 0xCA5E0601u || tag == 0xCA5E0602u || tag == 0xCA5E0702u ||
      tag == 0xCA5E0C01u || tag == 0xCA5E0C00u || tag == 0xCA5E0E00u ||
      tag == 0xCA5E0103u || tag == 0xCA5E0102u) {
    granny::LoggerWrite("OldTag 0x%08X idx=%u total=%u", tag, s.index, s.total);
  }
#endif
  return tag;
}

/** @copydoc OldData */
const uint8_t *OldData(const OldStream &s) {
  if (s.index * 0xC + 0x10 + 8 > s.section_size) {
    return nullptr;
  }
  uint32_t off = 0;
  std::memcpy(&off, s.base + 0x10 + s.index * 0xC + 4, 4);
  return s.base + off;
}

/** @copydoc OldSizeAt */
uint32_t OldSizeAt(const OldStream &s) {
  if (s.index * 0xC + 0x10 + 12 > s.section_size) {
    return 0;
  }
  uint32_t size = 0;
  std::memcpy(&size, s.base + 0x10 + s.index * 0xC + 8, 4);
  return size;
}

/** @copydoc OldAdvance */
void OldAdvance(OldStream &s) {
  s.index += OldSizeAt(s) + 1;
}

/** @copydoc OldSubStream */
OldStream OldSubStream(const OldStream &s) {
  OldStream sub = {s.base, s.section_size, s.index + 1,
                   s.index + 1 + OldSizeAt(s)};
  if (sub.total > (sub.section_size - 0x10) / 0xC) {
    sub.total = sub.index;
  }
  return sub;
}

/** @copydoc OldSubStreamCount */
uint32_t OldSubStreamCount(const OldStream &s) {
  OldStream sub = OldSubStream(s);
  uint32_t count = 0;
  while (OldHasMore(sub)) {
    count++;
    OldAdvance(sub);
  }
  return count;
}

/** @copydoc OldChunkSpan */
uint32_t OldChunkSpan(const OldStream &s) {
  const uint32_t total =
      (s.section_size >= 4) ? *reinterpret_cast<const uint32_t *>(s.base) : 0;
  if (s.index + 1 >= total || s.index * 0xC + 0x10 + 8 > s.section_size) {
    return 0;
  }
  uint32_t this_off = 0;
  uint32_t next_off = 0;
  std::memcpy(&this_off, s.base + 0x10 + s.index * 0xC + 4, 4);
  std::memcpy(&next_off, s.base + 0x10 + (s.index + 1) * 0xC + 4, 4);
  return next_off - this_off;
}

namespace {

/**
 * @brief Computes the duration of a split-format transform track.
 *
 * Reads the last time from each channel (translation, rotation, scale)
 * and returns the maximum as the track duration.
 *
 * @param data Pointer to the track data.
 * @return The track duration, or 0.0 if invalid.
 */
double TrackDuration(const uint8_t *data) {
  if (data == nullptr) {
    return 0.0;
  }
  uint32_t f8 = 0, tc = 0, rc = 0, sc = 0;
  std::memcpy(&f8, data + 8, 4);
  std::memcpy(&tc, data + 24, 4);
  std::memcpy(&rc, data + 28, 4);
  std::memcpy(&sc, data + 32, 4);
  if (f8 == 0 || tc > 1000000u || rc > 1000000u || sc > 1000000u) {
    return 0.0;
  }
  double duration = 0.0;
  const uint8_t *times = data + 52;
  if (tc != 0) {
    float v = 0.0f;
    std::memcpy(&v, times + (tc - 1) * 4, 4);
    duration = v;
  }
  if (rc != 0) {
    float v = 0.0f;
    std::memcpy(&v, times + tc * 4 + (rc - 1) * 4, 4);
    if (v > duration) {
      duration = v;
    }
  }
  if (sc != 0) {
    float v = 0.0f;
    std::memcpy(&v, times + (tc + rc) * 4 + (sc - 1) * 4, 4);
    if (v > duration) {
      duration = v;
    }
  }
  return duration;
}

/**
 * @brief Recursively collects track durations from animation containers.
 *
 * Walks the animation-container sub-streams (1205 -> 1200 -> 1203 -> 1204)
 * collecting the transform-track durations.
 *
 * @param stream The current stream position.
 * @param duration Running maximum duration (updated in-place).
 * @param tracks_seen Counter of tracks found (updated in-place).
 */
void CollectTrackDurations(OldStream stream, double &duration,
                           uint32_t &tracks_seen) {
  while (OldHasMore(stream)) {
    const uint32_t tag = OldTag(stream);
    if (tag == kChunkTransformTrack) {
      tracks_seen++;
      const double d = TrackDuration(OldData(stream));
      if (d > duration) {
        duration = d;
      }
    } else if (tag == 0xCA5E1200u || tag == 0xCA5E1201u ||
               tag == 0xCA5E1203u) {
      CollectTrackDurations(OldSubStream(stream), duration, tracks_seen);
    }
    OldAdvance(stream);
  }
}

/**
 * @brief Computes the duration of an interleaved-format track.
 *
 * The interleaved format (the +8 dword == 0): a 12-byte header
 * followed by 68-byte frames {time@0, translation(3f)@4, rotation(4f)
 * @16, scale-shear(9f)@32}.
 *
 * @param data Pointer to the track data.
 * @param payload Number of bytes after the 12-byte header.
 * @return The track duration, or 0.0 if invalid.
 */
double InterleavedTrackDuration(const uint8_t *data, uint32_t payload) {
  if (data == nullptr) {
    return 0.0;
  }
  if (payload < 68 || payload % 68 != 0) {
    return 0.0;
  }
  uint32_t frames = payload / 68;
  if (frames > 1000000u) {
    return 0.0;
  }
  float time = 0.0f;
  std::memcpy(&time, data + 12 + (frames - 1) * 68, 4);
  return time;
}

/**
 * @brief Flat scan of section descriptor table for transform tracks.
 *
 * Computes durations (split format directly; interleaved format via
 * span to next track). When obj_ctx is non-null, resolves each track's
 * channelId to a bone name and stores it into the animation's group names.
 *
 * @param stream The section stream to scan.
 * @param obj_ctx Optional object context for channelId -> bone name resolution.
 * @param anim The animation to populate with tracks and names.
 * @return The maximum duration across all tracks.
 */
double ScanTrackDurations(OldStream stream, const OldContext *obj_ctx,
                           Animation *anim) {
  double duration = 0.0;
  std::vector<uint32_t> offsets;
  for (uint32_t i = 0; i < stream.total; ++i) {
    OldStream probe = {stream.base, stream.section_size, i, stream.total};
    if (OldTag(probe) == kChunkTransformTrack) {
      uint32_t off = 0;
      std::memcpy(&off, stream.base + 0x10 + i * 0xC + 4, 4);
      offsets.push_back(off);
    }
  }
  for (size_t i = 0; i < offsets.size(); ++i) {
    const uint8_t *data = stream.base + offsets[i];
    uint32_t channel_id = 0;
    std::memcpy(&channel_id, data, 4);
    if (obj_ctx != nullptr && anim != nullptr && channel_id != 0) {
      const char *name = OldResolveObjectName(*obj_ctx, channel_id);
      if (name != nullptr && AnimationEnsureNames(anim, static_cast<uint32_t>(i + 1))) {
        AnimationSetGroupName(anim, static_cast<uint32_t>(i), StringCreate(name));
      }
    }
    uint32_t f8 = 0;
    std::memcpy(&f8, data + 8, 4);
    double d = 0.0;
    if (f8 == 1) {
      size_t bound = stream.section_size - offsets[i];
      if (i + 1 < offsets.size() && offsets[i + 1] > offsets[i]) {
        bound = offsets[i + 1] - offsets[i];
      }
      SplitTrack *track = SplitTrackCreate(data, bound);
      if (track != nullptr) {
        d = SplitTrackGetDuration(track);
        if (anim != nullptr) {
          if (AnimationEnsureTracks(anim, static_cast<uint32_t>(i + 1))) {
            AnimationSetTrack(anim, static_cast<uint32_t>(i), track);
          }
          if (AnimationEnsureFileOrderTracks(anim, static_cast<uint32_t>(i + 1))) {
            AnimationSetFileOrderTrack(anim, static_cast<uint32_t>(i), track);
          }
        } else {
          SplitTrackRelease(track);
        }
      } else {
        d = TrackDuration(data);
      }
    } else if (f8 != 0) {
      d = TrackDuration(data);
    } else {
      uint32_t payload = 0;
      if (i + 1 < offsets.size() && offsets[i + 1] > offsets[i]) {
        payload = offsets[i + 1] - offsets[i] - 12;
      }
      d = InterleavedTrackDuration(data, payload);
      size_t bound = stream.section_size - offsets[i];
      if (i + 1 < offsets.size() && offsets[i + 1] > offsets[i]) {
        bound = offsets[i + 1] - offsets[i];
      }
      InterleavedTrack *itrack = InterleavedTrackCreate(data, bound);
      if (itrack != nullptr) {
        d = InterleavedTrackGetDuration(itrack);
        if (anim != nullptr) {
          if (AnimationEnsureInterleavedTracks(anim, static_cast<uint32_t>(i + 1))) {
            AnimationSetInterleavedTrack(anim, static_cast<uint32_t>(i), itrack);
          }
          if (AnimationEnsureFileOrderInterleavedTracks(anim, static_cast<uint32_t>(i + 1))) {
            AnimationSetFileOrderInterleavedTrack(anim, static_cast<uint32_t>(i), itrack);
          }
        } else {
          InterleavedTrackRelease(itrack);
        }
      }
    }
    if (d > duration) {
      duration = d;
    }
  }
  return duration;
}

} // namespace

/** @copydoc OldParseAnimation */
bool OldParseAnimation(FileLocation &loc, Animation *anim,
                       SectionContext &ctx) {
  bool processed = false;
  OldContext obj_ctx = {};
  OldBuildObjectContext(loc, obj_ctx);
  if (anim != nullptr && obj_ctx.HasToolCS) {
    std::memcpy(anim->ToolPosition, obj_ctx.ToolPosition, 12);
    std::memcpy(anim->ToolMatrix, obj_ctx.ToolMatrix, 36);
  }
  for (uint32_t s = 0; s < loc.SectionCount; ++s) {
    const uint32_t tag = loc.SectionTable[s].Tag;
    if (tag != kSectionStrings && tag != kSectionObject) {
      continue;
    }
    if (!FileLocationLoadSection(&loc, s)) {
      continue;
    }
    OldStream stream = {loc.SectionData, loc.SectionSize, 0, 0};
    std::memcpy(&stream.total, loc.SectionData, 4);
    if (stream.total > (stream.section_size - 0x10) / 0xC) {
      continue;
    }
    double duration = 0.0;
    uint32_t tracks_seen = 0;
    while (OldHasMore(stream)) {
      const uint32_t chunk = OldTag(stream);
      if (chunk == kChunkText) {
        ChunkStream cs = {stream.base, stream.section_size, stream.index,
                          stream.total};
        if (!ParseStringTableChunk(ctx, cs)) {
          break;
        }
      } else if (chunk == kChunkAnimationsContainer) {
        CollectTrackDurations(OldSubStream(stream), duration, tracks_seen);
      }
      OldAdvance(stream);
    }
    const double flat = ScanTrackDurations(stream, &obj_ctx, anim);
    if (flat > duration) {
      duration = flat;
    }
    AnimationUpdateDuration(anim, duration);
    processed = true;
  }
  return processed;
}

} // namespace granny
