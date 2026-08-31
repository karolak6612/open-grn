#include "../common/test_common.h"

/* Verify handle validity. */
/* Test case validation */
int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path>\n", argv[0]);
    return 1;
  }

  const char *modelFixture = "GRN_assets/ZOMBIE.grn";
  const char *animFixture = "GRN_assets/ZOMB_WALK_BH.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Animation Blending & Control Hierarchy Oracle Test ===\n");

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, modelFixture, modelHandle);
  printf("OpenModel: rc=%d\n", rc);

  uint32_t animHandle[2] = {0, 0};
  rc = api.OpenAnimation(fileCookie, animFixture, animHandle);
  printf("OpenAnimation: rc=%d\n", rc);

  uint32_t seqHandle[2] = {0, 0};
  rc = api.OpenSequence(fileCookie, modelHandle[1], seqHandle);
  printf("OpenSequence: rc=%d\n", rc);

  if (seqHandle[1] != 0 && animHandle[1] != 0) {
    /* Step 1: Add Controlled Animation */
    uint32_t ctrl1[4] = {0, 0, 0, 0};
    rc = api.AddControlledAnimation(fileCookie, seqHandle[1], fileCookie, animHandle[1], ctrl1);
    printf("AddControlledAnimation: rc=%d validCtrl=%d\n", rc, ctrl1[2] != 0);

    /* Step 2: Add Controlled Rebased Animation */
    uint32_t ctrl2[4] = {0, 0, 0, 0};
    rc = api.AddControlledRebasedAnimation(fileCookie, seqHandle[1], fileCookie, animHandle[1], fileCookie, animHandle[1], 0.2f, ctrl2, 0);
    printf("AddControlledRebasedAnimation: rc=%d validCtrl=%d\n", rc, ctrl2[2] != 0);

    /* Step 3: Add Controlled Procedural Pose */
    uint32_t poseHandle[2] = {0, 0};
    rc = api.OpenPose(fileCookie, 10, poseHandle);
    printf("OpenPose: rc=%d\n", rc);

    if (poseHandle[1] != 0) {
      uint32_t ctrlPose[4] = {0, 0, 0, 0};
      rc = api.AddControlledPose(fileCookie, seqHandle[1], fileCookie, poseHandle[1], 0.5f, 0.1f, ctrlPose);
      printf("AddControlledPose: rc=%d validCtrl=%d\n", rc, ctrlPose[2] != 0);

      /* Step 4: Advance simulation clock with blended controls */
      for (int i = 0; i < 3; ++i) {
        rc = api.AdvanceTime(fileCookie, 0.033333);
        printf("AdvanceTime step %d: rc=%d\n", i, rc);
      }

      /* Step 5: Release / Remove controls */
      if (ctrlPose[2] != 0) {
        rc = api.ReleaseControlledAnimation(fileCookie, seqHandle[1], ctrlPose[2]);
        printf("ReleaseControlledAnimation(pose): rc=%d\n", rc);
      }
      api.ClosePose(fileCookie, poseHandle[1]);
    }

    if (ctrl1[2] != 0) {
      rc = api.RemoveControlledAnimation(fileCookie, seqHandle[1], ctrl1[2]);
      printf("RemoveControlledAnimation(ctrl1): rc=%d\n", rc);
    }
    if (ctrl2[2] != 0) {
      rc = api.ReleaseControlledAnimation(fileCookie, seqHandle[1], ctrl2[2]);
      printf("ReleaseControlledAnimation(ctrl2): rc=%d\n", rc);
    }

    api.CloseSequence(fileCookie, seqHandle[1]);
  }

  if (animHandle[1] != 0) api.CloseAnimation(fileCookie, animHandle[1]);
  if (modelHandle[1] != 0) api.CloseModel(fileCookie, modelHandle[1]);
  api.Close(fileCookie);
  FreeGrannyApi(&api);
  return 0;
}