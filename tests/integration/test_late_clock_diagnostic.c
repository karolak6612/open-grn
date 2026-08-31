/* Focused diagnostic: why does the replacement DLL freeze animations
 * after many clips have been played? Tests a SINGLE clip at a late
 * file clock by advancing time first, then adding the animation.
 *
 * Hypothesis: the ADSR weight or elapsed-time calculation breaks
 * when Start time is large (e.g. 40+ seconds into the file).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

#define STEP_DT  (1.0 / 30.0)

static uint32_t g_fc;

static double PoseChecksum(GrannyApi *api, uint32_t seq, uint32_t boneCount) {
  double sum = 0.0;
  for (uint32_t b = 0; b < boneCount; ++b) {
    uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
    const float *f = (const float *)st;
    memset(st, 0, sizeof(st));
    if (api->GetBoneState(g_fc, seq, b, 0x1F, st) != 0) continue;
    for (int k = 8; k <= 10; ++k) {
      float v = f[k];
      if (v > -1e30f && v < 1e30f)
        sum += (double)v;
    }
  }
  return sum;
}

int main(int argc, char **argv) {
  GrannyApi api;
  uint32_t mh[2] = {0, 0};
  uint32_t sh[2] = {0, 0};
  int boneCountI = 0;
  uint32_t boneCount = 0;

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Late-Clock Animation Diagnostic ===\n");
  printf("OpenVersion rc=%d\n", OpenGrannySession(&api, &g_fc));
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(g_fc, f);

  if (api.OpenModel(g_fc, "GRN_assets/DARKELVE.grn", mh) != 0 || mh[1] == 0) {
    printf("model load FAILED\n");
    api.Close(g_fc); FreeGrannyApi(&api); return 0;
  }
  { int n = 0; api.GetNewTexturesLeft(g_fc, &n);
    for (int t = 0; t < n; ++t) { uint32_t ts[32]; memset(ts, 0, sizeof(ts));
      api.LockNextNewTexture(g_fc, ts); api.UnlockNewTexture(ts, 0x4000 + t); } }
  api.OpenSequence(g_fc, mh[1], sh);
  if (sh[1] == 0) { printf("sequence FAILED\n"); api.Close(g_fc); FreeGrannyApi(&api); return 0; }

  api.GetBoneCount(g_fc, sh[1], &boneCountI);
  boneCount = (uint32_t)(boneCountI > 0 ? boneCountI : 0);
  if (boneCount > 24) boneCount = 24;
  printf("model=DARKELVE.grn bones=%u\n", boneCount);

  /* Test at different file clock offsets to find where it breaks */
  double offsets[] = { 0.0, 5.0, 10.0, 20.0, 30.0, 40.0, 50.0, 100.0 };
  int nOffsets = sizeof(offsets) / sizeof(offsets[0]);

  for (int oi = 0; oi < nOffsets; ++oi) {
    double targetClock = offsets[oi];

    /* Advance file clock to target offset (from wherever we are now) */
    {
      double curClock = -1.0;
      api.GetCurrentTime(g_fc, &curClock);
      double advance = targetClock - curClock;
      if (advance > 0.0) {
        api.AdvanceTime(g_fc, advance);
      }
    }

    {
      double curClock = -1.0;
      api.GetCurrentTime(g_fc, &curClock);
      printf("\n--- Test at clock=%.1f (actual=%.4f) ---\n", targetClock, curClock);
    }

    /* Open and play DELV_ATTACK_1H_A.grn */
    {
      uint32_t ah[2] = {0, 0};
      uint32_t ctrl[4] = {0, 0, 0, 0};

      if (api.OpenAnimation(g_fc, "GRN_assets/DELV_ATTACK_1H_A.grn", ah) != 0 || ah[1] == 0) {
        printf("  openAnim FAILED\n");
        continue;
      }
      int rcAdd = api.AddControlledAnimation(g_fc, sh[1], g_fc, ah[1], ctrl);
      printf("  AddCtrl rc=%d valid=%d\n", rcAdd, ctrl[1] != 0);

      /* Print parameters */
      for (uint32_t p = 0; p <= 3; ++p) {
        double v = -12345.0;
        int rc = api.GetAnimationParameter(g_fc, sh[1], ctrl[1], p, &v);
        printf("  param[%u] rc=%d val=%.6f\n", p, rc, v);
      }

      /* Sample 60 frames */
      double prevSum = 0.0;
      int anyMotion = 0;
      for (int step = 0; step <= 60; ++step) {
        double clock = -1.0;
        api.GetCurrentTime(g_fc, &clock);
        double sum = PoseChecksum(&api, sh[1], boneCount);
        double delta = (step > 0) ? (sum - prevSum) : 0.0;

        if (step <= 5 || step == 30 || step == 45 || step == 60 ||
            (step > 0 && delta != 0.0 && !anyMotion)) {
          printf("  s=%2d clk=%9.3f sum=%12.1f d=%10.1f\n",
                 step, clock, sum, delta);
        }
        if (step > 0 && (delta > 0.001 || delta < -0.001)) anyMotion = 1;
        prevSum = sum;
        api.AdvanceTime(g_fc, STEP_DT);
      }
      printf("  anyMotion=%d\n", anyMotion);

      api.RemoveControlledAnimation(g_fc, sh[1], ctrl[1]);
      api.CloseAnimation(g_fc, ah[1]);
    }
  }

  api.CloseSequence(g_fc, sh[1]);
  api.CloseModel(g_fc, mh[1]);
  api.Close(g_fc);
  FreeGrannyApi(&api);
  return 0;
}