#include "../common/test_common.h"

int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [fixture.grn]\n", argv[0]);
    return 1;
  }

  const char *fixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMBIE.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Skeleton Bones & Hierarchy Oracle Test ===\n");
  printf("Target fixture: %s\n", fixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, fixture, modelHandle);
  printf("OpenModel: rc=%d\n", rc);

  if (rc == 0 && modelHandle[1] != 0) {
    /* Step 1: Instantiate sequence and query bone transforms */
    uint32_t seqHandle[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, modelHandle[1], seqHandle);
    printf("OpenSequence: rc=%d\n", rc);

    if (seqHandle[1] != 0) {
      /* Step 2: Query Bone Count */
      int boneCount = 0;
      rc = api.GetBoneCount(fileCookie, seqHandle[1], &boneCount);
      printf("GetBoneCount: rc=%d count=%d\n", rc, boneCount);

      /* Step 3: Query Engine Standard Hardpoint Bone Indices */
      const char *hardpoints[] = {
        "Bip01 R Hand",
        "Bip01 L Hand",
        "Bip01 R Forearm",
        "Bip01 L Forearm",
        "Bip01 Neck",
        "Bip01 Head",
        "Bip01 Spine2",
        "Bip01 Spine1",
        "Bip01 Pelvis"
      };
      for (int b = 0; b < 9; ++b) {
        int boneIdx = -1;
        rc = api.GetBoneIndexFromName(fileCookie, seqHandle[1], hardpoints[b], &boneIdx);
        printf("GetBoneIndexFromName('%s'): rc=%d index=%d\n", hardpoints[b], rc, boneIdx);
      }

      /* Query bone state for first 5 bones */
      int limit = (boneCount < 5) ? boneCount : 5;
      for (int i = 0; i < limit; ++i) {
        /* Test case validation */
        uint32_t boneState[GRANNY_TRANSFORM_STATE_DWORDS];
        memset(boneState, 0, sizeof(boneState));
        rc = api.GetBoneState(fileCookie, seqHandle[1], (uint32_t)i, 0x1F, boneState);
        {
          const float *bs = (const float *)boneState;
          printf("GetBoneState(bone %d): rc=%d parent=%u pos=[%.4f, %.4f, %.4f]\n",
                 i, rc, boneState[7], bs[8], bs[9], bs[10]);
          PrintMatrix4x4("  Transform", bs + 8);
        }
      }

      /* Step 4: Query full Bone Tree State */
      /* Same shape as GetBoneState plus tree-derived extras selected by the
         upper flag bits: 0x20 bounding radius (dword 0x2A), 0x40 world bounds
         (0x2B/0x2E), 0x80 oriented box (0x31/0x34). */
      uint32_t treeState[GRANNY_TRANSFORM_STATE_DWORDS];
      memset(treeState, 0, sizeof(treeState));
      rc = api.GetBoneTreeState(fileCookie, seqHandle[1], 0, 0xFF, treeState);
      {
        const float *ts = (const float *)treeState;
        printf("GetBoneTreeState: rc=%d pos=[%.4f, %.4f, %.4f] radius=%.4f\n",
               rc, ts[8], ts[9], ts[10], ts[0x2A]);
        printf("  worldBounds min=[%.4f, %.4f, %.4f] max=[%.4f, %.4f, %.4f]\n",
               ts[0x2B], ts[0x2C], ts[0x2D], ts[0x2E], ts[0x2F], ts[0x30]);
      }

      api.CloseSequence(fileCookie, seqHandle[1]);
    }

    /* Step 5: Procedural Pose Bone setup */
    uint32_t poseHandle[2] = {0, 0};
    rc = api.OpenPose(fileCookie, 4, poseHandle);
    printf("OpenPose(4): rc=%d\n", rc);

    if (poseHandle[1] != 0) {
      rc = api.SetPoseBoneName(fileCookie, poseHandle[1], 0, "Bip01_R_Hand");
      printf("SetPoseBoneName(0, 'Bip01_R_Hand'): rc=%d\n", rc);

      float ss[9] = { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f };
      rc = api.SetPoseBoneScaleShearM(fileCookie, poseHandle[1], 0, ss, 0);
      printf("SetPoseBoneScaleShearM(0): rc=%d\n", rc);

      api.ClosePose(fileCookie, poseHandle[1]);
    }

    api.CloseModel(fileCookie, modelHandle[1]);
  }

  api.Close(fileCookie);
  FreeGrannyApi(&api);
  return 0;
}