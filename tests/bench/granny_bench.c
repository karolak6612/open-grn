/* Scaling performance benchmark: cost per frame as entity count scales. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

#define MAX_ENTITIES 128

#define WORN_PER_ENTITY 6

typedef struct {
  uint32_t model[2];
  uint32_t seq[2];
  uint32_t anim[2];
  uint32_t ctrl[4];
  uint32_t worn[WORN_PER_ENTITY][2];
  uint32_t wornModel[WORN_PER_ENTITY][2];
  int wornCount;
} Entity;

static uint32_t g_fc;
static Entity g_ents[MAX_ENTITIES];
static int g_wearArmour = 0;

static double NowMs(void) {
  LARGE_INTEGER f, c;
  QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&c);
  return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

static void DrainTextures(GrannyApi *api, int base) {
  int n = 0;
  api->GetNewTexturesLeft(g_fc, &n);
  for (int t = 0; t < n; ++t) {
    uint32_t ts[32];
    memset(ts, 0, sizeof(ts));
    api->LockNextNewTexture(g_fc, ts);
    api->UnlockNewTexture(ts, (uint32_t)(base + t));
  }
}

/* One entity = one model instance, sequence, and looping animation control. */
static int SpawnEntity(GrannyApi *api, Entity *e, const char *model,
                       const char *anim, int idx) {
  int rc;
  memset(e, 0, sizeof(*e));
  rc = api->OpenModel(g_fc, model, e->model);
  if (rc != 0 || e->model[1] == 0) { if (idx==0) printf("  [spawn] OpenModel rc=%d h=%u\n", rc, e->model[1]); return 0; }
  DrainTextures(api, 0x9000 + idx * 8);
  rc = api->OpenSequence(g_fc, e->model[1], e->seq);
  if (rc != 0 || e->seq[1] == 0) { if (idx==0) printf("  [spawn] OpenSequence rc=%d h=%u\n", rc, e->seq[1]); return 0; }
  rc = api->OpenAnimation(g_fc, anim, e->anim);
  if (rc != 0 || e->anim[1] == 0) { if (idx==0) printf("  [spawn] OpenAnimation rc=%d h=%u\n", rc, e->anim[1]); return 0; }
  rc = api->AddControlledAnimation(g_fc, e->seq[1], g_fc, e->anim[1], e->ctrl);
  if (rc != 0) { if (idx==0) printf("  [spawn] AddControlledAnimation rc=%d\n", rc); return 0; }
  /* Loop forever */
  api->SetAnimationParameter(g_fc, e->seq[1], e->ctrl[2], 3, 10000.0);

  /* Layered multi-part equipment and attached accessories */
  if (g_wearArmour) {
    static const char *kWorn[WORN_PER_ENTITY] = {
      "GRN_assets/DAEMONIA_ARMOR01_BODY.grn",
      "GRN_assets/DAEMONIA_ARMOR01_ARMS.grn",
      "GRN_assets/DAEMONIA_ARMOR01_LEGS.grn",
      "GRN_assets/DAEMONIA_ARMOR01_BELT.grn",
      "GRN_assets/DAEMONIA_ARMOR01_GLOVES.grn",
      "GRN_assets/DAEMONIA_ARMOR01_HELM.grn",
    };
    for (int k = 0; k < WORN_PER_ENTITY; ++k) {
      if (api->OpenModel(g_fc, kWorn[k], e->wornModel[k]) != 0 ||
          e->wornModel[k][1] == 0) continue;
      DrainTextures(api, 0xA000 + idx * 64 + k * 8);
      if (api->OpenSequence(g_fc, e->wornModel[k][1], e->worn[k]) != 0 ||
          e->worn[k][1] == 0) continue;
      /* Alternate worn and attached parts */
      if (k & 1) {
        api->AttachSequence(g_fc, e->worn[k][1], 0, g_fc, e->seq[1], 10, 0, 0);
      } else {
        api->WearSequence(g_fc, e->worn[k][1], g_fc, e->seq[1]);
      }
      ++e->wornCount;
    }
  }
  return 1;
}

static void DespawnEntity(GrannyApi *api, Entity *e) {
  for (int k = 0; k < WORN_PER_ENTITY; ++k) {
    if (e->worn[k][1]) api->CloseSequence(g_fc, e->worn[k][1]);
    if (e->wornModel[k][1]) api->CloseModel(g_fc, e->wornModel[k][1]);
  }
  if (e->ctrl[2]) api->RemoveControlledAnimation(g_fc, e->seq[1], e->ctrl[2]);
  if (e->anim[1]) api->CloseAnimation(g_fc, e->anim[1]);
  if (e->seq[1]) api->CloseSequence(g_fc, e->seq[1]);
  if (e->model[1]) api->CloseModel(g_fc, e->model[1]);
  memset(e, 0, sizeof(*e));
}

