#ifndef TESTS_COMMON_TEST_COMMON_H
#define TESTS_COMMON_TEST_COMMON_H

#include <windows.h>
#ifdef GetCurrentTime
#undef GetCurrentTime
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Standard stdcall function pointer typedefs for Granny 1.2b exports */
typedef int (__stdcall *PFN_GrannyOpenVersion)(int v0, int v1, int v2, int v3, uint32_t *outFileCookie);
typedef int (__stdcall *PFN_GrannyClose)(uint32_t fileCookie);
typedef int (__stdcall *PFN_GrannyExplainErrorCode)(int errorCode, const char **outString);

typedef int (__stdcall *PFN_GrannySetFilesytem)(uint32_t fileCookie, void *openCb, void *closeCb, void *readCb, void *seekCb);
typedef int (__stdcall *PFN_GrannyResetFilesystem)(uint32_t fileCookie);

typedef int (__stdcall *PFN_GrannyOpenModel)(uint32_t fileCookie, const char *name, uint32_t *outModelHandle);
typedef int (__stdcall *PFN_GrannyCloseModel)(uint32_t fileCookie, uint32_t modelObjCookie);
typedef int (__stdcall *PFN_GrannyTransformModel)(uint32_t fileCookie, uint32_t modelObjCookie, const float *scale3, const float *matrix3x3);

typedef int (__stdcall *PFN_GrannyOpenAnimation)(uint32_t fileCookie, const char *name, uint32_t *outAnimHandle);
typedef int (__stdcall *PFN_GrannyCloseAnimation)(uint32_t fileCookie, uint32_t animObjCookie);
typedef int (__stdcall *PFN_GrannyTransformAnimation)(uint32_t fileCookie, uint32_t animObjCookie, const float *scale3, const float *matrix3x3);
typedef int (__stdcall *PFN_GrannySetAnimationParameter)(uint32_t fileCookie, uint32_t modelCookie, uint32_t controlCookie, uint32_t paramIdx, double value);
typedef int (__stdcall *PFN_GrannyGetAnimationParameter)(uint32_t fileCookie, uint32_t modelCookie, uint32_t controlCookie, uint32_t paramIdx, double *outValue);

typedef int (__stdcall *PFN_GrannyOpenSequence)(uint32_t fileCookie, uint32_t modelObjCookie, uint32_t *outSeqHandle);
/* Test case validation */
typedef int (__stdcall *PFN_GrannyOpenInvisibleSequence)(uint32_t fileCookie, uint32_t *outSeqHandle);
typedef int (__stdcall *PFN_GrannyCloseSequence)(uint32_t fileCookie, uint32_t seqObjCookie);
typedef int (__stdcall *PFN_GrannySetSequenceEnabled)(uint32_t fileCookie, uint32_t seqObjCookie, int enabled);
typedef int (__stdcall *PFN_GrannySetSequencePosition)(uint32_t fileCookie, uint32_t seqObjCookie, const float *pos3);
typedef int (__stdcall *PFN_GrannySetSequenceOrientationM)(uint32_t fileCookie, uint32_t seqObjCookie, const float *rotMatrix3x3);
typedef int (__stdcall *PFN_GrannySetSequenceAccumulating)(uint32_t fileCookie, uint32_t seqObjCookie, int accumulating);
typedef int (__stdcall *PFN_GrannyGetCurrentTime)(uint32_t fileCookie, double *outTime);
typedef int (__stdcall *PFN_GrannyHasControlExpired)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t ctrlHandle, uint32_t *outExpired);

typedef int (__stdcall *PFN_GrannyAdvanceTime)(uint32_t fileCookie, double dt);

typedef int (__stdcall *PFN_GrannyAddControlledAnimation)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t animFileCookie, uint32_t animObjCookie, uint32_t *outCtrl);
typedef int (__stdcall *PFN_GrannyAddControlledRebasedAnimation)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t animFileCookie, uint32_t animObjCookie, uint32_t baseFileCookie, uint32_t baseObjCookie, float blendTime, uint32_t *outCtrl, int unk);
typedef int (__stdcall *PFN_GrannyAddControlledPose)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t poseFileCookie, uint32_t poseObjCookie, float weight, float blendTime, uint32_t *outCtrl);
typedef int (__stdcall *PFN_GrannyReleaseControlledAnimation)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t ctrlHandle);
typedef int (__stdcall *PFN_GrannyRemoveControlledAnimation)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t ctrlHandle);

typedef int (__stdcall *PFN_GrannyGetBoneCount)(uint32_t fileCookie, uint32_t modelObjCookie, int *outCount);
typedef int (__stdcall *PFN_GrannyGetBoneIndexFromName)(uint32_t fileCookie, uint32_t modelObjCookie, const char *boneName, int *outIndex);
/* Test case validation */
#define GRANNY_TRANSFORM_STATE_DWORDS 55  /* 0xDC bytes */
typedef int (__stdcall *PFN_GrannyGetBoneState)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t boneIdx, uint32_t flags, void *outTransformState);
typedef int (__stdcall *PFN_GrannyGetBoneTreeState)(uint32_t fileCookie, uint32_t seqObjCookie, uint32_t boneIdx, uint32_t flags, void *outTransformState);

