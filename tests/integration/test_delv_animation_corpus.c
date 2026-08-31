/* Animation sequence test suite. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "test_common.h"

#define STEP_HZ    30.0
#define STEP_DT    (1.0 / STEP_HZ)
/* 5 seconds — past the end of any single clip plus ADSR release window */
#define MAX_STEPS  150
/* Number of bones to print full per-bone data for */
#define BONE_DETAIL_COUNT 12

static uint32_t g_fc;

/* Print per-bone world translations for a selection of bones. */
/* Test case validation */
static double NoNegZero(double v, double quantum) {
  return (v > -quantum && v < quantum) ? 0.0 : v;
}

/* Test case validation */
static double Coarse(double v) { return 5.0 * floor(v / 5.0 + 0.5); }

static void PrintBoneDetail(GrannyApi *api, uint32_t seq, uint32_t boneCount,
                            int step, double clock) {
  uint32_t limit = boneCount < BONE_DETAIL_COUNT ? boneCount : BONE_DETAIL_COUNT;
  for (uint32_t b = 0; b < limit; ++b) {
    uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
    const float *f = (const float *)st;
    memset(st, 0, sizeof(st));
    int rc = api->GetBoneState(g_fc, seq, b, 0x1F, st);
    if (rc != 0) {
      printf("    b%02u rc=%d\n", b, rc);
      continue;
    }
    /* f[0..2]=pos f[3..6]=quat f[7]=?? f[8..10]=world_pos */
    printf("    b%02u p=(%.0f,%.0f,%.0f) q=(%.2f,%.2f,%.2f,%.2f)\n",
           b, NoNegZero(f[8],0.05), NoNegZero(f[9],0.05), NoNegZero(f[10],0.05), f[3], f[4], f[5], f[6]);
  }
}

/* Summary: sum of all bones' world translations. */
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

static void RunSingleClip(GrannyApi *api, uint32_t modelSeq,
                           uint32_t boneCount, const char *animPath,
                           int detailed) {
  uint32_t ah[2] = {0, 0};
  uint32_t ctrl[4] = {0, 0, 0, 0};
  double prevSum = 0.0;

  printf("\nCLIP %s\n", animPath);
  if (api->OpenAnimation(g_fc, animPath, ah) != 0 || ah[1] == 0) {
    printf("  open FAILED\n");
    return;
  }
  {
    int rcAdd = api->AddControlledAnimation(g_fc, modelSeq, g_fc, ah[1], ctrl);
    printf("  AddCtrl rc=%d valid=%d\n", rcAdd, ctrl[1] != 0);
    if (rcAdd != 0 || ctrl[1] == 0) {
      api->CloseAnimation(g_fc, ah[1]);
      return;
    }
  }

  /* Print key parameters */
  for (uint32_t p = 0; p <= 3; ++p) {
    double v = -12345.0;
    int rc = api->GetAnimationParameter(g_fc, modelSeq, ctrl[2], p, &v);
    printf("  param[%u] rc=%d val=%.6f\n", p, rc, v);
  }

  for (int step = 0; step <= MAX_STEPS; ++step) {
    double clock = -1.0;
    api->GetCurrentTime(g_fc, &clock);

    double sum = PoseChecksum(api, modelSeq, boneCount);
    double delta = (step > 0) ? (sum - prevSum) : 0.0;

    printf("  s=%3d clk=%9.3f mean=%10.0f\n",
           step, clock, Coarse(sum / (double)boneCount));

    /* For the first few test clips, print per-bone detail at key frames:
       start, near middle, near end, and past-end.  For non-detailed clips
       just print at start and near-end to keep transcript manageable. */
    if (detailed) {
      if (step == 0 || step == 15 || step == 25 || step == 30 ||
          step == 35 || step == 40 || step == 45 || step == 50) {
        PrintBoneDetail(api, modelSeq, boneCount, step, clock);
      }
    } else {
      if (step == 0 || step == 30) {
        PrintBoneDetail(api, modelSeq, boneCount, step, clock);
      }
    }

    prevSum = sum;
    api->AdvanceTime(g_fc, STEP_DT);
  }

  printf("  RemoveCtrl rc=%d\n",
         api->RemoveControlledAnimation(g_fc, modelSeq, ctrl[2]));
  api->CloseAnimation(g_fc, ah[1]);
}

