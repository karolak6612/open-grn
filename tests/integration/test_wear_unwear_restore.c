/* Test case validation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

typedef struct {
  int locked;
  unsigned passes;
  unsigned vcount;
  unsigned nonfinite;
  double sum;
  float mn[3];
  float mx[3];
} Shape;

/* Skinned vertex extent + checksum for the sequence in its current binding. */
static void CaptureShape(GrannyApi *api, uint32_t fc, uint32_t seq, Shape *out) {
  uint32_t lockBuf[8];
  int count = 0;
  memset(out, 0, sizeof(*out));
  out->mn[0] = out->mn[1] = out->mn[2] = 3.402823466e+38f;
  out->mx[0] = out->mx[1] = out->mx[2] = -3.402823466e+38f;

  memset(lockBuf, 0, sizeof(lockBuf));
  if (api->LockSequenceForRendering(fc, seq, 0x39, lockBuf) != 0) return;
  out->locked = 1;
  api->GetRenderingStatesLeft(fc, seq, &count);
  out->passes = (unsigned)count;

  for (int p = 0; p < count; ++p) {
    uint32_t st[64];
    memset(st, 0, sizeof(st));
    if (api->LockNextRenderingState(fc, seq, st) != 0) continue;
    {
      unsigned vcount = st[14];
      const float *pos = (const float *)(uintptr_t)st[16];
      out->vcount += vcount;
      if (pos != NULL) {
        for (unsigned v = 0; v < vcount; ++v) {
          for (int k = 0; k < 3; ++k) {
            float f = pos[v * 3 + k];
            /* NaN and infinity both fail this, and both are what a bad bone
               matrix produces. Counted rather than summed so one bad vertex
               cannot hide inside the checksum. */
            if (!(f > -3.5e38f && f < 3.5e38f)) { ++out->nonfinite; continue; }
            out->sum += (double)f;
            if (f < out->mn[k]) out->mn[k] = f;
            if (f > out->mx[k]) out->mx[k] = f;
          }
        }
      }
    }
    api->UnlockRenderingState(st);
  }
  api->UnlockRendering(fc, seq);
}

static void PrintShape(const char *tag, const Shape *s) {
  if (!s->locked) { printf("  %-22s <lock failed>\n", tag); return; }
  printf("  %-22s passes=%u verts=%u nonfinite=%u sum=%.3f"
         " bbox=[%.3f..%.3f, %.3f..%.3f, %.3f..%.3f]\n",
         tag, s->passes, s->vcount, s->nonfinite, s->sum,
         s->mn[0], s->mx[0], s->mn[1], s->mx[1], s->mn[2], s->mx[2]);
}

/* Exact equality on purpose: taking an item off must restore the identical
   binding, not merely a similar one. */
static int SameShape(const Shape *a, const Shape *b) {
  return a->locked == b->locked && a->passes == b->passes &&
         a->vcount == b->vcount && a->nonfinite == b->nonfinite &&
         a->sum == b->sum &&
         memcmp(a->mn, b->mn, sizeof(a->mn)) == 0 &&
         memcmp(a->mx, b->mx, sizeof(a->mx)) == 0;
}

static void DrainTextures(GrannyApi *api, uint32_t fc, int base) {
  int n = 0;
  api->GetNewTexturesLeft(fc, &n);
  for (int t = 0; t < n; ++t) {
    uint32_t ts[32];
    memset(ts, 0, sizeof(ts));
    api->LockNextNewTexture(fc, ts);
    api->UnlockNewTexture(ts, (uint32_t)(base + t));
  }
}

int main(int argc, char **argv) {
  static const char *kItems[] = {
    "GRN_assets/Daemonia_Armor03_Shoes.grn",
    "GRN_assets/SERAARMOR01.grn",
    "GRN_assets/SeraHelmet03.GRN",
  };
  GrannyApi api;
  uint32_t fc = 0;
  uint32_t ch[2] = {0, 0};
  uint32_t chSeq[2] = {0, 0};

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Wear/Unwear Restore Oracle Test ===\n");
  printf("OpenVersion rc=%d\n", OpenGrannySession(&api, &fc));
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(fc, f);

  if (api.OpenModel(fc, "GRN_assets/SERAPHIM.grn", ch) != 0 || ch[1] == 0) {
    printf("character load failed\n");
    api.Close(fc); FreeGrannyApi(&api); return 0;
  }
  DrainTextures(&api, fc, 0x1000);
  api.OpenSequence(fc, ch[1], chSeq);
  printf("character seq=%s\n", chSeq[1] ? "ok" : "FAILED");

  for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); ++i) {
    uint32_t it[2] = {0, 0};
    uint32_t itSeq[2] = {0, 0};
    Shape before, worn, after;
    int rc;

    printf("\nITEM %s\n", kItems[i]);
    if (api.OpenModel(fc, kItems[i], it) != 0 || it[1] == 0) {
      printf("  load FAILED\n");
      continue;
    }
    DrainTextures(&api, fc, 0x2000 + (int)i * 16);
    api.OpenSequence(fc, it[1], itSeq);
    if (itSeq[1] == 0) { printf("  sequence FAILED\n"); api.CloseModel(fc, it[1]); continue; }

    CaptureShape(&api, fc, itSeq[1], &before);
    PrintShape("1_standalone", &before);

    /* First pair is the ITEM, second pair is the CHARACTER. */
    rc = api.WearSequence(fc, itSeq[1], fc, chSeq[1]);
    printf("  WearSequence rc=%d\n", rc);
    CaptureShape(&api, fc, itSeq[1], &worn);
    PrintShape("2_worn", &worn);

    rc = api.StopWearingSequence(fc, itSeq[1]);
    printf("  StopWearingSequence rc=%d\n", rc);
    CaptureShape(&api, fc, itSeq[1], &after);
    PrintShape("3_after_unwear", &after);

    printf("  RESTORED=%s\n", SameShape(&before, &after) ? "yes" : "NO");

    api.CloseSequence(fc, itSeq[1]);
    api.CloseModel(fc, it[1]);
  }

  if (chSeq[1]) api.CloseSequence(fc, chSeq[1]);
  api.CloseModel(fc, ch[1]);
  api.Close(fc);
  FreeGrannyApi(&api);
  return 0;
}