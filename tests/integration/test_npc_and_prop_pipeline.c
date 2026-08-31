#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static void TestModelRender(GrannyApi *api, uint32_t fileCookie, const char *modelPath, const char *tag) {
  uint32_t modelH[2] = {0, 0};
  int rc = api->OpenModel(fileCookie, modelPath, modelH);
  printf("[%s] OpenModel('%s'): rc=%d valid=%d\n", tag, modelPath, rc, (modelH[1] != 0));
  if (rc != 0 || modelH[1] == 0) return;

  /* Drain textures */
  int texCount = 0;
  api->GetNewTexturesLeft(fileCookie, &texCount);
  for (int t = 0; t < texCount; ++t) {
    uint32_t texState[32];
    memset(texState, 0, sizeof(texState));
    api->LockNextNewTexture(fileCookie, texState);
    api->UnlockNewTexture(texState, 0x1000 + t);
  }

  uint32_t seqH[2] = {0, 0};
  rc = api->OpenSequence(fileCookie, modelH[1], seqH);
  printf("  OpenSequence: rc=%d valid=%d\n", rc, (seqH[1] != 0));
  if (rc != 0 || seqH[1] == 0) {
    api->CloseModel(fileCookie, modelH[1]);
    return;
  }

  uint32_t lockBuf[8];
  memset(lockBuf, 0, sizeof(lockBuf));
  rc = api->LockSequenceForRendering(fileCookie, seqH[1], 0x39, lockBuf);
  int passCount = 0;
  api->GetRenderingStatesLeft(fileCookie, seqH[1], &passCount);
  printf("  LockSequenceForRendering: rc=%d passCount=%d\n", rc, passCount);

  for (int p = 0; p < passCount; ++p) {
    uint32_t state[64];
    memset(state, 0, sizeof(state));
    int rcState = api->LockNextRenderingState(fileCookie, seqH[1], state);
    uint32_t unsk = state[7];
    uint32_t bVar4 = state[9];
    uint32_t vcount = state[14];
    float *posBuf = (float*)(uintptr_t)state[16];
    uint32_t tricount = state[44];
    uint16_t *idxBuf = (uint16_t*)(uintptr_t)state[46];

    printf("    Pass %d: rc=%d unsk=%u bVar4=%u vcount=%u tris=%u tex5=%u tex6=0x%X\n",
           p, rcState, unsk, bVar4, vcount, tricount, state[5], state[6]);
    if (posBuf && vcount > 0) {
      printf("      Pos[0]: (%.2f, %.2f, %.2f) Pos[%u]: (%.2f, %.2f, %.2f)\n",
             posBuf[0], posBuf[1], posBuf[2],
             vcount - 1,
             posBuf[(vcount - 1) * 3 + 0], posBuf[(vcount - 1) * 3 + 1], posBuf[(vcount - 1) * 3 + 2]);
    }
    if (idxBuf && tricount > 0) {
      printf("      Tri[0]: (%u, %u, %u) Tri[%u]: (%u, %u, %u)\n",
             idxBuf[0], idxBuf[1], idxBuf[2],
             tricount - 1,
             idxBuf[(tricount - 1) * 3 + 0], idxBuf[(tricount - 1) * 3 + 1], idxBuf[(tricount - 1) * 3 + 2]);
    }
    api->UnlockRenderingState(state);
  }

  api->UnlockRendering(fileCookie, seqH[1]);
  api->CloseSequence(fileCookie, seqH[1]);
  api->CloseModel(fileCookie, modelH[1]);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [assets_dir]\n", argv[0]);
    return 1;
  }
  const char *assetsDir = (argc >= 3) ? argv[2] : "GRN_assets";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== NPC, Interactive Props & Animation Speed Oracle Test ===\n");

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  for (int fmt = 7; fmt <= 12; ++fmt) {
    api.AllowTextureFormat(fileCookie, fmt);
  }

  char path[MAX_PATH];

  /* 1. Test NPC Models */
  const char *npcs[] = {
    "BARBARIAN.grn",
    "ADELINA.grn",
    "AMAZONE.grn",
    "ANDUCAR.grn",
    "BAT.grn"
  };
  for (size_t i = 0; i < sizeof(npcs) / sizeof(npcs[0]); ++i) {
    snprintf(path, sizeof(path), "%s/%s", assetsDir, npcs[i]);
    TestModelRender(&api, fileCookie, path, npcs[i]);
  }

  /* 2. Test Interactive Props */
  const char *props[] = {
    "BARREL.grn",
    "CHEST.grn",
    "CHEST1.grn",
    "CHEST2.grn"
  };
  for (size_t i = 0; i < sizeof(props) / sizeof(props[0]); ++i) {
    snprintf(path, sizeof(path), "%s/%s", assetsDir, props[i]);
    TestModelRender(&api, fileCookie, path, props[i]);
  }

  /* 3. Test Animation Speed Parameters */
  printf("\n=== Testing Animation Speed Parameters ===\n");
  snprintf(path, sizeof(path), "%s/SERAPHIM.grn", assetsDir);
  uint32_t seraModel[2] = {0, 0};
  api.OpenModel(fileCookie, path, seraModel);
  uint32_t seraSeq[2] = {0, 0};
  api.OpenSequence(fileCookie, seraModel[1], seraSeq);

  snprintf(path, sizeof(path), "%s/SERA_WALK_1H.grn", assetsDir);
  uint32_t seraAnim[2] = {0, 0};
  api.OpenAnimation(fileCookie, path, seraAnim);

  uint32_t seraCtrl[4] = {0, 0, 0, 0};
  api.AddControlledAnimation(fileCookie, seraSeq[1], fileCookie, seraAnim[1], seraCtrl);

  /* Set speed multiplier parameter (param 2) to 1.75 */
  rc = api.SetAnimationParameter(seraCtrl[0], seraCtrl[1], seraCtrl[2], 2, 1.75);
  printf("SetAnimationParameter(param 2, speed=1.75): rc=%d\n", rc);

  double scaleVal = 0.0;
  rc = api.GetAnimationParameter(seraCtrl[0], seraCtrl[1], seraCtrl[2], 2, &scaleVal);
  printf("GetAnimationParameter(param 2): rc=%d scale=%.4f\n", rc, (float)scaleVal);

  for (int step = 0; step < 3; ++step) {
    api.AdvanceTime(fileCookie, 0.033333);
    uint32_t lockBuf[8];
    memset(lockBuf, 0, sizeof(lockBuf));
    api.LockSequenceForRendering(fileCookie, seraSeq[1], 0x39, lockBuf);
    uint32_t state[64];
    memset(state, 0, sizeof(state));
    api.LockNextRenderingState(fileCookie, seraSeq[1], state);
    float *posBuf = (float*)(uintptr_t)state[16];
    uint32_t vcount = state[14];
    if (posBuf && vcount > 0) {
      printf("  Step %d (dt=0.0333, scale=1.75) Pos[0]: (%.2f, %.2f, %.2f)\n",
             step, posBuf[0], posBuf[1], posBuf[2]);
    }
    api.UnlockRenderingState(state);
    api.UnlockRendering(fileCookie, seraSeq[1]);
  }

  api.CloseSequence(fileCookie, seraSeq[1]);
  api.CloseModel(fileCookie, seraModel[1]);
  api.CloseAnimation(fileCookie, seraAnim[1]);

  api.Close(fileCookie);
  FreeGrannyApi(&api);
  printf("=== NPC, Interactive Props & Animation Speed Test Complete ===\n");
  return 0;
}