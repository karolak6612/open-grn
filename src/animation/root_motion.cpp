/**
 * @file root_motion.cpp
 * @brief Root motion delta accumulation implementation.
 */
#include "root_motion.h"
#include "track_sampler.h"
#include "transform_math.h"
#include <cstring>

namespace granny {

bool ControlEvaluateAccumulating(Animation *anim, double time_a,
                                 double time_b, float inout[16]) {
  if (anim == nullptr) return false;
  bool has_root_track =
      (anim->FileOrderCount > 0 && anim->FileOrderTracks != nullptr &&
       anim->FileOrderTracks[0] != nullptr) ||
      (anim->FileOrderInterleavedCount > 0 &&
       anim->FileOrderInterleavedTracks != nullptr &&
       anim->FileOrderInterleavedTracks[0] != nullptr) ||
      (anim->TrackCount > 0 && anim->Tracks != nullptr &&
       anim->Tracks[0] != nullptr) ||
      (anim->InterleavedTrackCount > 0 && anim->InterleavedTracks != nullptr &&
       anim->InterleavedTracks[0] != nullptr) ||
      (anim->Groups != nullptr && anim->GroupCount > 0);
  if (!has_root_track) {
    return false;
  }

  float sampleA[16];
  float sampleB[16];
  TransformSampleIdentity(sampleA);
  TransformSampleIdentity(sampleB);
  if (!SampleRootTrack(anim, time_a, /*loop=*/false, sampleA)) {
    return false;
  }
  if (!SampleRootTrack(anim, time_b, /*loop=*/false, sampleB)) {
    return false;
  }

  float qConjA[4];
  QuatConjugate(qConjA, sampleA + 3);
  float matConjA[9];
  QuatToMatrix(qConjA, matConjA);
  float matAinv[9];
  Matrix3InverseF(sampleA + 7, matAinv);
  float matConjA_T[9];
  Matrix3Transpose(matConjA_T, matConjA);
  float m3[9];
  Matrix3MultiplyF(matConjA_T, matAinv, m3);
  float m4[9];
  Matrix3MultiplyF(m3, matConjA, m4);

  float negPosA[3];
  Vec3Negate(negPosA, sampleA);
  float v1[3];
  Matrix3Vector3MultiplyF(v1, m4, negPosA);
  float v2[3];
  Matrix3Vector3MultiplyF(v2, matConjA, v1);

  float delta[16];
  TransformPack(delta, v2, qConjA, m4);

  float step1[16];
  TransformChainSamples(inout, delta, step1);
  float result[16];
  TransformChainSamples(step1, sampleB, result);
  std::memcpy(inout, result, sizeof(result));
  return true;
}

} // namespace granny
