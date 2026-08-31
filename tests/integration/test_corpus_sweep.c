/* Test case validation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static void DrainTextures(GrannyApi *api, uint32_t fc) {
  int n = 0;
  api->GetNewTexturesLeft(fc, &n);
  for (int t = 0; t < n; ++t) {
    uint32_t ts[32];
    memset(ts, 0, sizeof(ts));
    api->LockNextNewTexture(fc, ts);
    api->UnlockNewTexture(ts, 0x2000 + t);
  }
}

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s <granny.dll> <listfile> [startIndex]\n", argv[0]);
    return 2;
  }
  const long startIndex = (argc >= 4) ? strtol(argv[3], NULL, 10) : 0;
  const int keepOpen = (argc >= 5) ? (int)strtol(argv[4], NULL, 10) : 0;

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 2;

  FILE *lf = fopen(argv[2], "r");
  if (!lf) { fprintf(stderr, "cannot open list %s\n", argv[2]); return 2; }

  uint32_t fc = 0;
  int rc = OpenGrannySession(&api, &fc);
  if (rc != 0) { printf("OpenVersion rc=%d\n", rc); return 2; }
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(fc, f);

  static const float kPos[3] = {42000.0f, 186800.0f, 25.0f};
  static const float kRot[9] = {1,0,0, 0,1,0, 0,0,1};

  char line[512];
  long idx = -1;
  while (fgets(line, sizeof(line), lf)) {
    size_t L = strlen(line);
    while (L > 0 && (line[L-1] == '\n' || line[L-1] == '\r')) line[--L] = 0;
    if (L == 0) continue;
    ++idx;
    if (idx < startIndex) continue;

    printf("IDX %ld %s\n", idx, line);

    uint32_t mh[2] = {0, 0};
    rc = api.OpenModel(fc, line, mh);
    DrainTextures(&api, fc);
    if (rc != 0 || mh[1] == 0) { printf("  open rc=%d\n", rc); continue; }

    uint32_t sh[2] = {0, 0};
    rc = api.OpenSequence(fc, mh[1], sh);
    if (rc == 0 && sh[1] != 0) {
      api.SetSequencePosition(fc, sh[1], kPos);
      api.SetSequenceOrientationM(fc, sh[1], kRot);
      api.AdvanceTime(fc, 0.033333);

      uint32_t lock[8];
      memset(lock, 0, sizeof(lock));
      if (api.LockSequenceForRendering(fc, sh[1], 0x39, lock) == 0) {
        int states = 0;
        api.GetRenderingStatesLeft(fc, sh[1], &states);
        uint32_t vsum = 0, tsum = 0;
        for (int s = 0; s < states; ++s) {
          uint32_t st[64];
          memset(st, 0, sizeof(st));
          if (api.LockNextRenderingState(fc, sh[1], st) != 0) break;
          uint32_t vcount = st[0x0E];
          uint32_t tris = st[0x2C];
          const float *pos = (const float *)(uintptr_t)st[0x10];
          const uint16_t *idxs = (const uint16_t *)(uintptr_t)st[0x2E];
          /* Validate vertex and index buffers. */
          if (pos && vcount) {
            for (uint32_t v = 0; v < vcount * 3; ++v) vsum += (pos[v] == pos[v]);
          }
          if (idxs && tris) {
            for (uint32_t t = 0; t < tris * 3; ++t) tsum += (idxs[t] < vcount);
          }
          api.UnlockRenderingState(st);
        }
        api.UnlockRendering(fc, sh[1]);
        printf("  states=%d vok=%u iok=%u\n", states, vsum, tsum);
      } else {
        printf("  lock failed\n");
      }
      if (keepOpen == 2) {
        /* Test case validation */
        uint32_t wornM[3][2] = {{0,0},{0,0},{0,0}};
        uint32_t wornS[3][2] = {{0,0},{0,0},{0,0}};
        for (int w = 0; w < 3; ++w) {
          long pick = (idx + 1 + w) % (idx + 4);
          char other[512];
          FILE *pf = fopen(argv[2], "r");
          if (!pf) break;
          char tmp[512];
          long k = -1;
          other[0] = 0;
          while (fgets(tmp, sizeof(tmp), pf)) {
            size_t tl = strlen(tmp);
            while (tl > 0 && (tmp[tl-1] == '\n' || tmp[tl-1] == '\r')) tmp[--tl] = 0;
            if (tl == 0) continue;
            if (++k == pick) { strncpy(other, tmp, sizeof(other) - 1); other[sizeof(other)-1] = 0; break; }
          }
          fclose(pf);
          if (other[0] == 0) break;
          if (api.OpenModel(fc, other, wornM[w]) != 0 || wornM[w][1] == 0) continue;
          DrainTextures(&api, fc);
          if (api.OpenSequence(fc, wornM[w][1], wornS[w]) != 0 || wornS[w][1] == 0) continue;
          if (w < 2) {
            api.WearSequence(fc, sh[1], fc, wornS[w][1]);
          } else {
            api.AttachSequence(fc, wornS[w][1], 0, fc, sh[1], 0, 0, 0);
          }
        }

        uint32_t ah[2] = {0, 0};
        uint32_t ctrl[4] = {0, 0, 0, 0};
        if (api.OpenAnimation(fc, line, ah) == 0 && ah[1] != 0) {
          api.AddControlledAnimation(fc, sh[1], fc, ah[1], ctrl);
        }

        api.AdvanceTime(fc, 0.033333);
        uint32_t lock2[8];
        memset(lock2, 0, sizeof(lock2));
        if (api.LockSequenceForRendering(fc, sh[1], 0x39, lock2) == 0) {
          int st2 = 0;
          api.GetRenderingStatesLeft(fc, sh[1], &st2);
          for (int s = 0; s < st2; ++s) {
            uint32_t rs[64];
            memset(rs, 0, sizeof(rs));
            if (api.LockNextRenderingState(fc, sh[1], rs) != 0) break;
            uint32_t vc = rs[0x0E];
            const float *pp = (const float *)(uintptr_t)rs[0x10];
            if (pp && vc) { volatile float acc = 0; for (uint32_t v = 0; v < vc * 3; ++v) acc += pp[v]; (void)acc; }
            api.UnlockRenderingState(rs);
          }
          api.UnlockRendering(fc, sh[1]);
        }
        printf("  entity ok\n");

        /* Test case validation */
        if (ctrl[2]) api.RemoveControlledAnimation(fc, sh[1], ctrl[2]);
        if (ah[1]) api.CloseAnimation(fc, ah[1]);
        api.StopWearingSequence(fc, sh[1]);
        for (int w = 0; w < 3; ++w) {
          if (wornS[w][1]) { api.DetachSequence(fc, wornS[w][1]); api.CloseSequence(fc, wornS[w][1]); }
          if (wornM[w][1]) api.CloseModel(fc, wornM[w][1]);
        }
      }
      if (!keepOpen || keepOpen == 2) api.CloseSequence(fc, sh[1]);
    }
    if (!keepOpen || keepOpen == 2) api.CloseModel(fc, mh[1]);
  }

  fclose(lf);
  api.Close(fc);
  FreeGrannyApi(&api);
  printf("SWEEP COMPLETE\n");
  return 0;
}