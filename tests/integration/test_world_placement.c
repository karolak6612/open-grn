/* World transform and placement validation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static const float kPos[3] = {42000.0f, 186800.0f, 25.0f};
static const float kIdentity3x3[9] = {1,0,0, 0,1,0, 0,0,1};
/* 90 degrees about Z, so an orientation that never reaches the bones is as
   visible in the transcript as a position that never does. */
static const float kRotZ90[9] = {0,1,0, -1,0,0, 0,0,1};

static void DumpBBox(GrannyApi *api, uint32_t fc, uint32_t seq, const char *tag) {
  uint32_t lockBuf[8];
  int count = 0;
  memset(lockBuf, 0, sizeof(lockBuf));
  int rc = api->LockSequenceForRendering(fc, seq, 0x39, lockBuf);
  if (rc != 0) { printf("    %s: lock rc=%d\n", tag, rc); return; }
  api->GetRenderingStatesLeft(fc, seq, &count);
  for (int p = 0; p < count; ++p) {
    uint32_t st[64];
    memset(st, 0, sizeof(st));
    api->LockNextRenderingState(fc, seq, st);
    uint32_t vcount = st[14];
    const float *pos = (const float *)(uintptr_t)st[16];
    if (pos && vcount > 0) {
      float mn[3], mx[3];
      for (int c = 0; c < 3; ++c) { mn[c] = pos[c]; mx[c] = pos[c]; }
      for (uint32_t v = 1; v < vcount; ++v)
        for (int c = 0; c < 3; ++c) {
          float f = pos[(size_t)v * 3 + c];
          if (f < mn[c]) mn[c] = f;
          if (f > mx[c]) mx[c] = f;
        }
      /* Test case validation */
      printf("    %s pass%d: skinned=%u n=%u bbox=[%.0f..%.0f, %.0f..%.0f, %.0f..%.0f]\n",
             tag, p, st[9], vcount, mn[0], mx[0], mn[1], mx[1], mn[2], mx[2]);
    } else {
      printf("    %s pass%d: skinned=%u n=%u <no positions>\n", tag, p, st[9], vcount);
    }
    api->UnlockRenderingState(st);
  }
  api->UnlockRendering(fc, seq);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  const char *v1 = "1.2b", *v2 = "win32", *v3 = "10-4-2000";
  uint32_t fc = 0;
  printf("=== World Placement Oracle Test ===\n");
  printf("OpenVersion rc=%d\n",
         OpenGrannySession(&api, &fc));
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(fc, f);

  struct { const char *model; const char *anim; } kCases[] = {
    { "GRN_assets/SERAPHIM.grn",      "GRN_assets/SERA_IDLE_1H.grn" },
    { "GRN_assets/GIGANT_SPIDER.grn", NULL },
    { "GRN_assets/TATZELANNOY.grn",   NULL },
    { "GRN_assets/ZOMBIE.grn",        "GRN_assets/ZOMB_WALK_BH.grn" },
    /* Test case validation */
    { "GRN_assets/SERAHELMET03.grn",  NULL },
    { "GRN_assets/CROW.grn",          "GRN_assets/CROW_FLY_LOOP.grn" },
    { "GRN_assets/CROW.grn",          NULL },
  };

  for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
    uint32_t mh[2] = {0, 0};
    int rc = api.OpenModel(fc, kCases[i].model, mh);
    { int n = 0; api.GetNewTexturesLeft(fc, &n);
      for (int t = 0; t < n; ++t) { uint32_t ts[32]; memset(ts, 0, sizeof(ts));
        api.LockNextNewTexture(fc, ts); api.UnlockNewTexture(ts, 0x2000 + t); } }
    printf("\nMODEL %s rc=%d\n", kCases[i].model, rc);
    if (rc != 0 || mh[1] == 0) continue;

    uint32_t sh[2] = {0, 0};
    api.OpenSequence(fc, mh[1], sh);
    if (sh[1] == 0) { api.CloseModel(fc, mh[1]); continue; }

    uint32_t ctrl[4] = {0, 0, 0, 0};
    uint32_t ah[2] = {0, 0};
    if (kCases[i].anim) {
      if (api.OpenAnimation(fc, kCases[i].anim, ah) == 0 && ah[1] != 0)
        api.AddControlledAnimation(fc, sh[1], fc, ah[1], ctrl);
    }
    printf("  controlled=%d\n", ctrl[1] != 0);

    /* A: bind pose, never placed - the baseline "local space" shape. */
    DumpBBox(&api, fc, sh[1], "A_unplaced");

    /* B: place, then render WITHOUT an intervening AdvanceTime. This is the
         case where slot +0xEC can still hold the pre-placement value. */
    printf("  SetSequencePosition rc=%d\n", api.SetSequencePosition(fc, sh[1], kPos));
    printf("  SetSequenceOrientationM rc=%d\n",
           api.SetSequenceOrientationM(fc, sh[1], kIdentity3x3));
    DumpBBox(&api, fc, sh[1], "B_placed_noadvance");

    /* C: placement followed by AdvanceTime, then render. */
    printf("  AdvanceTime rc=%d\n", api.AdvanceTime(fc, 0.033333));
    DumpBBox(&api, fc, sh[1], "C_placed_advanced");

    /* D: AdvanceTime first, then re-place, then render - Engine's likely
         per-frame order (advance once globally, then position each entity). */
    api.AdvanceTime(fc, 0.033333);
    api.SetSequencePosition(fc, sh[1], kPos);
    api.SetSequenceOrientationM(fc, sh[1], kRotZ90);
    DumpBBox(&api, fc, sh[1], "D_advance_then_place");

    /* E: another advance, no re-place - does the placement survive? */
    api.AdvanceTime(fc, 0.033333);
    DumpBBox(&api, fc, sh[1], "E_advance_after_place");

    if (ctrl[1]) api.RemoveControlledAnimation(fc, sh[1], ctrl[1]);
    if (ah[1]) api.CloseAnimation(fc, ah[1]);
    api.CloseSequence(fc, sh[1]);
    api.CloseModel(fc, mh[1]);
  }

  api.Close(fc);
  FreeGrannyApi(&api);
  return 0;
}