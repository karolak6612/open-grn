/* Full buffer skinned vertex validation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "test_common.h"

/* Exact FNV-1a over raw bytes - used for the index buffer, where the values
 * are integers and must match exactly. */
static unsigned int HashBytes(const void *data, size_t len) {
  const unsigned char *p = (const unsigned char *)data;
  unsigned int h = 2166136261u;
  for (size_t i = 0; i < len; ++i) { h ^= p[i]; h *= 16777619u; }
  return h;
}


/* Buffer-wide report for one float3 channel. */
/* Test case validation */
static void DumpChannel(const char *name, const float *buf, uint32_t count,
                        const unsigned char *use) {
  if (!buf || count == 0) {
    printf("      %s: <none>\n", name);
    return;
  }
  float mn[3], mx[3];
  uint32_t zeros = 0, bad = 0, used = 0;
  /* Test case validation */
  double cx = 0.0, cy = 0.0, cz = 0.0, mag = 0.0;
  int seeded = 0;
  for (int c = 0; c < 3; ++c) { mn[c] = 0.0f; mx[c] = 0.0f; }
  for (uint32_t v = 0; v < count; ++v) {
    const float *p = buf + (size_t)v * 3;
    int is_zero = 1;
    if (use && !use[v]) continue;
    ++used;
    if (!seeded) { for (int c = 0; c < 3; ++c) { mn[c] = p[c]; mx[c] = p[c]; } seeded = 1; }
    for (int c = 0; c < 3; ++c) {
      float f = p[c];
      if (!(f == f) || f > 1e30f || f < -1e30f) ++bad;
      if (f != 0.0f) is_zero = 0;
      if (f < mn[c]) mn[c] = f;
      if (f > mx[c]) mx[c] = f;
    }
    if (is_zero) ++zeros;
    if (p[0] == p[0] && p[1] == p[1] && p[2] == p[2]) {
      cx += p[0]; cy += p[1]; cz += p[2];
      mag += sqrt((double)p[0] * p[0] + (double)p[1] * p[1] + (double)p[2] * p[2]);
    }
  }
  /* Test case validation */
  for (int c = 0; c < 3; ++c) {
    if (mn[c] > -0.005f && mn[c] < 0.005f) mn[c] = 0.0f;
    if (mx[c] > -0.005f && mx[c] < 0.005f) mx[c] = 0.0f;
  }
  printf("      %s: n=%u zero=%u bad=%u min=(%.2f,%.2f,%.2f) max=(%.2f,%.2f,%.2f)"
         " centroid=(%.2f,%.2f,%.2f) meanmag=%.2f\n",
         name, used, zeros, bad,
         mn[0], mn[1], mn[2], mx[0], mx[1], mx[2],
         (used ? cx / used : 0.0), (used ? cy / used : 0.0),
         (used ? cz / used : 0.0), (used ? mag / used : 0.0));
  /* Name the degenerate entries: an all-zero or non-finite vertex is what an
     unwritten slot of the skinning scratch buffer looks like, and WHICH
     indices are degenerate says whether both DLLs left the same slots
     untouched. */
  {
    uint32_t shown = 0;
    for (uint32_t v = 0; v < count && shown < 6; ++v) {
      const float *p = buf + (size_t)v * 3;
      if (use && !use[v]) continue;
      int degen = (p[0] == 0.0f && p[1] == 0.0f && p[2] == 0.0f);
      for (int c = 0; c < 3; ++c) if (!(p[c] == p[c])) degen = 1;
      if (degen) {
        printf("        %s degenerate[%u]=(%g,%g,%g)\n", name, v, p[0], p[1], p[2]);
        ++shown;
      }
    }
  }
}

