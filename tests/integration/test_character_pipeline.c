#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

static void DumpRenderState(GrannyApi *api, uint32_t fileCookie, uint32_t seqCookie, const char *tag) {
  uint32_t lockBuf[8];
  memset(lockBuf, 0, sizeof(lockBuf));
  int count = 0;
  api->LockSequenceForRendering(fileCookie, seqCookie, 0x39, lockBuf);
  api->GetRenderingStatesLeft(fileCookie, seqCookie, &count);

  printf("  [%s] RenderPasses: %d\n", tag, count);

  for (int p = 0; p < count; ++p) {
    uint32_t rawState[64];
    memset(rawState, 0, sizeof(rawState));
    int rc = api->LockNextRenderingState(fileCookie, seqCookie, rawState);

    uint32_t unskinned = rawState[7];
    float *d3dMat = (float*)(uintptr_t)rawState[8];
    uint32_t bVar4 = rawState[9];
    uint32_t vcount = rawState[14];
    float *posBuf = (float*)(uintptr_t)rawState[16];
    float *uvBuf = (float*)(uintptr_t)rawState[22];
    float *normBuf = (float*)(uintptr_t)rawState[40];
    uint32_t tricount = rawState[44];
    uint16_t *idxBuf = (uint16_t*)(uintptr_t)rawState[46];

    printf("    Pass %d: rc=%d unsk=%u bVar4=%u vcount=%u tris=%u\n",
           p, rc, unskinned, bVar4, vcount, tricount);
    /* Full state validation. */
    {
      static const int kPointerSlot[0x33] = {
        [8] = 1, [0x10] = 1, [0x16] = 1, [0x1C] = 1,
        [0x22] = 1, [0x28] = 1, [0x2E] = 1,
      };
      printf("      state:");
      for (int d = 4; d < 0x33; ++d) {
        if (kPointerSlot[d]) printf(" [%02X]=%s", d, rawState[d] ? "P" : "0");
        else printf(" [%02X]=%u", d, rawState[d]);
      }
      printf("\n");
    }

    if (d3dMat) {
      printf("      D3D Mat R0: [%.3f, %.3f, %.3f, %.3f]\n", d3dMat[0], d3dMat[1], d3dMat[2], d3dMat[3]);
      printf("      D3D Mat R1: [%.3f, %.3f, %.3f, %.3f]\n", d3dMat[4], d3dMat[5], d3dMat[6], d3dMat[7]);
      printf("      D3D Mat R2: [%.3f, %.3f, %.3f, %.3f]\n", d3dMat[8], d3dMat[9], d3dMat[10], d3dMat[11]);
      printf("      D3D Mat R3: [%.3f, %.3f, %.3f, %.3f]\n", d3dMat[12], d3dMat[13], d3dMat[14], d3dMat[15]);
    }

    if (posBuf && vcount > 0) {
      printf("      Pos[0]: (%.2f, %.2f, %.2f) Pos[%u]: (%.2f, %.2f, %.2f)\n",
             posBuf[0], posBuf[1], posBuf[2],
             vcount - 1,
             posBuf[(vcount - 1) * 3 + 0], posBuf[(vcount - 1) * 3 + 1], posBuf[(vcount - 1) * 3 + 2]);
    }

    if (normBuf && vcount > 0) {
      printf("      Nrm[0]: (%.2f, %.2f, %.2f) Nrm[%u]: (%.2f, %.2f, %.2f)\n",
             normBuf[0], normBuf[1], normBuf[2],
             vcount - 1,
             normBuf[(vcount - 1) * 3 + 0], normBuf[(vcount - 1) * 3 + 1], normBuf[(vcount - 1) * 3 + 2]);
    }

    if (uvBuf && vcount > 0) {
      printf("      UV[0]: (%.3f, %.3f) UV[%u]: (%.3f, %.3f)\n",
             uvBuf[0], uvBuf[1],
             vcount - 1,
             uvBuf[(vcount - 1) * 3 + 0], uvBuf[(vcount - 1) * 3 + 1]);
    }

    if (idxBuf && tricount > 0) {
      printf("      Tri[0]: (%u, %u, %u) Tri[%u]: (%u, %u, %u)\n",
             idxBuf[0], idxBuf[1], idxBuf[2],
             tricount - 1,
             idxBuf[(tricount - 1) * 3 + 0], idxBuf[(tricount - 1) * 3 + 1], idxBuf[(tricount - 1) * 3 + 2]);
    }

    api->UnlockRenderingState(rawState);
  }

  api->UnlockRendering(fileCookie, seqCookie);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [assets_dir]\n", argv[0]);
    return 1;
  }

  const char *assetsDir = (argc >= 3) ? argv[2] : "GRN_assets";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Character Pipeline Oracle Test ===\n");

  uint32_t fileCookie = 0;

  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d validCookie=%d\n", rc, (fileCookie != 0));

  for (int fmt = 7; fmt <= 12; ++fmt) {
    api.AllowTextureFormat(fileCookie, fmt);
  }

  char path[MAX_PATH];

  /* Helper to drain textures */
  #define DRAIN_TEXTURES() do { \
    int texCount = 0; \
    api.GetNewTexturesLeft(fileCookie, &texCount); \
    for (int t = 0; t < texCount; ++t) { \
      uint32_t texState[32]; \
      memset(texState, 0, sizeof(texState)); \
      api.LockNextNewTexture(fileCookie, texState); \
      api.UnlockNewTexture(texState, 0x2000 + t); \
    } \
  } while (0)

  /* 1. Load Seraphim Character Model */
  snprintf(path, sizeof(path), "%s/SERAPHIM.grn", assetsDir);
  uint32_t charModelH[2] = {0, 0};
  rc = api.OpenModel(fileCookie, path, charModelH);
  printf("OpenModel(SERAPHIM): rc=%d validModel=%d\n", rc, (charModelH[1] != 0));
  DRAIN_TEXTURES();

  uint32_t charSeqH[2] = {0, 0};
  rc = api.OpenSequence(fileCookie, charModelH[1], charSeqH);
  printf("OpenSequence(SERAPHIM): rc=%d validSeq=%d\n", rc, (charSeqH[1] != 0));

  /* 2. Load and Bind Idle Animation */
  snprintf(path, sizeof(path), "%s/SERA_IDLE_1H.grn", assetsDir);
  uint32_t animH[2] = {0, 0};
  rc = api.OpenAnimation(fileCookie, path, animH);
  printf("OpenAnimation(SERA_IDLE_1H): rc=%d validAnim=%d\n", rc, (animH[1] != 0));

  uint32_t ctrlH[4] = {0, 0, 0, 0};
  rc = api.AddControlledAnimation(fileCookie, charSeqH[1], fileCookie, animH[1], ctrlH);
  printf("AddControlledAnimation: rc=%d validCtrl=%d\n", rc, (ctrlH[1] != 0));

  /* 3. Load and Wear Armor, Boots, Gloves, Wings */
  const char *wornNames[] = {
    "SERAARMOR01.grn",
    "SERABOOTS01.grn",
    "SERAGLOVES01.grn",
    "SERAWINGS01.grn"
  };
  uint32_t wornModels[4][2];
  uint32_t wornSeqs[4][2];

  for (int w = 0; w < 4; ++w) {
    snprintf(path, sizeof(path), "%s/%s", assetsDir, wornNames[w]);
    printf("Attempting OpenModel on path: '%s'\n", path);
    rc = api.OpenModel(fileCookie, path, wornModels[w]);
    printf("OpenModel(%s): rc=%d validModel=%d\n", wornNames[w], rc, (wornModels[w][1] != 0));
    DRAIN_TEXTURES();
    rc = api.OpenSequence(fileCookie, wornModels[w][1], wornSeqs[w]);
    printf("OpenSequence(%s): rc=%d validSeq=%d\n", wornNames[w], rc, (wornSeqs[w][1] != 0));
    rc = api.WearSequence(fileCookie, wornSeqs[w][1], fileCookie, charSeqH[1]);
    printf("WearSequence(%s): rc=%d\n", wornNames[w], rc);
  }

  /* 4. Load and Attach Sword to Right Hand and Shield to Left Hand */
  int rHandBone = 0, lHandBone = 0;
  api.GetBoneIndexFromName(fileCookie, charSeqH[1], "Bip01 R Hand", &rHandBone);
  api.GetBoneIndexFromName(fileCookie, charSeqH[1], "Bip01 L Hand", &lHandBone);
  printf("Bones: R_Hand=%d, L_Hand=%d\n", rHandBone, lHandBone);

  snprintf(path, sizeof(path), "%s/SWORD_LONG01.grn", assetsDir);
  uint32_t swordModelH[2] = {0, 0};
  uint32_t swordSeqH[2] = {0, 0};
  rc = api.OpenModel(fileCookie, path, swordModelH);
  DRAIN_TEXTURES();
  rc = api.OpenSequence(fileCookie, swordModelH[1], swordSeqH);
  rc = api.AttachSequence(fileCookie, swordSeqH[1], 0, fileCookie, charSeqH[1], rHandBone, 0x1ff, 0x1ff);
  printf("AttachSequence(SWORD_LONG01 onto R_Hand): rc=%d\n", rc);

  snprintf(path, sizeof(path), "%s/SERASHIELD02.grn", assetsDir);
  uint32_t shieldModelH[2] = {0, 0};
  uint32_t shieldSeqH[2] = {0, 0};
  rc = api.OpenModel(fileCookie, path, shieldModelH);
  DRAIN_TEXTURES();
  rc = api.OpenSequence(fileCookie, shieldModelH[1], shieldSeqH);
  rc = api.AttachSequence(fileCookie, shieldSeqH[1], 0, fileCookie, charSeqH[1], lHandBone, 0x1ff, 0x1ff);
  printf("AttachSequence(SERASHIELD02 onto L_Hand): rc=%d\n", rc);

  /* 5. Advance Animation and Sample Frames */
  for (int frame = 0; frame < 5; ++frame) {
    printf("\n=== Frame %d ===\n", frame);
    api.AdvanceTime(fileCookie, 0.033333);

    DumpRenderState(&api, fileCookie, charSeqH[1], "SERAPHIM");
    for (int w = 0; w < 4; ++w) {
      DumpRenderState(&api, fileCookie, wornSeqs[w][1], wornNames[w]);
    }
    DumpRenderState(&api, fileCookie, swordSeqH[1], "SWORD_LONG01");
    DumpRenderState(&api, fileCookie, shieldSeqH[1], "SERASHIELD02");
  }

  /* Cleanup */
  api.Close(fileCookie);
  FreeGrannyApi(&api);
  printf("\n=== Character Pipeline Test Complete ===\n");
  return 0;
}