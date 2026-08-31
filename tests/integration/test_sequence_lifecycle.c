#include "../common/test_common.h"

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [fixture.grn]\n", argv[0]);
    return 1;
  }

  const char *fixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMBIE.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Sequence Lifecycle & Playback Oracle Test ===\n");
  printf("Target fixture: %s\n", fixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  /* Open Model */
  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, fixture, modelHandle);
  printf("OpenModel: rc=%d\n", rc);

  if (rc == 0 && modelHandle[1] != 0) {
    /* Step 1: Open Standard Visible Sequence */
    uint32_t seqHandle[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, modelHandle[1], seqHandle);
    printf("OpenSequence: rc=%d valid=%d\n", rc, (seqHandle[0] != 0 && seqHandle[1] != 0));

    /* Step 2: Open Invisible/Headless Sequence */
    uint32_t invisSeqHandle[2] = {0, 0};
    rc = api.OpenInvisibleSequence(fileCookie, invisSeqHandle);
    printf("OpenInvisibleSequence: rc=%d valid=%d\n", rc, (invisSeqHandle[0] != 0 && invisSeqHandle[1] != 0));

    if (seqHandle[1] != 0) {
      /* Step 3: Set Sequence Position */
      float pos[3] = { 100.0f, 250.5f, -50.0f };
      rc = api.SetSequencePosition(fileCookie, seqHandle[1], pos);
      printf("SetSequencePosition: rc=%d\n", rc);

      /* Step 4: Set Sequence Orientation Matrix (Yaw angle ~45 deg) */
      float angle = 45.0f * (3.14159265f / 180.0f);
      float c = cosf(angle);
      float s = sinf(angle);
      float rotMatrix[9] = {
        c,   -s,  0.0f,
        s,    c,  0.0f,
        0.0f, 0.0f, 1.0f
      };
      rc = api.SetSequenceOrientationM(fileCookie, seqHandle[1], rotMatrix);
      printf("SetSequenceOrientationM: rc=%d\n", rc);

      /* Step 5: Set Sequence Accumulating */
      rc = api.SetSequenceAccumulating(fileCookie, seqHandle[1], 1);
      printf("SetSequenceAccumulating(1): rc=%d\n", rc);

      /* Step 6: Advance Time & Query Current Time */
      for (int step = 0; step < 5; ++step) {
        rc = api.AdvanceTime(fileCookie, 0.033333);
        double curTime = 0.0;
        int rcTime = api.GetCurrentTime(fileCookie, &curTime);
        printf("Step %d: AdvanceTime rc=%d, GetCurrentTime rc=%d time=%.4f\n", step, rc, rcTime, curTime);
      }

      /* Step 7: Set Sequence Enabled toggle */
      rc = api.SetSequenceEnabled(fileCookie, seqHandle[1], 0);
      printf("SetSequenceEnabled(0): rc=%d\n", rc);
      rc = api.SetSequenceEnabled(fileCookie, seqHandle[1], 1);
      printf("SetSequenceEnabled(1): rc=%d\n", rc);

      /* Step 8: Close Sequence */
      rc = api.CloseSequence(fileCookie, seqHandle[1]);
      printf("CloseSequence: rc=%d\n", rc);
    }

    if (invisSeqHandle[1] != 0) {
      rc = api.CloseSequence(fileCookie, invisSeqHandle[1]);
      printf("CloseInvisibleSequence: rc=%d\n", rc);
    }

    rc = api.CloseModel(fileCookie, modelHandle[1]);
    printf("CloseModel: rc=%d\n", rc);
  }

  rc = api.Close(fileCookie);
  printf("Close: rc=%d\n", rc);
  printf("before FreeGrannyApi\n");
  FreeGrannyApi(&api);
  printf("after FreeGrannyApi\n");
  return 0;
}