/**
 * @file bbox.h
 * @brief Bounding box accumulation and initialization math helpers.
 */
#ifndef GRANNY_MATH_BBOX_H
#define GRANNY_MATH_BBOX_H

#include <cstdint>

namespace granny {

/** Initial minimum bounds sentinel vector (+FLT_MAX). */
extern const float kBoxInitMin[3];

/** Initial maximum bounds sentinel vector (-FLT_MAX). */
extern const float kBoxInitMax[3];

/**
 * @brief Accumulates an oriented bounding box into running world-space min/max bounds.
 *
 * @param min_out Running minimum corner vector [3] (inout).
 * @param max_out Running maximum corner vector [3] (inout).
 * @param bpos    Box center position [3].
 * @param bmat    Box orientation 3x3 matrix [9] (row-major).
 * @param p5      Box half-extents [3].
 */
void BoxAccumulate(float *min_out, float *max_out, const float *bpos,
                   const float *bmat, const float *p5);

/**
 * @brief Accumulates only the maximum extents of an oriented bounding box.
 *
 * @param max_out Running maximum corner vector [3] (inout).
 * @param bpos    Box center position [3].
 * @param bmat    Box orientation 3x3 matrix [9] (row-major).
 * @param p5      Box half-extents [3].
 */
void BoxAccumulateMax(float *max_out, const float *bpos,
                      const float *bmat, const float *p5);

} // namespace granny

#endif // GRANNY_MATH_BBOX_H
