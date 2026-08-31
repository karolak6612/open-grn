/* Test case validation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "test_common.h"

#define STEP_DT 0.0166667   /* 60fps, so loop wraps land off the frame grid */
#define FRAMES  400         /* several full cycles of any of these clips */

static uint32_t g_fc;
static uint32_t g_worn[3][2];

/* Test case validation */
static void FrameStats(GrannyApi *api, uint32_t seq, uint32_t boneCount,
                       double *outExtent, double *outWorstQ, int *outBad) {
  double mn[3], mx[3];
  double worst = 0.0;
  int bad = 0;
  int seeded = 0;
  for (int k = 0; k < 3; ++k) { mn[k] = 0.0; mx[k] = 0.0; }

  for (uint32_t b = 0; b < boneCount; ++b) {
    uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
    const float *f = (const float *)st;
    memset(st, 0, sizeof(st));
    if (api->GetBoneState(g_fc, seq, b, 0x1F, st) != 0) { ++bad; continue; }
    for (int k = 0; k < 3; ++k) {
      double v = (double)f[8 + k];
      if (!(v > -3.5e38 && v < 3.5e38)) { ++bad; continue; }
      if (!seeded) { mn[k] = v; mx[k] = v; }
      if (v < mn[k]) mn[k] = v;
      if (v > mx[k]) mx[k] = v;
    }
    seeded = 1;
    {
      /* Test validation */
      double qx = f[0x14], qy = f[0x15], qz = f[0x16], qw = f[0x17];
      double len = sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
      if (len > -3.5e38 && len < 3.5e38) {
        double dev = fabs(len - 1.0);
        if (dev > worst) worst = dev;
      } else {
        ++bad;
      }
    }
  }
  *outExtent = (mx[0] - mn[0]) + (mx[1] - mn[1]) + (mx[2] - mn[2]);
  *outWorstQ = worst;
  *outBad = bad;
}

static void RunLooping(GrannyApi *api, uint32_t modelSeq, uint32_t boneCount,
                       uint32_t attachSeq, const char *animPath) {
  uint32_t ah[2] = {0, 0};
  uint32_t ctrl[4] = {0, 0, 0, 0};
  double prevExtent = 0.0;
  int havePrev = 0;

  printf("\nLOOP %s\n", animPath);
  if (api->OpenAnimation(g_fc, animPath, ah) != 0 || ah[1] == 0) {
    printf("  open FAILED\n");
    return;
  }
  if (api->AddControlledAnimation(g_fc, modelSeq, g_fc, ah[1], ctrl) != 0 ||
      ctrl[1] == 0) {
    printf("  AddCtrl FAILED\n");
    api->CloseAnimation(g_fc, ah[1]);
    return;
  }
  /* Parameter 3 is the period - the number of durations the control plays
     before expiring. Anything above 1 makes ControlAdvanceTime take its fmod
     branch, which is the wrap the report points at. */
  printf("  SetPeriod rc=%d\n",
         api->SetAnimationParameter(g_fc, modelSeq, ctrl[2], 3, 100.0));
  for (uint32_t p = 0; p < 4; ++p) {
    double v = -1.0;
    int rc = api->GetAnimationParameter(g_fc, modelSeq, ctrl[2], p, &v);
    printf("  param[%u] rc=%d val=%.4f\n", p, rc, v);
  }

  for (int frame = 0; frame < FRAMES; ++frame) {
    double extent = 0.0, worstQ = 0.0;
    int bad = 0;
    FrameStats(api, modelSeq, boneCount, &extent, &worstQ, &bad);

    {
      /* A collapse is a one-frame drop in extent; print the ratio to the
         previous frame so it cannot hide inside an absolute value. */
      double ratio = (havePrev && prevExtent > 1.0) ? (extent / prevExtent) : 1.0;
      double aq = 0.0;
      if (attachSeq != 0) {
        uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
        const float *f = (const float *)st;
        memset(st, 0, sizeof(st));
        if (api->GetBoneState(g_fc, attachSeq, 0, 0x1F, st) == 0) {
          aq = (double)f[8] + (double)f[9] + (double)f[10];
        }
      }
      /* Test case validation */
      double wsum = 0.0;
      for (int k = 0; k < 3; ++k) {
        if (g_worn[k][1] == 0) continue;
        uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
        const float *wf = (const float *)st;
        memset(st, 0, sizeof(st));
        if (api->GetBoneState(g_fc, g_worn[k][1], 1, 0x1F, st) == 0) {
          wsum += (double)wf[8] + (double)wf[9] + (double)wf[10];
        }
      }
      printf("  f=%3d extent=%8.0f ratio=%5.2f qdev=%6.3f bad=%d att=%9.0f worn=%9.0f\n",
             frame, extent, ratio, worstQ, bad, aq, wsum);
      prevExtent = extent;
      havePrev = 1;
    }
    api->AdvanceTime(g_fc, STEP_DT);
  }

  api->RemoveControlledAnimation(g_fc, modelSeq, ctrl[2]);
  api->CloseAnimation(g_fc, ah[1]);
}

