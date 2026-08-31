#include "test_common.h"

int LoadGrannyApi(const char *dllPath, GrannyApi *api) {
  setvbuf(stdout, NULL, _IONBF, 0);

  if (!api || !dllPath) return 0;
  memset(api, 0, sizeof(*api));

  api->hModule = LoadLibraryA(dllPath);
  if (!api->hModule) {
    fprintf(stderr, "Failed to load DLL: %s (error %lu)\n", dllPath, GetLastError());
    return 0;
  }

#define LOAD_PROC(name, export_name) \
  api->name = (PFN_Granny##name)GetProcAddress(api->hModule, export_name); \
  if (!api->name) { \
    fprintf(stderr, "Failed to resolve export: %s\n", export_name); \
    FreeLibrary(api->hModule); \
    return 0; \
  }

  LOAD_PROC(OpenVersion, "_GrannyOpenVersion@20");
  LOAD_PROC(Close, "_GrannyClose@4");
  LOAD_PROC(ExplainErrorCode, "_GrannyExplainErrorCode@8");
  api->SetFilesystem = (PFN_GrannySetFilesytem)GetProcAddress(api->hModule, "_GrannySetFilesytem@20");
  if (!api->SetFilesystem) {
    printf("Failed to resolve export: _GrannySetFilesytem@20\n");
    fflush(stdout);
    FreeLibrary(api->hModule);
    return 0;
  }
  LOAD_PROC(ResetFilesystem, "_GrannyResetFilesystem@4");

  LOAD_PROC(OpenModel, "_GrannyOpenModel@12");
  LOAD_PROC(CloseModel, "_GrannyCloseModel@8");
  LOAD_PROC(TransformModel, "_GrannyTransformModel@16");

  LOAD_PROC(OpenAnimation, "_GrannyOpenAnimation@12");
  LOAD_PROC(CloseAnimation, "_GrannyCloseAnimation@8");
  LOAD_PROC(TransformAnimation, "_GrannyTransformAnimation@16");
  LOAD_PROC(SetAnimationParameter, "_GrannySetAnimationParameter@24");
  LOAD_PROC(GetAnimationParameter, "_GrannyGetAnimationParameter@20");

  LOAD_PROC(OpenSequence, "_GrannyOpenSequence@12");
  LOAD_PROC(OpenInvisibleSequence, "_GrannyOpenInvisibleSequence@8");
  LOAD_PROC(CloseSequence, "_GrannyCloseSequence@8");
  LOAD_PROC(SetSequenceEnabled, "_GrannySetSequenceEnabled@12");
  LOAD_PROC(SetSequencePosition, "_GrannySetSequencePosition@12");
  LOAD_PROC(SetSequenceOrientationM, "_GrannySetSequenceOrientationM@12");
  LOAD_PROC(SetSequenceAccumulating, "_GrannySetSequenceAccumulating@12");
  LOAD_PROC(GetCurrentTime, "_GrannyGetCurrentTime@8");
  LOAD_PROC(HasControlExpired, "_GrannyHasControlExpired@16");
  LOAD_PROC(AdvanceTime, "_GrannyAdvanceTime@12");

  LOAD_PROC(AddControlledAnimation, "_GrannyAddControlledAnimation@20");
  LOAD_PROC(AddControlledRebasedAnimation, "_GrannyAddControlledRebasedAnimation@36");
  LOAD_PROC(AddControlledPose, "_GrannyAddControlledPose@28");
  LOAD_PROC(ReleaseControlledAnimation, "_GrannyReleaseControlledAnimation@12");
  LOAD_PROC(RemoveControlledAnimation, "_GrannyRemoveControlledAnimation@12");

  LOAD_PROC(GetBoneCount, "_GrannyGetBoneCount@12");
  LOAD_PROC(GetBoneIndexFromName, "_GrannyGetBoneIndexFromName@16");
  LOAD_PROC(GetBoneState, "_GrannyGetBoneState@20");
  LOAD_PROC(GetBoneTreeState, "_GrannyGetBoneTreeState@20");

  LOAD_PROC(OpenPose, "_GrannyOpenPose@12");
  LOAD_PROC(ClosePose, "_GrannyClosePose@8");
  LOAD_PROC(SetPoseBoneName, "_GrannySetPoseBoneName@16");
  LOAD_PROC(SetPoseBoneScaleShearM, "_GrannySetPoseBoneScaleShearM@20");

  LOAD_PROC(WearSequence, "_GrannyWearSequence@16");
  LOAD_PROC(StopWearingSequence, "_GrannyStopWearingSequence@8");
  LOAD_PROC(AttachSequence, "_GrannyAttachSequence@32");
  LOAD_PROC(DetachSequence, "_GrannyDetachSequence@8");

  LOAD_PROC(AllowTextureFormat, "_GrannyAllowTextureFormat@8");
  LOAD_PROC(GetNewTexturesLeft, "_GrannyGetNewTexturesLeft@8");
  LOAD_PROC(LockNextNewTexture, "_GrannyLockNextNewTexture@8");
  LOAD_PROC(UnlockNewTexture, "_GrannyUnlockNewTexture@8");
  LOAD_PROC(GetExpiredTexturesLeft, "_GrannyGetExpiredTexturesLeft@8");
  LOAD_PROC(GetNextExpiredTextureCookie, "_GrannyGetNextExpiredTextureCookie@8");

  LOAD_PROC(LockSequenceForRendering, "_GrannyLockSequenceForRendering@16");
  LOAD_PROC(GetRenderingStatesLeft, "_GrannyGetRenderingStatesLeft@12");
  LOAD_PROC(LockNextRenderingState, "_GrannyLockNextRenderingState@12");
  LOAD_PROC(UnlockRenderingState, "_GrannyUnlockRenderingState@4");
  LOAD_PROC(UnlockRendering, "_GrannyUnlockRendering@8");

  LOAD_PROC(GetNewMeshesLeft, "_GrannyGetNewMeshesLeft@8");
  LOAD_PROC(LockNextNewMesh, "_GrannyLockNextNewMesh@12");
  LOAD_PROC(UnlockNewMesh, "_GrannyUnlockNewMesh@8");
  LOAD_PROC(GetExpiredMeshesLeft, "_GrannyGetExpiredMeshesLeft@8");
  LOAD_PROC(GetNextExpiredMeshCookie, "_GrannyGetNextExpiredMeshCookie@8");
  LOAD_PROC(RenewAllMeshes, "_GrannyRenewAllMeshes@4");
  LOAD_PROC(LockSequenceForRayIntersection, "_GrannyLockSequenceForRayIntersection@20");
  LOAD_PROC(GetIntersectionsLeft, "_GrannyGetIntersectionsLeft@12");
  LOAD_PROC(GetNextIntersection, "_GrannyGetNextIntersection@12");
  LOAD_PROC(UnlockIntersection, "_GrannyUnlockIntersection@8");

#undef LOAD_PROC

  return 1;
}

void FreeGrannyApi(GrannyApi *api) {
  if (api && api->hModule) {
    FreeLibrary(api->hModule);
    memset(api, 0, sizeof(*api));
  }
}

static float SanitizeFloat(float v) {
  if (fabsf(v) < 1e-6f) return 0.0f;
  return v;
}

void PrintFloat(const char *prefix, float val) {
  printf("%s: %.6f\n", prefix, SanitizeFloat(val));
}

void PrintVector3(const char *prefix, const float *v) {
  if (!v) {
    printf("%s: (null)\n", prefix);
    return;
  }
  printf("%s: (%.5f, %.5f, %.5f)\n", prefix,
         SanitizeFloat(v[0]), SanitizeFloat(v[1]), SanitizeFloat(v[2]));
}

void PrintMatrix3x3(const char *prefix, const float *m) {
  if (!m) {
    printf("%s: (null)\n", prefix);
    return;
  }
  printf("%s:\n  [%.5f, %.5f, %.5f]\n  [%.5f, %.5f, %.5f]\n  [%.5f, %.5f, %.5f]\n",
         prefix,
         SanitizeFloat(m[0]), SanitizeFloat(m[1]), SanitizeFloat(m[2]),
         SanitizeFloat(m[3]), SanitizeFloat(m[4]), SanitizeFloat(m[5]),
         SanitizeFloat(m[6]), SanitizeFloat(m[7]), SanitizeFloat(m[8]));
}

void PrintMatrix4x4(const char *prefix, const float *m) {
  if (!m) {
    printf("%s: (null)\n", prefix);
    return;
  }
  printf("%s:\n  [%.5f, %.5f, %.5f, %.5f]\n  [%.5f, %.5f, %.5f, %.5f]\n  [%.5f, %.5f, %.5f, %.5f]\n  [%.5f, %.5f, %.5f, %.5f]\n",
         prefix,
         SanitizeFloat(m[0]), SanitizeFloat(m[1]), SanitizeFloat(m[2]), SanitizeFloat(m[3]),
         SanitizeFloat(m[4]), SanitizeFloat(m[5]), SanitizeFloat(m[6]), SanitizeFloat(m[7]),
         SanitizeFloat(m[8]), SanitizeFloat(m[9]), SanitizeFloat(m[10]), SanitizeFloat(m[11]),
         SanitizeFloat(m[12]), SanitizeFloat(m[13]), SanitizeFloat(m[14]), SanitizeFloat(m[15]));
}

int OpenGrannySession(GrannyApi *api, uint32_t *outFileCookie) {
  /* Standard initialization handshake strings. */
  static const char kVersion[] = "1.2b";

  static const char kPlatform[] = "win32";
  static const char kDate[] = "10-4-2000";
  static const char kCopyright[] =
      "(C) Copyright 1999-2000 RAD Game Tools, Inc.  All Rights Reserved.";
  *outFileCookie = 0;
  return api->OpenVersion((uint32_t)(uintptr_t)kVersion,
                          (uint32_t)(uintptr_t)kPlatform,
                          (uint32_t)(uintptr_t)kDate,
                          (uint32_t)(uintptr_t)kCopyright, outFileCookie);
}