/* Test validation */
static void RunChainedClips(GrannyApi *api, uint32_t modelSeq,
                             uint32_t boneCount,
                             const char *clipA, const char *clipB) {
  uint32_t ahA[2] = {0, 0}, ahB[2] = {0, 0};
  uint32_t ctrlA[4] = {0, 0, 0, 0}, ctrlB[4] = {0, 0, 0, 0};

  printf("\nCHAIN %s -> %s\n", clipA, clipB);

  if (api->OpenAnimation(g_fc, clipA, ahA) != 0 || ahA[1] == 0) {
    printf("  openA FAILED\n"); return;
  }
  if (api->OpenAnimation(g_fc, clipB, ahB) != 0 || ahB[1] == 0) {
    printf("  openB FAILED\n");
    api->CloseAnimation(g_fc, ahA[1]); return;
  }

  /* Start clip A */
  {
    int rc = api->AddControlledAnimation(g_fc, modelSeq, g_fc, ahA[1], ctrlA);
    printf("  AddCtrlA rc=%d valid=%d\n", rc, ctrlA[1] != 0);
    if (rc != 0) goto cleanup;
  }

  /* Run clip A for 30 frames (1 second) */
  for (int step = 0; step < 30; ++step) {
    api->AdvanceTime(g_fc, STEP_DT);
  }

  /* Add clip B while A is still running (blending) */
  {
    int rc = api->AddControlledAnimation(g_fc, modelSeq, g_fc, ahB[1], ctrlB);
    printf("  AddCtrlB rc=%d valid=%d\n", rc, ctrlB[1] != 0);
  }

  /* Now run both for 90 more frames (3 seconds) and dump state */
  for (int step = 30; step <= 120; ++step) {
    double clock = -1.0;
    api->GetCurrentTime(g_fc, &clock);
    double sum = PoseChecksum(api, modelSeq, boneCount);
    printf("  s=%3d clk=%9.3f mean=%10.0f\n", step, clock,
         Coarse(sum / (double)boneCount));

    if (step == 30 || step == 45 || step == 60 || step == 90 || step == 120) {
      PrintBoneDetail(api, modelSeq, boneCount, step, clock);
    }
    api->AdvanceTime(g_fc, STEP_DT);
  }

  if (ctrlA[1]) api->RemoveControlledAnimation(g_fc, modelSeq, ctrlA[2]);
  if (ctrlB[1]) api->RemoveControlledAnimation(g_fc, modelSeq, ctrlB[2]);

cleanup:
  api->CloseAnimation(g_fc, ahA[1]);
  api->CloseAnimation(g_fc, ahB[1]);
}

