#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "test_common.h"

int main(int argc, char **argv) {
  if (argc < 2) return 1;
  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Dwarf Pipeline Oracle Test ===\n");
  uint32_t fc = 0;
  const char *v1 = "1.2b", *v2 = "win32", *v3 = "10-4-2000", *v4 = "(C) Copyright 1999-2000 RAD Game Tools, Inc.  All Rights Reserved.";
  OpenGrannySession(&api, &fc);
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(fc, f);

  #define DRAIN_TEXTURES() do { \
    int tc = 0; api.GetNewTexturesLeft(fc, &tc); \
    for (int t = 0; t < tc; ++t) { \
      uint32_t ts[32]; memset(ts, 0, sizeof(ts)); \
      api.LockNextNewTexture(fc, ts); api.UnlockNewTexture(ts, 0x2000 + t); \
    } \
  } while (0)

  // 1. Open Dwarf model & transform
  uint32_t dwarfModelH[2] = {0, 0};
  int rc = api.OpenModel(fc, "GRN_assets/DWARF.grn", dwarfModelH);
  printf("OpenModel(DWARF): rc=%d validModel=%d\n", rc, dwarfModelH[1] != 0);
  DRAIN_TEXTURES();

  float pos0[3] = {0.0f, 0.0f, 0.0f};
  float mat0[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
  rc = api.TransformModel(fc, dwarfModelH[1], pos0, mat0);
  printf("TransformModel(DWARF): rc=%d\n", rc);

  uint32_t dwarfSeqH[2] = {0, 0};
  rc = api.OpenSequence(fc, dwarfModelH[1], dwarfSeqH);
  printf("OpenSequence(DWARF): rc=%d validSeq=%d\n", rc, dwarfSeqH[1] != 0);

  // 2. Open Idle animation & AddControlledAnimation
  uint32_t animH[2] = {0, 0};
  rc = api.OpenAnimation(fc, "GRN_assets/DWAR_IDLE_1H.grn", animH);
  printf("OpenAnimation(DWAR_IDLE_1H): rc=%d validAnim=%d\n", rc, animH[1] != 0);
  uint32_t ctrl[4] = {0};
  rc = api.AddControlledAnimation(fc, dwarfSeqH[1], fc, animH[1], ctrl);
  printf("AddControlledAnimation: rc=%d validCtrl=%d\n", rc, ctrl[0] != 0);

  // 3. Open and Wear Dwarf armor parts
  const char *parts[] = {
    "GRN_assets/DWARF_BLACK_BODY.grn",
    "GRN_assets/DWARF_BLACK_BOOTS.grn",
    "GRN_assets/DWARF_BLACK_GLOVES.grn",
    "GRN_assets/DWARF_BLACK_HELMET.grn",
    "GRN_assets/DWARF_BLACK_SHOULDER.grn"
  };
  for (int i = 0; i < 5; ++i) {
    uint32_t partModelH[2] = {0, 0}, partSeqH[2] = {0, 0};
    rc = api.OpenModel(fc, parts[i], partModelH);
    DRAIN_TEXTURES();
    rc = api.TransformModel(fc, partModelH[1], pos0, mat0);
    rc = api.OpenSequence(fc, partModelH[1], partSeqH);
    rc = api.WearSequence(fc, partSeqH[1], fc, dwarfSeqH[1]);
    printf("WearSequence(%s): rc=%d\n", parts[i], rc);
  }

  // 4. Advance time and sample
  for (int step = 0; step < 3; ++step) {
    api.AdvanceTime(fc, 0.033333);
    printf("\n=== Step %d ===\n", step);

    uint32_t lb[8]; memset(lb, 0, sizeof(lb));
    api.LockSequenceForRendering(fc, dwarfSeqH[1], 0x39, lb);
    int passes = 0;
    api.GetRenderingStatesLeft(fc, dwarfSeqH[1], &passes);
    printf("  DWARF passes: %d\n", passes);
    for (int p = 0; p < passes; ++p) {
      uint32_t st[64]; memset(st, 0, sizeof(st));
      api.LockNextRenderingState(fc, dwarfSeqH[1], st);
      float *pos = (float*)(uintptr_t)st[16];
      float *nrm = (float*)(uintptr_t)st[17];
      uint32_t vc = st[14];
      uint32_t tc = st[15];
      if (pos && vc > 0) {
        printf("    Pass %d: vcount=%u tris=%u Pos[0]=(%.3f, %.3f, %.3f) Pos[%u]=(%.3f, %.3f, %.3f)\n",
               p, vc, tc, pos[0], pos[1], pos[2], vc - 1, pos[(vc-1)*3], pos[(vc-1)*3+1], pos[(vc-1)*3+2]);
      }
      api.UnlockRenderingState(st);
    }
    api.UnlockRendering(fc, dwarfSeqH[1]);
  }

  printf("\n=== Dwarf Pipeline Test Complete ===\n");
  api.Close(fc);
  return 0;
}