typedef int (__stdcall *PFN_GrannyOpenPose)(uint32_t fileCookie, int boneCount, uint32_t *outPoseHandle);
typedef int (__stdcall *PFN_GrannyClosePose)(uint32_t fileCookie, uint32_t poseObjCookie);
typedef int (__stdcall *PFN_GrannySetPoseBoneName)(uint32_t fileCookie, uint32_t poseObjCookie, int boneIdx, const char *name);
typedef int (__stdcall *PFN_GrannySetPoseBoneScaleShearM)(uint32_t fileCookie, uint32_t poseObjCookie, int boneIdx, const float *scaleShear3x3, uint32_t operation);

typedef int (__stdcall *PFN_GrannyWearSequence)(uint32_t parentSeqFileCookie, uint32_t parentSeqObjCookie, uint32_t childSeqFileCookie, uint32_t childSeqObjCookie);
typedef int (__stdcall *PFN_GrannyStopWearingSequence)(uint32_t parentSeqFileCookie, uint32_t parentSeqObjCookie);
typedef int (__stdcall *PFN_GrannyAttachSequence)(uint32_t childSeqFileCookie, uint32_t childSeqObjCookie, int childBoneIdx, uint32_t parentSeqFileCookie, uint32_t parentSeqObjCookie, int parentBoneIdx, int dof1, int dof2);
typedef int (__stdcall *PFN_GrannyDetachSequence)(uint32_t childSeqFileCookie, uint32_t childSeqObjCookie);

typedef int (__stdcall *PFN_GrannyAllowTextureFormat)(uint32_t fileCookie, int formatIdx);
typedef int (__stdcall *PFN_GrannyGetNewTexturesLeft)(uint32_t fileCookie, int *outCount);
typedef int (__stdcall *PFN_GrannyLockNextNewTexture)(uint32_t fileCookie, void *outTextureStruct);
typedef int (__stdcall *PFN_GrannyUnlockNewTexture)(void *textureState, uint32_t userTextureCookie);
typedef int (__stdcall *PFN_GrannyGetExpiredTexturesLeft)(uint32_t fileCookie, int *outCount);
typedef int (__stdcall *PFN_GrannyGetNextExpiredTextureCookie)(uint32_t fileCookie, void **outCookie);

typedef int (__stdcall *PFN_GrannyLockSequenceForRendering)(uint32_t fileCookie, uint32_t seqObjCookie, int flags, void *outLockStruct);
typedef int (__stdcall *PFN_GrannyGetRenderingStatesLeft)(uint32_t fileCookie, uint32_t seqObjCookie, int *outCount);
typedef int (__stdcall *PFN_GrannyLockNextRenderingState)(uint32_t fileCookie, uint32_t seqObjCookie, void *outStateStruct);
typedef int (__stdcall *PFN_GrannyUnlockRenderingState)(void *stateStruct);
typedef int (__stdcall *PFN_GrannyUnlockRendering)(uint32_t fileCookie, uint32_t seqObjCookie);

/* Test case validation */
typedef int (__stdcall *PFN_GrannyGetNewMeshesLeft)(uint32_t fileCookie, uint32_t *outCount);
typedef int (__stdcall *PFN_GrannyLockNextNewMesh)(uint32_t fileCookie, uint32_t flags, void *outMeshStruct);
typedef int (__stdcall *PFN_GrannyUnlockNewMesh)(const void *meshState, uint32_t flags);
typedef int (__stdcall *PFN_GrannyGetExpiredMeshesLeft)(uint32_t fileCookie, uint32_t *outCount);
typedef int (__stdcall *PFN_GrannyGetNextExpiredMeshCookie)(uint32_t fileCookie, uint32_t *outCookie);
typedef int (__stdcall *PFN_GrannyRenewAllMeshes)(uint32_t fileCookie);

typedef int (__stdcall *PFN_GrannyLockSequenceForRayIntersection)(uint32_t fileCookie, uint32_t seqObjCookie, const float *rayOrigin, const float *rayDir, void *outLockStruct);
/* All three take the granny_sequence returned by LockSequenceForRayIntersection
   (file cookie + object cookie), NOT the ray vectors. The byte counts happen to
   match either way (@12/@12/@8), so the old declarations linked and ran but fed
   float pointers in as cookies and got GrannyInvalidHandle every time. */
typedef int (__stdcall *PFN_GrannyGetIntersectionsLeft)(uint32_t fileCookie, uint32_t objCookie, uint32_t *outCount);
typedef int (__stdcall *PFN_GrannyGetNextIntersection)(uint32_t fileCookie, uint32_t objCookie, void *outIntersection);
typedef int (__stdcall *PFN_GrannyUnlockIntersection)(uint32_t fileCookie, uint32_t objCookie);

