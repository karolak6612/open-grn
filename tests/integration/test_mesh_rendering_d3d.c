#include "../common/test_common.h"

/* Verify handle validity. */
/* Test case validation */
int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [model.grn] [anim.grn]\n", argv[0]);
    return 1;
  }

  const char *modelFixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMBIE.grn";
  const char *animFixture = (argc >= 4) ? argv[3] : "GRN_assets/ZOMB_WALK_BH.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Direct3D Mesh Rendering Submission Oracle Test ===\n");
  printf("Model fixture: %s\n", modelFixture);
  printf("Anim fixture:  %s\n", animFixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, modelFixture, modelHandle);
  printf("OpenModel: rc=%d\n", rc);

  uint32_t animHandle[2] = {0, 0};
  rc = api.OpenAnimation(fileCookie, animFixture, animHandle);
  printf("OpenAnimation: rc=%d\n", rc);

  if (rc == 0 && modelHandle[1] != 0) {
    uint32_t seqHandle[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, modelHandle[1], seqHandle);
    printf("OpenSequence: rc=%d\n", rc);

    if (seqHandle[1] != 0) {
      uint32_t ctrl[4] = {0, 0, 0, 0};
      if (animHandle[1] != 0) {
        rc = api.AddControlledAnimation(fileCookie, seqHandle[1], fileCookie, animHandle[1], ctrl);
        printf("AddControlledAnimation: rc=%d validCtrl=%d\n", rc, ctrl[2] != 0);
      }

      /* Test rendering over 3 animation simulation steps */
      for (int frame = 0; frame < 3; ++frame) {
        if (frame > 0) {
          rc = api.AdvanceTime(fileCookie, 0.033333);
          printf("Frame %d: AdvanceTime rc=%d\n", frame, rc);
        }

        /* Step 1: Lock Sequence for Rendering with Engine flags (0x39 = 57) */
        uint32_t lockBuffer[8];
        memset(lockBuffer, 0, sizeof(lockBuffer));
        rc = api.LockSequenceForRendering(fileCookie, seqHandle[1], 0x39, lockBuffer);
        printf("Frame %d: LockSequenceForRendering rc=%d\n", frame, rc);

        /* Step 2: Query number of render states / mesh chunks */
        int stateCount = 0;
        rc = api.GetRenderingStatesLeft(fileCookie, seqHandle[1], &stateCount);
        printf("Frame %d: GetRenderingStatesLeft count=%d\n", frame, stateCount);

        /* Step 3: Iterate each rendering state */
        for (int s = 0; s < stateCount; ++s) {
          /* Test case validation */
          uint32_t rawState[64];
          memset(rawState, 0, sizeof(rawState));
          rc = api.LockNextRenderingState(fileCookie, seqHandle[1], rawState);
          uint32_t vcount = rawState[0x0E];
          uint32_t tris = rawState[0x2C];
          const float *verts = (const float *)(uintptr_t)rawState[0x10];
          const float *normals = (const float *)(uintptr_t)rawState[0x28];
          const float *uvs = (const float *)(uintptr_t)rawState[0x22];
          const uint16_t *indices = (const uint16_t *)(uintptr_t)rawState[0x2E];
          printf("  State %d: LockNext rc=%d vcount=%u tris=%u\n",
                 s, rc, vcount, tris);

          if (verts && vcount > 0) {
            printf("    V0: (%.4f, %.4f, %.4f)\n", verts[0], verts[1], verts[2]);
            if (vcount > 1)
              printf("    V1: (%.4f, %.4f, %.4f)\n", verts[3], verts[4], verts[5]);
          }
          if (normals && vcount > 0) {
            printf("    N0: (%.4f, %.4f, %.4f)\n", normals[0], normals[1], normals[2]);
          }
          if (uvs && vcount > 0) {
            printf("    UV0: (%.4f, %.4f)\n", uvs[0], uvs[1]);
          }
          if (indices && tris > 0) {
            printf("    Tri0 indices: (%u, %u, %u)\n",
                   indices[0], indices[1], indices[2]);
          }

          /* Unlock individual rendering state */
          rc = api.UnlockRenderingState(rawState);
          printf("  State %d: UnlockState rc=%d\n", s, rc);
        }

        /* Step 4: Unlock sequence rendering */
        rc = api.UnlockRendering(fileCookie, seqHandle[1]);
        printf("Frame %d: UnlockRendering rc=%d\n", frame, rc);
      }

      if (ctrl[2] != 0) {
        api.RemoveControlledAnimation(fileCookie, seqHandle[1], ctrl[2]);
      }
      api.CloseSequence(fileCookie, seqHandle[1]);
    }

    if (animHandle[1] != 0) api.CloseAnimation(fileCookie, animHandle[1]);
    api.CloseModel(fileCookie, modelHandle[1]);
  }

  /* Test case validation */
  {
    uint32_t newMeshes = 0;
    int mrc = api.GetNewMeshesLeft(fileCookie, &newMeshes);
    printf("GetNewMeshesLeft: rc=%d count=%u\n", mrc, newMeshes);

    for (uint32_t m = 0; m < newMeshes && m < 4; ++m) {
      uint32_t meshState[64];
      memset(meshState, 0, sizeof(meshState));
      mrc = api.LockNextNewMesh(fileCookie, 0, meshState);
      printf("  LockNextNewMesh[%u]: rc=%d\n", m, mrc);
      mrc = api.UnlockNewMesh(meshState, 0);
      printf("  UnlockNewMesh[%u]: rc=%d\n", m, mrc);
    }

    uint32_t expired = 0;
    mrc = api.GetExpiredMeshesLeft(fileCookie, &expired);
    printf("GetExpiredMeshesLeft: rc=%d count=%u\n", mrc, expired);

    uint32_t expiredCookie = 0;
    mrc = api.GetNextExpiredMeshCookie(fileCookie, &expiredCookie);
    printf("GetNextExpiredMeshCookie: rc=%d valid=%d\n",
           mrc, expiredCookie != 0);

    mrc = api.RenewAllMeshes(fileCookie);
    printf("RenewAllMeshes: rc=%d\n", mrc);
  }

  api.Close(fileCookie);
  FreeGrannyApi(&api);
  return 0;
}