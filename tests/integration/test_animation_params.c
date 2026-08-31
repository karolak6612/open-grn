#include "../common/test_common.h"

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [anim_fixture.grn]\n", argv[0]);
    return 1;
  }

  const char *animFixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMB_WALK_BH.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Animation Management & Parameters Oracle Test ===\n");
  printf("Target fixture: %s\n", animFixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  /* Step 1: Open Animation Clip */
  uint32_t animHandle[2] = {0, 0};
  rc = api.OpenAnimation(fileCookie, animFixture, animHandle);
  printf("OpenAnimation: rc=%d valid=%d\n", rc, (animHandle[0] != 0 && animHandle[1] != 0));

  if (rc == 0 && animHandle[1] != 0) {
    /* Step 2: Transform Animation */
    float scale[3] = { 1.0f, 1.0f, 1.0f };
    float matrix[9] = {
      1.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 1.0f
    };
    rc = api.TransformAnimation(fileCookie, animHandle[1], scale, matrix);
    printf("TransformAnimation: rc=%d\n", rc);

    /* Animation parameter query and control handle validation. */
    uint32_t apModel[2] = {0, 0};
    rc = api.OpenModel(fileCookie, "GRN_assets/ZOMBIE.grn", apModel);
    printf("OpenModel: rc=%d valid=%d\n", rc, apModel[1] != 0);
    uint32_t apSeq[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, apModel[1], apSeq);
    printf("OpenSequence: rc=%d valid=%d\n", rc, apSeq[1] != 0);
    uint32_t ctrl[4] = {0, 0, 0, 0};
    rc = api.AddControlledAnimation(fileCookie, apSeq[1], fileCookie, animHandle[1], ctrl);
    printf("AddControlledAnimation: rc=%d validCtrl=%d\n", rc, ctrl[2] != 0);

    /* Step 3: Query Animation Parameters (Duration, Loop points, Time) */
    for (int param = 0; param <= 8; ++param) {
      double outVal = 0.0;
      rc = api.GetAnimationParameter(ctrl[0], ctrl[1], ctrl[2], param, &outVal);
      printf("GetAnimationParameter(%d): rc=%d out=%.4f\n", param, rc, outVal);
    }

    /* Step 4: Set Animation Parameters (Playback speed, Easing) */
    rc = api.SetAnimationParameter(ctrl[0], ctrl[1], ctrl[2], 1, 1.5);
    printf("SetAnimationParameter(param 1, 1.5): rc=%d\n", rc);

    rc = api.SetAnimationParameter(ctrl[0], ctrl[1], ctrl[2], 2, 2.0);
    printf("SetAnimationParameter(Speed 2.0): rc=%d\n", rc);

    rc = api.SetAnimationParameter(ctrl[0], ctrl[1], ctrl[2], 3, 1.0);
    printf("SetAnimationParameter(Period 1.0): rc=%d\n", rc);

    for (int param = 0; param <= 8; ++param) {
      double outVal = 0.0;
      rc = api.GetAnimationParameter(ctrl[0], ctrl[1], ctrl[2], param, &outVal);
      printf("After Set, GetAnimationParameter(%d): rc=%d out=%.4f\n", param, rc, outVal);
    }

    if (ctrl[2]) api.RemoveControlledAnimation(fileCookie, apSeq[1], ctrl[2]);
    if (apSeq[1]) api.CloseSequence(fileCookie, apSeq[1]);
    if (apModel[1]) api.CloseModel(fileCookie, apModel[1]);

    /* Step 5: Close Animation */
    rc = api.CloseAnimation(fileCookie, animHandle[1]);
    printf("CloseAnimation: rc=%d\n", rc);
  }

  rc = api.Close(fileCookie);
  printf("Close session: rc=%d\n", rc);

  FreeGrannyApi(&api);
  return 0;
}