int main(int argc, char **argv) {
  const char *kModel = "GRN_assets/DAEMONIA.grn";

  const char *kAnim = "GRN_assets/DAEM_RUN_2WAFFEN.grn";
  GrannyApi api;
  int maxEnts = 64;
  int frames = 200;

  if (argc < 2) { fprintf(stderr, "usage: %s <granny.dll> [maxEnts] [frames]\n", argv[0]); return 1; }
  if (argc > 2) maxEnts = atoi(argv[2]);
  if (argc > 3) frames = atoi(argv[3]);
  if (argc > 4) g_wearArmour = atoi(argv[4]);
  if (argc > 6) { kModel = argv[5]; kAnim = argv[6]; }
  if (maxEnts > MAX_ENTITIES) maxEnts = MAX_ENTITIES;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Granny scaling benchmark ===\n");
  printf("dll=%s model=%s frames=%d worn=%d\n", argv[1], kModel, frames,
         g_wearArmour ? WORN_PER_ENTITY : 0);
  if (OpenGrannySession(&api, &g_fc) != 0) { printf("session FAILED\n"); return 1; }
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(g_fc, f);

  { uint32_t m2[2] = {0,0}, s2[2] = {0,0}; int bc = 0;
    if (api.OpenModel(g_fc, kModel, m2) == 0 && m2[1]) {
      DrainTextures(&api, 0xF000);
      if (api.OpenSequence(g_fc, m2[1], s2) == 0 && s2[1]) {
        api.GetBoneCount(g_fc, s2[1], &bc);
        api.CloseSequence(g_fc, s2[1]);
      }
      api.CloseModel(g_fc, m2[1]);
    }
    printf("bones=%d\n", bc); }
  printf("\n         |            ADVANCE ONLY           |        FULL FRAME\n");
  printf("  ents  |    total ms |   ms/frame |  us/ent/frm | ms/frame   |  us/ent/frm\n");
  printf("  ------+-------------+------------+-------------+------------+------------\n");

  for (int n = 1; n <= maxEnts; n *= 2) {
    int live = 0;
    double t0, t1;
    for (int i = 0; i < n; ++i) {
      if (SpawnEntity(&api, &g_ents[i], kModel, kAnim, i)) ++live;
    }
    if (live == 0) { printf("  spawn FAILED at n=%d\n", n); break; }

    /* One warm frame so first-touch costs do not land in the measurement. */
    api.AdvanceTime(g_fc, 1.0 / 60.0);

    t0 = NowMs();
    for (int f = 0; f < frames; ++f) {
      api.AdvanceTime(g_fc, 1.0 / 60.0);
    }
    t1 = NowMs();
    {
      double total = t1 - t0;
      double perFrame = total / (double)frames;
      double perEnt = perFrame * 1000.0 / (double)live;
      printf("  %4d  | %11.1f | %10.3f | %16.1f", live, total, perFrame, perEnt);
    }

    /* Test case validation */
    t0 = NowMs();
    for (int f = 0; f < frames; ++f) {
      api.AdvanceTime(g_fc, 1.0 / 60.0);
      for (int i = 0; i < live; ++i) {
        static const float kPos[3] = {42000.0f, 186800.0f, 25.0f};
        uint32_t st[GRANNY_TRANSFORM_STATE_DWORDS];
        uint32_t lockBuf[8];
        int count = 0;
        api.SetSequencePosition(g_fc, g_ents[i].seq[1], kPos);
        memset(st, 0, sizeof(st));
        api.GetBoneState(g_fc, g_ents[i].seq[1], 0, 0x1F, st);
        memset(lockBuf, 0, sizeof(lockBuf));
        if (api.LockSequenceForRendering(g_fc, g_ents[i].seq[1], 0x39, lockBuf) == 0) {
          api.GetRenderingStatesLeft(g_fc, g_ents[i].seq[1], &count);
          for (int p = 0; p < count; ++p) {
            uint32_t rs[64];
            memset(rs, 0, sizeof(rs));
            if (api.LockNextRenderingState(g_fc, g_ents[i].seq[1], rs) == 0) {
              api.UnlockRenderingState(rs);
            }
          }
          api.UnlockRendering(g_fc, g_ents[i].seq[1]);
        }
      }
    }
    t1 = NowMs();
    {
      double total = t1 - t0;
      double perFrame = total / (double)frames;
      double perEnt = perFrame * 1000.0 / (double)live;
      printf(" | %10.3f | %16.1f\n", perFrame, perEnt);
    }

    for (int i = 0; i < n; ++i) DespawnEntity(&api, &g_ents[i]);
  }

  api.Close(g_fc);
  FreeGrannyApi(&api);
  return 0;
}