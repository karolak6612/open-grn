/* Verify bone state transforms. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static const float kPos[3] = {42000.0f, 186800.0f, 25.0f};
static const float kRotZ90[9] = {0,1,0, -1,0,0, 0,0,1};

/* Dumps the granny_transform_state fields Engine would cull on. The 4th
   argument is FLAGS (mask 0x1FF), and the out buffer is 0xDC bytes; dword 7
   is the parent bone index, floats 8..10 are the world position, 0x2A is the
   bounding radius and 0x2B/0x2E the world bounds. */
static void DumpBone(GrannyApi *api, uint32_t fc, uint32_t seq, const char *tag) {
  uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
  memset(st, 0, sizeof(st));
  int rc = api->GetBoneState(fc, seq, 0, 0x1F, st);
  const float *f = (const float *)st;
  printf("    %-22s GetBoneState rc=%d pos=(%.1f, %.1f, %.1f)\n",
         tag, rc, f[8], f[9], f[10]);

  uint32_t ts[GRANNY_TRANSFORM_STATE_DWORDS];
  memset(ts, 0, sizeof(ts));
  rc = api->GetBoneTreeState(fc, seq, 0, 0xFF, ts);
  const float *t = (const float *)ts;
  printf("    %-22s GetBoneTreeState rc=%d pos=(%.1f, %.1f, %.1f) radius=%.1f"
         " bounds=[%.1f..%.1f, %.1f..%.1f]\n",
         tag, rc, t[8], t[9], t[10], t[0x2A],
         t[0x2B], t[0x2E], t[0x2C], t[0x2F]);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  const char *v1 = "1.2b", *v2 = "win32", *v3 = "10-4-2000";
  uint32_t fc = 0;
  printf("=== Bone State After Placement Oracle Test ===\n");
  printf("OpenVersion rc=%d\n",
         OpenGrannySession(&api, &fc));
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(fc, f);

  struct { const char *model; const char *anim; } kCases[] = {
    { "GRN_assets/CROW.grn",          "GRN_assets/CROW_FLY_LOOP.grn" },
    { "GRN_assets/SERAPHIM.grn",      "GRN_assets/SERA_IDLE_1H.grn" },
    { "GRN_assets/TATZELANNOY.grn",   NULL },
    { "GRN_assets/GIGANT_SPIDER.grn", NULL },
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
    if (kCases[i].anim && api.OpenAnimation(fc, kCases[i].anim, ah) == 0 && ah[1] != 0)
      api.AddControlledAnimation(fc, sh[1], fc, ah[1], ctrl);
    printf("  controlled=%d\n", ctrl[1] != 0);

    DumpBone(&api, fc, sh[1], "1_fresh");

    /* THE case that matters: place, then query WITHOUT an AdvanceTime, which
       is what a freshly spawned entity looks like on the frame Engine first
       decides whether it is on screen. */
    api.SetSequencePosition(fc, sh[1], kPos);
    api.SetSequenceOrientationM(fc, sh[1], kRotZ90);
    DumpBone(&api, fc, sh[1], "2_placed_noadvance");

    api.AdvanceTime(fc, 0.016667);
    DumpBone(&api, fc, sh[1], "3_after_advance");

    /* Engine's steady-state order for the vanishing entities, from their op
       traces: advance (which recomputes), THEN re-place, THEN query. */
    api.AdvanceTime(fc, 0.016667);
    api.SetSequenceOrientationM(fc, sh[1], kRotZ90);
    api.SetSequencePosition(fc, sh[1], kPos);
    DumpBone(&api, fc, sh[1], "4_advance_then_place");

    if (ctrl[1]) api.RemoveControlledAnimation(fc, sh[1], ctrl[1]);
    if (ah[1]) api.CloseAnimation(fc, ah[1]);
    api.CloseSequence(fc, sh[1]);
    api.CloseModel(fc, mh[1]);
  }

  api.Close(fc);
  FreeGrannyApi(&api);
  return 0;
}