int main(int argc, char **argv) {
  static const char *kClips[] = {
    "GRN_assets/DAEM_RUN_2WAFFEN.grn",
    "GRN_assets/DAEM_IDLE_1H.grn",
    "GRN_assets/DAEM_WALK_2WAFFEN.grn",
    "GRN_assets/DELV_RUN_1H.grn",
  };
  GrannyApi api;
  uint32_t mh[2] = {0, 0}, sh[2] = {0, 0};
  uint32_t wh[2] = {0, 0}, wseq[2] = {0, 0};
  int boneCountI = 0;
  uint32_t boneCount = 0;

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Animation Looping + Attachment Oracle Test ===\n");
  printf("OpenVersion rc=%d\n", OpenGrannySession(&api, &g_fc));
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(g_fc, f);

  if (api.OpenModel(g_fc, "GRN_assets/DAEMONIA.grn", mh) != 0 || mh[1] == 0) {
    printf("model load FAILED\n");
    api.Close(g_fc); FreeGrannyApi(&api); return 0;
  }
  { int n = 0; api.GetNewTexturesLeft(g_fc, &n);
    for (int t = 0; t < n; ++t) { uint32_t ts[32]; memset(ts, 0, sizeof(ts));
      api.LockNextNewTexture(g_fc, ts); api.UnlockNewTexture(ts, 0x5000 + t); } }
  api.OpenSequence(g_fc, mh[1], sh);
  if (sh[1] == 0) { printf("sequence FAILED\n"); api.Close(g_fc); FreeGrannyApi(&api); return 0; }

  api.GetBoneCount(g_fc, sh[1], &boneCountI);
  boneCount = (uint32_t)(boneCountI > 0 ? boneCountI : 0);
  if (boneCount > 24) boneCount = 24;
  printf("model=DAEMONIA.grn bones=%d sampled=%u dt=%.5f frames=%d\n",
         boneCountI, boneCount, STEP_DT, FRAMES);

  /* A weapon attached to a hand bone - the flickering item in the report. */
  if (api.OpenModel(g_fc, "GRN_assets/SeraWindslicer.grn", wh) == 0 && wh[1] != 0) {
    int n = 0; api.GetNewTexturesLeft(g_fc, &n);
    for (int t = 0; t < n; ++t) { uint32_t ts[32]; memset(ts, 0, sizeof(ts));
      api.LockNextNewTexture(g_fc, ts); api.UnlockNewTexture(ts, 0x6000 + t); }
    api.OpenSequence(g_fc, wh[1], wseq);
    if (wseq[1] != 0) {
      printf("attach rc=%d\n",
             api.AttachSequence(g_fc, wseq[1], 0, g_fc, sh[1], 20, 0, 0));
    }
  }
  printf("weapon seq=%s\n", wseq[1] ? "ok" : "none");

  /* Worn armour on the ANIMATED character. Worn pieces resolve their bones
     through the wearer's skeleton via the per-wear binding table, so this
     is the path that a looping animation drives every frame. */
  {
    static const char *kWorn[] = {
      "GRN_assets/DAEMONIA_ARMOR01_BODY.grn",
      "GRN_assets/DAEMONIA_ARMOR01_ARMS.grn",
      "GRN_assets/DAEMONIA_ARMOR01_LEGS.grn",
    };
    for (size_t k = 0; k < sizeof(kWorn) / sizeof(kWorn[0]); ++k) {
      uint32_t im[2] = {0, 0};
      if (api.OpenModel(g_fc, kWorn[k], im) != 0 || im[1] == 0) continue;
      { int n = 0; api.GetNewTexturesLeft(g_fc, &n);
        for (int t = 0; t < n; ++t) { uint32_t ts[32]; memset(ts, 0, sizeof(ts));
          api.LockNextNewTexture(g_fc, ts); api.UnlockNewTexture(ts, 0x7000 + (int)k * 16 + t); } }
      if (api.OpenSequence(g_fc, im[1], &g_worn[k][0]) != 0) continue;
      if (g_worn[k][1] == 0) continue;
      printf("wear %s rc=%d\n", kWorn[k],
             api.WearSequence(g_fc, g_worn[k][1], g_fc, sh[1]));
    }
  }

  for (size_t i = 0; i < sizeof(kClips) / sizeof(kClips[0]); ++i) {
    RunLooping(&api, sh[1], boneCount, wseq[1], kClips[i]);
  }

  if (wseq[1]) api.CloseSequence(g_fc, wseq[1]);
  if (wh[1]) api.CloseModel(g_fc, wh[1]);
  api.CloseSequence(g_fc, sh[1]);
  api.CloseModel(g_fc, mh[1]);
  api.Close(g_fc);
  FreeGrannyApi(&api);
  return 0;
}