/* Global function table loaded dynamically */
typedef struct GrannyApi {
  HMODULE hModule;
  PFN_GrannyOpenVersion OpenVersion;
  PFN_GrannyClose Close;
  PFN_GrannyExplainErrorCode ExplainErrorCode;
  PFN_GrannySetFilesytem SetFilesystem;
  PFN_GrannyResetFilesystem ResetFilesystem;
  PFN_GrannyOpenModel OpenModel;
  PFN_GrannyCloseModel CloseModel;
  PFN_GrannyTransformModel TransformModel;
  PFN_GrannyOpenAnimation OpenAnimation;
  PFN_GrannyCloseAnimation CloseAnimation;
  PFN_GrannyTransformAnimation TransformAnimation;
  PFN_GrannySetAnimationParameter SetAnimationParameter;
  PFN_GrannyGetAnimationParameter GetAnimationParameter;
  PFN_GrannyOpenSequence OpenSequence;
  PFN_GrannyOpenInvisibleSequence OpenInvisibleSequence;
  PFN_GrannyCloseSequence CloseSequence;
  PFN_GrannySetSequenceEnabled SetSequenceEnabled;
  PFN_GrannySetSequencePosition SetSequencePosition;
  PFN_GrannySetSequenceOrientationM SetSequenceOrientationM;
  PFN_GrannySetSequenceAccumulating SetSequenceAccumulating;
  PFN_GrannyGetCurrentTime GetCurrentTime;
  PFN_GrannyHasControlExpired HasControlExpired;
  PFN_GrannyAdvanceTime AdvanceTime;
  PFN_GrannyAddControlledAnimation AddControlledAnimation;
  PFN_GrannyAddControlledRebasedAnimation AddControlledRebasedAnimation;
  PFN_GrannyAddControlledPose AddControlledPose;
  PFN_GrannyReleaseControlledAnimation ReleaseControlledAnimation;
  PFN_GrannyRemoveControlledAnimation RemoveControlledAnimation;
  PFN_GrannyGetBoneCount GetBoneCount;
  PFN_GrannyGetBoneIndexFromName GetBoneIndexFromName;
  PFN_GrannyGetBoneState GetBoneState;
  PFN_GrannyGetBoneTreeState GetBoneTreeState;
  PFN_GrannyOpenPose OpenPose;
  PFN_GrannyClosePose ClosePose;
  PFN_GrannySetPoseBoneName SetPoseBoneName;
  PFN_GrannySetPoseBoneScaleShearM SetPoseBoneScaleShearM;
  PFN_GrannyWearSequence WearSequence;
  PFN_GrannyStopWearingSequence StopWearingSequence;
  PFN_GrannyAttachSequence AttachSequence;
  PFN_GrannyDetachSequence DetachSequence;
  PFN_GrannyAllowTextureFormat AllowTextureFormat;
  PFN_GrannyGetNewTexturesLeft GetNewTexturesLeft;
  PFN_GrannyLockNextNewTexture LockNextNewTexture;
  PFN_GrannyUnlockNewTexture UnlockNewTexture;
  PFN_GrannyGetExpiredTexturesLeft GetExpiredTexturesLeft;
  PFN_GrannyGetNextExpiredTextureCookie GetNextExpiredTextureCookie;
  PFN_GrannyLockSequenceForRendering LockSequenceForRendering;
  PFN_GrannyGetRenderingStatesLeft GetRenderingStatesLeft;
  PFN_GrannyLockNextRenderingState LockNextRenderingState;
  PFN_GrannyUnlockRenderingState UnlockRenderingState;
  PFN_GrannyUnlockRendering UnlockRendering;
  PFN_GrannyGetNewMeshesLeft GetNewMeshesLeft;
  PFN_GrannyLockNextNewMesh LockNextNewMesh;
  PFN_GrannyUnlockNewMesh UnlockNewMesh;
  PFN_GrannyGetExpiredMeshesLeft GetExpiredMeshesLeft;
  PFN_GrannyGetNextExpiredMeshCookie GetNextExpiredMeshCookie;
  PFN_GrannyRenewAllMeshes RenewAllMeshes;
  PFN_GrannyLockSequenceForRayIntersection LockSequenceForRayIntersection;
  PFN_GrannyGetIntersectionsLeft GetIntersectionsLeft;
  PFN_GrannyGetNextIntersection GetNextIntersection;
  PFN_GrannyUnlockIntersection UnlockIntersection;
} GrannyApi;

int LoadGrannyApi(const char *dllPath, GrannyApi *api);

/* Opens a Granny session with standard initialization strings. */
int OpenGrannySession(GrannyApi *api, uint32_t *outFileCookie);
void FreeGrannyApi(GrannyApi *api);

/* Helpers to print floating points deterministically to avoid last-ulp string noise */
void PrintFloat(const char *prefix, float val);
void PrintVector3(const char *prefix, const float *v);
void PrintMatrix3x3(const char *prefix, const float *m);
void PrintMatrix4x4(const char *prefix, const float *m);

#ifdef __cplusplus
}
#endif

#endif /* TESTS_COMMON_TEST_COMMON_H */
