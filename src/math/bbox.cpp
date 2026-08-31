/**
 * @file bbox.cpp
 * @brief Bounding box accumulation routines.
 */
#include "bbox.h"
#include "vec3.h"
#include <algorithm>
#include <cmath>

namespace granny {
// Empty-box sentinel vectors: +FLT_MAX for the running minimum, -FLT_MAX for the
// running maximum, ensuring the first accumulated corner replaces both.
// Default bounding box initialization.
const float kBoxInitMin[3] = {3.402823466e+38f, 3.402823466e+38f, 3.402823466e+38f};
const float kBoxInitMax[3] = {-3.402823466e+38f, -3.402823466e+38f, -3.402823466e+38f};
void BoxAccumulate(float *min_out, float *max_out, const float *bpos,
                   const float *bmat, const float *p5) {
  // Expands the oriented box (centre bpos, axes = columns of row-major 3x3 bmat,
  // Accumulate transformed local bounding box extents into world bounding box:
  // Evaluates matrix-vector product bpos + bmat * (+/-p5) for all 8 corners.
  for (int i = 0; i < 2; ++i) {
    const float sx = (i != 0 ? 1.0f : -1.0f) * p5[0];
    for (int j = 0; j < 2; ++j) {
      const float sy = (j != 0 ? 1.0f : -1.0f) * p5[1];
      for (int k = 0; k < 2; ++k) {
        const float sz = (k != 0 ? 1.0f : -1.0f) * p5[2];
        for (int r = 0; r < 3; ++r) {
          const float c = bpos[r] + sx * bmat[r * 3 + 0] +
                          sy * bmat[r * 3 + 1] + sz * bmat[r * 3 + 2];
          // Update running minimum and maximum bounds independently for each axis.
          if (c < min_out[r]) {
            min_out[r] = c;
          }
          if (max_out[r] < c) {
            max_out[r] = c;
          }
        }
      }
    }
  }
}

/**
 * @brief Accumulates only the maximum extents of a transformed bounding box.
 *
 * Similar to BoxAccumulate but only updates the maximum extents.
 *
 * @param max_out Maximum extents (3 floats, updated in place).
 * @param bpos Box center position (3 floats).
 * @param bmat Box orientation matrix (9 floats).
 * @param p5 Box half-extents along each axis (3 floats).
 */
void BoxAccumulateMax(float *max_out, const float *bpos, const float *bmat,
                      const float *p5) {
  for (int i = 0; i < 2; ++i) {
    for (int j = 0; j < 2; ++j) {
      for (int k = 0; k < 2; ++k) {
        float a0[3] = {0.0f, 0.0f, 0.0f};
        (void)bpos;
        float scale = -1.0f;
        if (i != 0) {
          scale = 1.0f;
        }

        scale = scale * p5[0];
        float out[3];
        ScaleVector(&scale, bmat, out);
        a0[0] = out[0] + a0[0];
        a0[1] = out[1] + a0[1];
        a0[2] = out[2] + a0[2];
        scale = -1.0f;
        if (j != 0) {
          scale = 1.0f;
        }

        scale = scale * p5[1];
        ScaleVector(&scale, bmat + 1, out);
        a0[0] = out[0] + a0[0];
        a0[1] = out[1] + a0[1];
        a0[2] = out[2] + a0[2];
        scale = -1.0f;
        if (k != 0) {
          scale = 1.0f;
        }

        scale = scale * p5[2];
        ScaleVector(&scale, bmat + 2, out);
        a0[0] = out[0] + a0[0];
        a0[1] = out[1] + a0[1];
        a0[2] = out[2] + a0[2];
        float acc[3] = {0.0f, 0.0f, 0.0f};
        for (int row = 0; row < 3; ++row) {
          acc[row] = a0[0] * 0.0f;
          acc[row] = a0[1] * 0.0f + acc[row];
          acc[row] = a0[2] * 0.0f + acc[row];
        }

        for (int idx = 0; idx < 3; ++idx) {
          float av = std::fabs(acc[idx]);
          if (av < max_out[idx]) {
            av = max_out[idx];
          }

          max_out[idx] = av;
        }

      }

    }

  }

}

/**
 * @brief Computes the determinant of a 3x3 matrix.
 * @param m Input matrix (9 floats).
 * @return Determinant as a double.
 */
} // namespace granny
