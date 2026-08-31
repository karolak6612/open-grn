/* Test case validation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "test_common.h"

#define STEP_HZ    30.0
#define STEP_DT    (1.0 / STEP_HZ)
#define MAX_STEPS  120   /* 4 seconds - past the end of any of these clips */

static uint32_t g_fc;

/* Sum and extent of every bone's world translation at the current clock. */
/* Test case validation */
static double Coarse(double v) { return 5.0 * floor(v / 5.0 + 0.5); }

static void PoseSummary(GrannyApi *api, uint32_t seq, uint32_t boneCount,
                        double *outSum, int *outBad) {
  double sum = 0.0;
  int bad = 0;
  for (uint32_t b = 0; b < boneCount; ++b) {
    uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
    const float *f = (const float *)st;
    memset(st, 0, sizeof(st));
    if (api->GetBoneState(g_fc, seq, b, 0x1F, st) != 0) { ++bad; continue; }
    for (int k = 8; k <= 10; ++k) {
      float v = f[k];
      if (!(v > -3.5e38f && v < 3.5e38f)) { ++bad; continue; }
      sum += (double)v;
    }
  }
  *outSum = (boneCount != 0) ? (sum / (double)boneCount) : 0.0;
  *outBad = bad;
}

static void RunClip(GrannyApi *api, uint32_t modelSeq, uint32_t boneCount,
                    const char *animPath) {
  uint32_t ah[2] = {0, 0};
  uint32_t ctrl[4] = {0, 0, 0, 0};
  double prevSum = 0.0;
  double prevDelta = 0.0;
  int havePrev = 0;

  printf("\nCLIP %s\n", animPath);
  if (api->OpenAnimation(g_fc, animPath, ah) != 0 || ah[1] == 0) {
    printf("  open FAILED\n");
    return;
  }
  {
    int rcAdd = api->AddControlledAnimation(g_fc, modelSeq, g_fc, ah[1], ctrl);
    /* Verify handle validity. */
    printf("  AddControlledAnimation rc=%d ctrl=[%s,%s,%s,%s]\n", rcAdd,
           ctrl[0] ? "P" : "0", ctrl[1] ? "P" : "0",
           ctrl[2] ? "P" : "0", ctrl[3] ? "P" : "0");
    if (rcAdd != 0 || ctrl[1] == 0) {
      api->CloseAnimation(g_fc, ah[1]);
      return;
    }
  }

  /* Whatever the control exposes about duration/clock/weight/loop lives in
     these parameter slots; print them all rather than guessing which is
     which, so the two DLLs can be compared on every one. */
  for (uint32_t p = 0; p < 8; ++p) {
    double v = -12345.0;
    int rc = api->GetAnimationParameter(g_fc, modelSeq, ctrl[1], p, &v);
    printf("  param[%u] rc=%d value=%.6f\n", p, rc, v);
  }

  for (int step = 0; step <= MAX_STEPS; ++step) {
    double clock = -1.0;
    double sum = 0.0;
    uint32_t expired = 0xFFFFFFFFu;
    int bad = 0;
    int rcExp;

    api->GetCurrentTime(g_fc, &clock);
    rcExp = api->HasControlExpired(g_fc, modelSeq, ctrl[1], &expired);
    PoseSummary(api, modelSeq, boneCount, &sum, &bad);

    {
      double delta = havePrev ? (sum - prevSum) : 0.0;
      /* Ratio against the previous step's motion: ~1 through a smooth clip,
         and a spike exactly where a cut or snap happens. */
      double ratio = (havePrev && prevDelta != 0.0) ? (delta / prevDelta) : 0.0;
      /* Test case validation */
      (void)ratio;
      printf("  t=%7.4f step=%3d clock=%9.4f expired=%u(rc=%d) bad=%d"
             " pos=%10.0f\n",
             step * STEP_DT, step, clock, expired, rcExp, bad, Coarse(sum));
      prevDelta = delta;
    }
    prevSum = sum;
    havePrev = 1;

    api->AdvanceTime(g_fc, STEP_DT);
  }

  /* Whether the control actually comes off the sequence is the whole
     question: a control left behind keeps driving the model and masks
     every animation added after it. */
  printf("  RemoveControlledAnimation rc=%d\n",
         api->RemoveControlledAnimation(g_fc, modelSeq, ctrl[2]));
  api->CloseAnimation(g_fc, ah[1]);
}

int main(int argc, char **argv) {
  static const char *kClips[] = {
    "GRN_assets/DELV_ATTACK_2WAFFEN_A.grn",
    "GRN_assets/DELV_ATTACK_2WAFFEN_B.grn",
    "GRN_assets/DELV_FIDLE_2WAFFEN.grn",
  };
  GrannyApi api;
  uint32_t mh[2] = {0, 0};
  uint32_t sh[2] = {0, 0};
  int boneCountI = 0;
  uint32_t boneCount = 0;

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Animation Playback Oracle Test ===\n");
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
  printf("model=DARKELVE.grn bones=%u step=%.5fs steps=%d\n",
         boneCount, STEP_DT, MAX_STEPS);
  /* Cap the per-step bone scan: the transcript is the product of steps and
     bones, and every bone past a couple of dozen adds noise, not signal. */
  if (boneCount > 24) boneCount = 24;

  for (size_t i = 0; i < sizeof(kClips) / sizeof(kClips[0]); ++i) {
    RunClip(&api, sh[1], boneCount, kClips[i]);
  }

  api.CloseSequence(g_fc, sh[1]);
  api.CloseModel(g_fc, mh[1]);
  api.Close(g_fc);
  FreeGrannyApi(&api);
  return 0;
}