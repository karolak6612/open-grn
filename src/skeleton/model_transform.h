/**
 * @file model_transform.h
 * @brief Model coordinate system transformation and recommended transform solvers.
 */
#ifndef GRANNY_SKELETON_MODEL_TRANSFORM_H
#define GRANNY_SKELETON_MODEL_TRANSFORM_H

#include <cstdint>
#include "model.h"

namespace granny {

/**
 * @brief Composes position, matrix, and inverse matrix into a bone slot buffer.
 * @param slot     Raw 300-byte model bone slot.
 * @param position Translation vector [3].
 * @param matrix   3x3 orientation/scale matrix [9].
 * @param inv      Inverse 3x3 orientation/scale matrix [9].
 */
void ComposeSlotTransform(uint8_t *slot, const float position[3],
                          const float matrix[9], const float inv[9]);

/**
 * @brief Applies world-space transform and scale to all meshes and bone slots in a model.
 * @param model   Target model.
 * @param pos     Translation vector [3].
 * @param quat    Orientation quaternion [4].
 * @param mat     3x3 matrix [9].
 * @param inv_mat Inverse 3x3 matrix [9].
 * @param scale   Scale factor.
 */
void ModelApplyTransform(Model *model, const float pos[3], const float quat[4],
                         const float mat[9], const float inv_mat[9], float scale);

/**
 * @brief Computes the recommended transform to align model coordinate axes with target axes.
 * @param model         Source model.
 * @param target_origin Target origin vector [3].
 * @param target_right  Target right vector [3].
 * @param target_up     Target up vector [3].
 * @param target_back   Target back vector [3].
 * @param out_pos       Output translation vector [3].
 * @param out_quat      Output rotation quaternion [4].
 * @param out_mat       Output 3x3 matrix [9].
 * @param out_inv       Output inverse 3x3 matrix [9].
 */
void ModelGetRecommendedTransform(const Model *model,
                                  const float target_origin[3],
                                  const float target_right[3],
                                  const float target_up[3],
                                  const float target_back[3],
                                  float out_pos[3], float out_quat[4],
                                  float out_mat[9], float out_inv[9]);

/**
 * @brief Computes recommended transform from raw tool vectors and target basis vectors.
 * @param tool_pos Output tool position [3].
 * @param tool_mat Output tool matrix [36].
 * @param origin   Target origin vector [3].
 * @param right    Target right vector [3].
 * @param up       Target up vector [3].
 * @param back     Target back vector [3].
 * @param out_pos  Output translation [3].
 * @param out_quat Output quaternion [4].
 * @param out_mat  Output 3x3 matrix [9].
 * @param out_inv  Output inverse 3x3 matrix [9].
 */
void ModelGetRecommendedTransformVector(const float tool_pos[3],
                                        const float tool_mat[36],
                                        const float origin[3],
                                        const float right[3],
                                        const float up[3],
                                        const float back[3],
                                        float out_pos[3], float out_quat[4],
                                        float out_mat[9], float out_inv[9]);

} // namespace granny

#endif // GRANNY_SKELETON_MODEL_TRANSFORM_H
