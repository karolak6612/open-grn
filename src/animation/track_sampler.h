/**
 * @file track_sampler.h
 * @brief Track sampling, root track evaluation, and control track blending.
 */
#ifndef GRANNY_ANIMATION_TRACK_SAMPLER_H
#define GRANNY_ANIMATION_TRACK_SAMPLER_H

#include <cstdint>
#include "animation.h"
#include "control.h"

namespace granny {

/**
 * @brief Samples a track from an animation's track groups at time @p t.
 * @param anim        Source animation.
 * @param track_index Track index to sample.
 * @param t           Evaluation time in seconds.
 * @param out         Output sampled transform [16].
 * @return true on success, false if track not found or invalid.
 */
bool GroupTrackSample(const Animation *anim, uint32_t track_index,
                      double t, float out[16]);

/**
 * @brief Samples the root motion track of an animation.
 * @param anim Source animation.
 * @param t    Evaluation time in seconds.
 * @param loop Whether playback is looping.
 * @param out  Output root transform [16].
 * @return true on success, false if no root track.
 */
bool SampleRootTrack(const Animation *anim, double t, bool loop,
                     float out[16]);

/**
 * @brief Evaluates all active tracks in a control and accumulates into model bone slots.
 * @param control Target control instance.
 * @param t       Sample timestamp.
 * @param weight  Blend weight factor.
 */
void ControlEvaluateTracks(Control *control, double t, float weight);

} // namespace granny

#endif // GRANNY_ANIMATION_TRACK_SAMPLER_H