int main(int argc, char **argv) {
  /* ALL DELV animation clips */
  static const char *kAllClips[] = {
    "GRN_assets/DELV_ATTACK_1H_A.grn",
    "GRN_assets/DELV_ATTACK_1H_B.grn",
    "GRN_assets/DELV_ATTACK_1H_KLINGE_A.grn",
    "GRN_assets/DELV_ATTACK_1H_KLINGE_B.grn",
    "GRN_assets/DELV_ATTACK_2H_A.grn",
    "GRN_assets/DELV_ATTACK_2H_B.grn",
    "GRN_assets/DELV_ATTACK_2H_C.grn",
    "GRN_assets/DELV_ATTACK_2H_KLINGE_A.grn",
    "GRN_assets/DELV_ATTACK_2H_KLINGE_B.grn",
    "GRN_assets/DELV_ATTACK_2H_KLINGE_C.grn",
    "GRN_assets/DELV_ATTACK_2WAFFEN_A.grn",
    "GRN_assets/DELV_ATTACK_2WAFFEN_B.grn",
    "GRN_assets/DELV_ATTACK_ARMBRUST_A.grn",
    "GRN_assets/DELV_ATTACK_BH_A.grn",
    "GRN_assets/DELV_ATTACK_BH_B.grn",
    "GRN_assets/DELV_ATTACK_BOGEN_A.grn",
    "GRN_assets/DELV_ATTACK_SPECIAL01.grn",
    "GRN_assets/DELV_ATTACK_SPECIAL02.grn",
    "GRN_assets/DELV_ATTACK_SPECIAL03.grn",
    "GRN_assets/DELV_ATTACK_SPECIAL04.grn",
    "GRN_assets/DELV_ATTACK_SPECIAL05.grn",
    "GRN_assets/DELV_ATTACK_SPECIAL06.grn",
    "GRN_assets/DELV_ATTACK_STAB_A.grn",
    "GRN_assets/DELV_ATTACK_STAB_B.grn",
    "GRN_assets/DELV_ATTACK_WURF_A.grn",
    "GRN_assets/DELV_ATTACK_WURF_B.grn",
    "GRN_assets/DELV_DEFEND_1H.grn",
    "GRN_assets/DELV_DEFEND_2H.grn",
    "GRN_assets/DELV_DEFEND_BH.grn",
    "GRN_assets/DELV_DYING_A.grn",
    "GRN_assets/DELV_DYING_C.grn",
    "GRN_assets/DELV_FIDLE_1H.grn",
    "GRN_assets/DELV_FIDLE_1H_KLINGE.grn",
    "GRN_assets/DELV_FIDLE_2H.grn",
    "GRN_assets/DELV_FIDLE_2H_KLINGE.grn",
    "GRN_assets/DELV_FIDLE_2WAFFEN.grn",
    "GRN_assets/DELV_FIDLE_BH.grn",
    "GRN_assets/DELV_FIDLE_BOGEN.grn",
    "GRN_assets/DELV_FIDLE_STAB.grn",
    "GRN_assets/DELV_FIDLE_WURF.grn",
    "GRN_assets/DELV_FUN_IDLE_1H.grn",
    "GRN_assets/DELV_FUN_IDLE_2H.grn",
    "GRN_assets/DELV_FUN_IDLE_BH.grn",
    "GRN_assets/DELV_HORSE_ATTACK_1H_R.grn",
    "GRN_assets/DELV_HORSE_ATTACK_ARMBRUST.grn",
    "GRN_assets/DELV_HORSE_ATTACK_BOGEN_L.grn",
    "GRN_assets/DELV_HORSE_ATTACK_MAGIC01_L.grn",
    "GRN_assets/DELV_HORSE_ATTACK_MAGIC02_L.grn",
    "GRN_assets/DELV_HORSE_DEATH.grn",
    "GRN_assets/DELV_HORSE_DISMOUNT.grn",
    "GRN_assets/DELV_HORSE_IDLE.grn",
    "GRN_assets/DELV_HORSE_MOUNT.grn",
    "GRN_assets/DELV_HORSE_RIDE.grn",
    "GRN_assets/DELV_IDLE_1H.grn",
    "GRN_assets/DELV_IDLE_ARMBRUST.grn",
    "GRN_assets/DELV_PICKUP.grn",
    "GRN_assets/DELV_RUN_1H.grn",
    "GRN_assets/DELV_RUN_2H.grn",
    "GRN_assets/DELV_RUN_2H_KLINGE.grn",
    "GRN_assets/DELV_RUN_ARMBRUST.grn",
    "GRN_assets/DELV_RUN_BH.grn",
    "GRN_assets/DELV_SPECIAL_HHIT_1H.grn",
    "GRN_assets/DELV_SPECIAL_HHIT_1H_KLINGE.grn",
    "GRN_assets/DELV_SPECIAL_HHIT_2H.grn",
    "GRN_assets/DELV_SPECIAL_HHIT_2H_KLINGE.grn",
    "GRN_assets/DELV_SPECIAL_HHIT_2WAFFEN.grn",
    "GRN_assets/DELV_SPECIAL_HHIT_STAB.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_1H.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_1H_KLINGE.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_2H.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_2H_KLINGE.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_2WAFFEN.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_BH.grn",
    "GRN_assets/DELV_SPECIAL_MGEG_STAB.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_1H.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_1H_KLING.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_2H.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_2H_KLING.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_2WAFFEN.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_BH.grn",
    "GRN_assets/DELV_SPECIAL_MULTI_STAB.grn",
    "GRN_assets/DELV_TALK_A.grn",
    "GRN_assets/DELV_WALK_1H.grn",
    "GRN_assets/DELV_WALK_1H_KLINGE.grn",
    "GRN_assets/DELV_WALK_2H.grn",
    "GRN_assets/DELV_WALK_2H_KLINGE.grn",
    "GRN_assets/DELV_WALK_BH.grn",
    "GRN_assets/DELV_WALK_STAB.grn",
  };

  /* Clips to test with per-bone detail (the reported problem area) */
  static const char *kDetailClips[] = {
    "GRN_assets/DELV_ATTACK_2WAFFEN_A.grn",
    "GRN_assets/DELV_ATTACK_2WAFFEN_B.grn",
    "GRN_assets/DELV_ATTACK_1H_A.grn",
    "GRN_assets/DELV_ATTACK_1H_B.grn",
    "GRN_assets/DELV_FIDLE_2WAFFEN.grn",
    "GRN_assets/DELV_IDLE_1H.grn",
    "GRN_assets/DELV_RUN_1H.grn",
    "GRN_assets/DELV_DYING_A.grn",
  };

  GrannyApi api;
  uint32_t mh[2] = {0, 0};
  uint32_t sh[2] = {0, 0};
  int boneCountI = 0;
  uint32_t boneCount = 0;

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== DELV Animation Corpus Differential Test ===\n");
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
  printf("model=DARKELVE.grn bones=%u step=%.5fs\n", boneCount, STEP_DT);
  /* Cap bone count for summary checksum to keep it manageable */
  if (boneCount > 24) boneCount = 24;

  /* Phase 1: Detailed per-bone testing of the reported problem clips */
  printf("\n=== PHASE 1: Detailed per-bone clips ===\n");
  for (size_t i = 0; i < sizeof(kDetailClips) / sizeof(kDetailClips[0]); ++i) {
    RunSingleClip(&api, sh[1], boneCount, kDetailClips[i], 1);
  }

  /* Phase 2: All DELV clips with summary-level checking */
  printf("\n=== PHASE 2: Full DELV corpus (summary) ===\n");
  for (size_t i = 0; i < sizeof(kAllClips) / sizeof(kAllClips[0]); ++i) {
    RunSingleClip(&api, sh[1], boneCount, kAllClips[i], 0);
  }

  /* Phase 3: Chained animation transitions */
  printf("\n=== PHASE 3: Animation chains ===\n");
  RunChainedClips(&api, sh[1], boneCount,
                  "GRN_assets/DELV_ATTACK_2WAFFEN_A.grn",
                  "GRN_assets/DELV_ATTACK_2WAFFEN_B.grn");
  RunChainedClips(&api, sh[1], boneCount,
                  "GRN_assets/DELV_ATTACK_1H_A.grn",
                  "GRN_assets/DELV_ATTACK_1H_B.grn");
  RunChainedClips(&api, sh[1], boneCount,
                  "GRN_assets/DELV_ATTACK_2H_A.grn",
                  "GRN_assets/DELV_ATTACK_2H_B.grn");
  RunChainedClips(&api, sh[1], boneCount,
                  "GRN_assets/DELV_IDLE_1H.grn",
                  "GRN_assets/DELV_ATTACK_1H_A.grn");

  api.CloseSequence(g_fc, sh[1]);
  api.CloseModel(g_fc, mh[1]);
  api.Close(g_fc);
  FreeGrannyApi(&api);
  printf("\n=== DELV Animation Corpus Complete ===\n");
  return 0;
}