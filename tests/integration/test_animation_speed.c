/* Test case validation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static uint32_t g_fc;

static void DumpParams(GrannyApi *api, uint32_t seq, uint32_t ctrl,
                       const char *tag) {
  printf("  %-26s", tag);
  for (uint32_t p = 0; p < 9; ++p) {
    double v = -12345.0;
    int rc = api->GetAnimationParameter(g_fc, seq, ctrl, p, &v);
    if (rc != 0) printf(" [%u]=rc%d", p, rc);
    else         printf(" [%u]=%.4f", p, v);
  }
  printf("\n");
}

int main(int argc, char **argv) {
  GrannyApi api;
  uint32_t mh[2] = {0, 0}, sh[2] = {0, 0};
  uint32_t ah[2] = {0, 0}, ctrl[4] = {0, 0, 0, 0};

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Animation Speed / ADSR Oracle Test ===\n");
  printf("OpenVersion rc=%d\n", OpenGrannySession(&api, &g_fc));
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(g_fc, f);

  if (api.OpenModel(g_fc, "GRN_assets/DAEMONIA.grn", mh) != 0 || mh[1] == 0) {
    printf("model FAILED\n"); api.Close(g_fc); FreeGrannyApi(&api); return 0;
  }
  { int n = 0; api.GetNewTexturesLeft(g_fc, &n);
    for (int t = 0; t < n; ++t) { uint32_t ts[32]; memset(ts, 0, sizeof(ts));
      api.LockNextNewTexture(g_fc, ts); api.UnlockNewTexture(ts, 0x8000 + t); } }
  api.OpenSequence(g_fc, mh[1], sh);
  if (sh[1] == 0) { printf("seq FAILED\n"); api.Close(g_fc); FreeGrannyApi(&api); return 0; }

  if (api.OpenAnimation(g_fc, "GRN_assets/DAEM_ATTACK_2WAFFEN_A.grn", ah) != 0 ||
      ah[1] == 0) {
    printf("anim FAILED\n"); api.Close(g_fc); FreeGrannyApi(&api); return 0;
  }
  if (api.AddControlledAnimation(g_fc, sh[1], g_fc, ah[1], ctrl) != 0 ||
      ctrl[2] == 0) {
    printf("AddCtrl FAILED\n"); api.Close(g_fc); FreeGrannyApi(&api); return 0;
  }

  /* Test case validation */
  DumpParams(&api, sh[1], ctrl[2], "defaults");

  /* Attack speed. Engine scales this by item bonuses and status effects, so
     these are the values a buffed or slowed character actually runs at. */
  {
    static const double kScales[] = {0.5, 1.0, 1.5, 2.0, 3.0};
    for (size_t i = 0; i < sizeof(kScales) / sizeof(kScales[0]); ++i) {
      char tag[64];
      int rc = api.SetAnimationParameter(g_fc, sh[1], ctrl[2], 2, kScales[i]);
      snprintf(tag, sizeof(tag), "scale=%.2f rc=%d", kScales[i], rc);
      DumpParams(&api, sh[1], ctrl[2], tag);
    }
    api.SetAnimationParameter(g_fc, sh[1], ctrl[2], 2, 1.0);
  }

  /* The envelope. Parameter 6 is the release - a zero here is the instant
     snap back to idle at the end of an attack. */
  {
    static const struct { uint32_t idx; double val; const char *name; } kSets[] = {
      {4, 0.25, "attackDur=0.25"}, {5, 0.5, "attackW0=0.5"},
      {6, 0.25, "releaseDur=0.25"}, {7, 0.5, "releaseW1=0.5"},
      {8, 0.75, "sustainW=0.75"},   {3, 4.0, "period=4"},
    };
    for (size_t i = 0; i < sizeof(kSets) / sizeof(kSets[0]); ++i) {
      char tag[64];
      int rc = api.SetAnimationParameter(g_fc, sh[1], ctrl[2], kSets[i].idx,
                                         kSets[i].val);
      snprintf(tag, sizeof(tag), "%s rc=%d", kSets[i].name, rc);
      DumpParams(&api, sh[1], ctrl[2], tag);
    }
  }

  /* Test case validation */
  {
    double v = -12345.0;
    printf("  param[9]  rc=%d\n", api.GetAnimationParameter(g_fc, sh[1], ctrl[2], 9, &v));
    printf("  set[9]    rc=%d\n", api.SetAnimationParameter(g_fc, sh[1], ctrl[2], 9, 1.0));
    printf("  param[99] rc=%d\n", api.GetAnimationParameter(g_fc, sh[1], ctrl[2], 99, &v));
  }

  api.RemoveControlledAnimation(g_fc, sh[1], ctrl[2]);
  api.CloseAnimation(g_fc, ah[1]);
  api.CloseSequence(g_fc, sh[1]);
  api.CloseModel(g_fc, mh[1]);
  api.Close(g_fc);
  FreeGrannyApi(&api);
  return 0;
}