static void DumpSequence(GrannyApi *api, uint32_t fc, uint32_t seq, const char *tag) {
  uint32_t lockBuf[8];
  int count = 0;
  memset(lockBuf, 0, sizeof(lockBuf));
  int rc = api->LockSequenceForRendering(fc, seq, 0x39, lockBuf);
  if (rc != 0) { printf("  [%s] lock rc=%d\n", tag, rc); return; }
  api->GetRenderingStatesLeft(fc, seq, &count);
  printf("  [%s] passes=%d\n", tag, count);

  for (int p = 0; p < count; ++p) {
    uint32_t st[64];
    memset(st, 0, sizeof(st));
    rc = api->LockNextRenderingState(fc, seq, st);
    uint32_t vcount = st[14];
    uint32_t ncount = st[38];
    uint32_t uvcount = st[32];
    uint32_t tris = st[44];
    const float *pos = (const float *)(uintptr_t)st[16];
    const float *nrm = (const float *)(uintptr_t)st[40];
    const uint16_t *idx = (const uint16_t *)(uintptr_t)st[46];

    printf("    pass %d: rc=%d skinned=%u passbone=%u fresh=%u vcount=%u ncount=%u uv=%u tris=%u\n",
           p, rc, st[9], st[10], st[7], vcount, ncount, uvcount, tris);
    /* State array validation. */
    {
      static const int kPointerSlot[0x33] = {
        [8] = 1, [0x10] = 1, [0x16] = 1, [0x1C] = 1,
        [0x22] = 1, [0x28] = 1, [0x2E] = 1,
      };
      printf("      state:");
      for (int d = 0; d < 0x33; ++d) {
        if (d == 0 || d == 1 || d == 2 || d == 3) continue; /* Verify lock handles. */
        if (kPointerSlot[d]) printf(" [%02X]=%s", d, st[d] ? "P" : "0");
        else printf(" [%02X]=%u", d, st[d]);
      }
      printf("\n");
    }
    /* Mark the vertices the index buffer actually references. */
    unsigned char *used = (unsigned char *)calloc(vcount ? vcount : 1, 1);
    if (idx && tris > 0 && used) {
      for (uint32_t t = 0; t < tris * 3; ++t)
        if (idx[t] < vcount) used[idx[t]] = 1;
    }
    DumpChannel("pos", pos, vcount, NULL);
    DumpChannel("nrm", nrm, ncount <= vcount ? ncount : vcount, NULL);
    if (idx && tris > 0) {
      uint32_t oob = 0, maxi = 0;
      for (uint32_t t = 0; t < tris * 3; ++t) {
        if (idx[t] >= vcount) ++oob;
        if (idx[t] > maxi) maxi = idx[t];
      }
      printf("      idx: tris=%u hash=%08X maxIndex=%u outOfRange=%u\n",
             tris, HashBytes(idx, (size_t)tris * 6), maxi, oob);
    }
    free(used);
    api->UnlockRenderingState(st);
  }
  api->UnlockRendering(fc, seq);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll>\n", argv[0]); return 1; }
  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  /* argv[2..] overrides the built-in corpus, so the same probe can sweep an
     arbitrary slice of GRN_assets/ without a rebuild. */
  const char **models = NULL;
  const char **anims = NULL;
  size_t modelCount = 0;
  static const char *kNoAnims[64] = {0};
  static const char *kModels[] = {
    "GRN_assets/SERAPHIM.grn",
    "GRN_assets/GIGANT_SPIDER.grn",
    "GRN_assets/ZOMBIE.grn",
    "GRN_assets/DWARF.grn",
    "GRN_assets/SKELETON.grn",
    "GRN_assets/SERAARMOR01.grn",
    "GRN_assets/SWORD_LONG01.grn",
  };
  static const char *kAnims[] = {
    "GRN_assets/SERA_IDLE_1H.grn",
    NULL,
    "GRN_assets/ZOMB_WALK_BH.grn",
    NULL, NULL, NULL, NULL,
  };

  printf("=== Skinned Vertex Corpus (full-buffer) ===\n");
  uint32_t fc = 0;
  /* Test case validation */
  printf("OpenVersion rc=%d\n",
         OpenGrannySession(&api, &fc));
  for (int fmt = 7; fmt <= 12; ++fmt) api.AllowTextureFormat(fc, fmt);

  if (argc > 2) {
    models = (const char **)(argv + 2);
    modelCount = (size_t)(argc - 2);
    if (modelCount > 64) modelCount = 64;
    anims = kNoAnims;
  } else {
    models = kModels;
    anims = kAnims;
    modelCount = sizeof(kModels) / sizeof(kModels[0]);
  }

  for (size_t i = 0; i < modelCount; ++i) {
    uint32_t mh[2] = {0, 0};
    int rc = api.OpenModel(fc, models[i], mh);
    /* Engine drains the pending-texture queue after every OpenModel; the
       rendering lock stays unavailable until it does. */
    {
      int texCount = 0;
      api.GetNewTexturesLeft(fc, &texCount);
      /* Drain silently. The texture-lock struct itself diverges under the
         documented P0-04 format-table gap and is the texture-pipeline probe's
         subject; this probe is about skinned geometry and render state. */
      for (int t = 0; t < texCount; ++t) {
        uint32_t texState[32];
        memset(texState, 0, sizeof(texState));
        api.LockNextNewTexture(fc, texState);
        api.UnlockNewTexture(texState, 0x2000 + t);
      }
    }
    printf("\nMODEL %s rc=%d valid=%d\n", models[i], rc, mh[1] != 0);
    if (rc != 0 || mh[1] == 0) continue;

    uint32_t sh[2] = {0, 0};
    rc = api.OpenSequence(fc, mh[1], sh);
    printf("  OpenSequence rc=%d valid=%d\n", rc, sh[1] != 0);
    if (sh[1] != 0) {
      /* Test case validation */
      uint32_t ctrl[4] = {0, 0, 0, 0};
      uint32_t ah[2] = {0, 0};
      if (anims[i]) {
        rc = api.OpenAnimation(fc, anims[i], ah);
        printf("  OpenAnimation(%s) rc=%d\n", anims[i], rc);
        if (rc == 0 && ah[1] != 0) {
          rc = api.AddControlledAnimation(fc, sh[1], fc, ah[1], ctrl);
          printf("  AddControlledAnimation rc=%d\n", rc);
        }
      }
      /* bind pose, then two advanced frames */
      DumpSequence(&api, fc, sh[1], "frame0");
      api.AdvanceTime(fc, 0.1);
      DumpSequence(&api, fc, sh[1], "frame1");
      api.AdvanceTime(fc, 0.4);
      DumpSequence(&api, fc, sh[1], "frame2");

      if (ctrl[1]) api.RemoveControlledAnimation(fc, sh[1], ctrl[1]);
      if (ah[1]) api.CloseAnimation(fc, ah[1]);
      api.CloseSequence(fc, sh[1]);
    }
    api.CloseModel(fc, mh[1]);
  }

  api.Close(fc);
  FreeGrannyApi(&api);
  return 0;
}