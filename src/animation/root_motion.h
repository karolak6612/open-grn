/**
 * @file root_motion.h
 * @brief Root motion evaluation and accumulated transform delta extraction.
 */
#ifndef GRANNY_ANIMATION_ROOT_MOTION_H
#define GRANNY_ANIMATION_ROOT_MOTION_H

#include <cstdint>
#include "animation.h"

namespace granny {

/**
 * @brief Evaluates root motion delta between two animation playback timestamps.
 *
 * Samples root track at @p time_a and @p time_b, extracts the relative delta transform,
 * and chains it into @p inout.
 *
 * @param anim   Target animation object.
 * @param time_a Starting timestamp in seconds.
 * @param time_b Ending timestamp in seconds.
 * @param inout  Running accumulated root transform [16] (inout).
 * @return true if root track was evaluated, false if no root track or error.
 */
bool ControlEvaluateAccumulating(Animation *anim, double time_a,
                                 double time_b, float inout[16]);

} // namespace granny

#endif // GRANNY_ANIMATION_ROOT_MOTION_H
