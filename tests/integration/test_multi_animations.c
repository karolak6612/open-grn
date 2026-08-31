#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static void TestAnimationLifecycle(GrannyApi *api, uint32_t fileCookie, const char *modelPath, const char *animPath, const char *tag) {
  uint32_t modelHandle[2] = {0, 0};
  int rc = api->OpenModel(fileCookie, modelPath, modelHandle);
  printf("  OpenModel(%s): rc=%d valid=%d\n", tag, rc, modelHandle[1] != 0);

  uint32_t seqHandle[2] = {0, 0};
  rc = api->OpenSequence(fileCookie, modelHandle[1], seqHandle);
  printf("  OpenSequence: rc=%d valid=%d\n", rc, seqHandle[1] != 0);

  float pos[3] = {120.0f, -45.0f, 15.0f};
  api->SetSequencePosition(fileCookie, seqHandle[1], pos);

  uint32_t animHandle[2] = {0, 0};
  rc = api->OpenAnimation(fileCookie, animPath, animHandle);
  printf("  OpenAnimation(%s): rc=%d valid=%d\n", tag, rc, animHandle[1] != 0);

  uint32_t ctrlHandle[4] = {0, 0, 0, 0};
  rc = api->AddControlledAnimation(fileCookie, seqHandle[1], fileCookie, animHandle[1], ctrlHandle);
  printf("  AddControlledAnimation: rc=%d validCtrl=%d\n", rc, ctrlHandle[2] != 0);

  /* Advance time in small frames (e.g. 30 FPS dt=0.033333) */
  for (int step = 0; step < 5; ++step) {
    api->AdvanceTime(fileCookie, 0.033333);

    uint32_t lockBuf[8];
    memset(lockBuf, 0, sizeof(lockBuf));
    api->LockSequenceForRendering(fileCookie, seqHandle[1], 0x39, lockBuf);

    int count = 0;
    api->GetRenderingStatesLeft(fileCookie, seqHandle[1], &count);

    for (int p = 0; p < count; ++p) {
      uint32_t state[64];
      memset(state, 0, sizeof(state));
      api->LockNextRenderingState(fileCookie, seqHandle[1], state);
      float *posBuf = (float*)(uintptr_t)state[16];
      float *normBuf = (float*)(uintptr_t)state[40];
      uint32_t vcount = state[14];
      uint32_t tris = state[44];

      if (step == 0 || step == 4) {
        printf("    [%s] Step %d Pass %d: vcount=%u tris=%u Pos[0]=(%.2f, %.2f, %.2f) Nrm[0]=(%.2f, %.2f, %.2f)\n",
               tag, step, p, vcount, tris,
               posBuf ? posBuf[0] : 0.0f, posBuf ? posBuf[1] : 0.0f, posBuf ? posBuf[2] : 0.0f,
               normBuf ? normBuf[0] : 0.0f, normBuf ? normBuf[1] : 0.0f, normBuf ? normBuf[2] : 0.0f);
      }
      api->UnlockRenderingState(state);
    }
    api->UnlockRendering(fileCookie, seqHandle[1]);
  }

  api->CloseSequence(fileCookie, seqHandle[1]);
  api->CloseAnimation(fileCookie, animHandle[1]);
  api->CloseModel(fileCookie, modelHandle[1]);
}

/* Verify handle validity. */
int main(int argc, char *argv[]) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll> [GRN_assets_dir]\n", argv[0]);
    return 1;
  }
  const char *dllPath = argv[1];
  const char *assetsDir = (argc >= 3) ? argv[2] : "GRN_assets";

  GrannyApi api;
  if (!LoadGrannyApi(dllPath, &api)) {
    fprintf(stderr, "Failed to load %s\n", dllPath);
    return 1;
  }

  printf("=== Testing Engine Multi-Animation Pipeline: Skills, Attacks, Defend, Pickup, Riding ===\n");

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  for (int fmt = 7; fmt <= 12; ++fmt) {
    api.AllowTextureFormat(fileCookie, fmt);
  }

  char modelPath[MAX_PATH];
  char animPath[MAX_PATH];

  /* 1. Seraphim Animation Spectrum */
  snprintf(modelPath, sizeof(modelPath), "%s/SERAPHIM.grn", assetsDir);
  
  const char *seraAnims[] = {
    "SERA_ATTACK_1H_A.grn",
    "SERA_ATTACK_SPECIAL01.grn",
    "SERA_CAST_MAGIC01.grn",
    "SERA_DEFEND_1H.grn",
    "SERA_ACTIVATE.grn",
    "SERA_RIDING_WALK.grn"
  };
  for (size_t i = 0; i < sizeof(seraAnims) / sizeof(seraAnims[0]); ++i) {
    snprintf(animPath, sizeof(animPath), "%s/%s", assetsDir, seraAnims[i]);
    TestAnimationLifecycle(&api, fileCookie, modelPath, animPath, seraAnims[i]);
  }

  /* 2. Gladiator Animation Spectrum */
  snprintf(modelPath, sizeof(modelPath), "%s/GLADIATOR.grn", assetsDir);
  const char *gladAnims[] = {
    "GLAD_ATTACK_2H_A.grn",
    "GLAD_CAST_MAGIC01.grn",
    "GLAD_DEFEND_2H.grn"
  };
  for (size_t i = 0; i < sizeof(gladAnims) / sizeof(gladAnims[0]); ++i) {
    snprintf(animPath, sizeof(animPath), "%s/%s", assetsDir, gladAnims[i]);
    TestAnimationLifecycle(&api, fileCookie, modelPath, animPath, gladAnims[i]);
  }

  /* 3. Daemonia Animation Spectrum */
  snprintf(modelPath, sizeof(modelPath), "%s/DAEMONIA.grn", assetsDir);
  const char *daemAnims[] = {
    "DAEM_ATTACK_1H_A.grn",
    "DAEM_CAST_MAGIC01.grn",
    "DAEM_FLUG_LOOP.grn"
  };
  for (size_t i = 0; i < sizeof(daemAnims) / sizeof(daemAnims[0]); ++i) {
    snprintf(animPath, sizeof(animPath), "%s/%s", assetsDir, daemAnims[i]);
    TestAnimationLifecycle(&api, fileCookie, modelPath, animPath, daemAnims[i]);
  }

  /* 4. NPC Animation */
  snprintf(modelPath, sizeof(modelPath), "%s/BARBARIAN.grn", assetsDir);
  snprintf(animPath, sizeof(animPath), "%s/BARB_ATTACK_1H_A.grn", assetsDir);
  TestAnimationLifecycle(&api, fileCookie, modelPath, animPath, "BARB_ATTACK_1H_A.grn");

  api.Close(fileCookie);
  FreeGrannyApi(&api);
  printf("=== Multi-Animation Spectrum Test Complete ===\n");
  return 0;
}