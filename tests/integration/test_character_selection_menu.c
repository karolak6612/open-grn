/* Test case validation */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "test_common.h"

typedef struct {
  const char *Name;
  const char *ModelFile;
  const char *AnimFile;
  const char *ArmorFile;
  const char *WeaponFile;
  float PosX, PosY, PosZ;
  float YawDeg;
} CharacterSelectionSlot;

/* Class model file names, verified present in GRN_assets/. The four that
   used to read WOODELF/DARKELF/MAGE/VAMPYRE.GRN do not exist under those
   names - Engine ships them as ELVE_SORCERESS, DARKELVE, MAGICIAN and
   VLADY_D - so half this probe was failing OpenModel with rc=13 and
   testing nothing for those slots. */
static const CharacterSelectionSlot kSelectionSlots[] = {
  { "DWARF",     "DWARF.GRN",     "DWARF_AM_BROSCHE.GRN",  NULL,               NULL,             -150.0f,  200.0f, 25.0f,  30.0f },
  { "GLADIATOR", "GLADIATOR.GRN", "GLADARMOR01.GRN",       "GLADGLOVES01.GRN", "SWORD_LONG01.GRN", -80.0f,  250.0f, 30.0f,  15.0f },
  { "SERAPHIM",  "SERAPHIM.GRN",  "SERAARMOR02.GRN",       "SERASHOULDER02.GRN","SWORD_LONG01.GRN",  0.0f,  270.0f, 35.0f,   0.0f },
  { "WOODELF",   "ELVE_SORCERESS.GRN", NULL,               NULL,               "BOW_ELB.GRN",      80.0f,  250.0f, 30.0f, -15.0f },
  { "DARKELF",   "DARKELVE.GRN",  NULL,                    NULL,  "WEAPON_DUNKELELF_01.GRN", 150.0f, 200.0f, 25.0f, -30.0f },
  { "MAGE",      "MAGICIAN.GRN",  "MAGICIAN_COWL.GRN",     NULL,               "STAFF_FIGHT.GRN", -120.0f, 120.0f, 20.0f,  60.0f },
  { "VAMPYRE",   "VLADY_D.GRN",   "VLADY_D_HAIR.GRN",      NULL,               NULL,              120.0f,  120.0f, 20.0f, -60.0f },
  { "DAEMONIA",  "DAEMONIA.GRN",  "DAEMONENFUERST.GRN",    NULL,               NULL,                0.0f,  150.0f, 15.0f, 180.0f },
};

#define SLOT_COUNT ((int)(sizeof(kSelectionSlots) / sizeof(kSelectionSlots[0])))

static void DumpSequenceRendering(GrannyApi *api, uint32_t fileCookie, uint32_t seqCookie, const char *tag) {
  uint32_t lockBuf[8];
  memset(lockBuf, 0, sizeof(lockBuf));
  int count = 0;
  int rc = api->LockSequenceForRendering(fileCookie, seqCookie, 0x39, lockBuf);
  if (rc != 0) {
    printf("  [%s] LockSequenceForRendering failed rc=%d\n", tag, rc);
    return;
  }
  api->GetRenderingStatesLeft(fileCookie, seqCookie, &count);
  printf("  [%s] RenderPasses: %d\n", tag, count);

  for (int p = 0; p < count; ++p) {
    uint32_t rawState[64];
    memset(rawState, 0, sizeof(rawState));
    rc = api->LockNextRenderingState(fileCookie, seqCookie, rawState);

    uint32_t unskinned = rawState[7];
    float *d3dMat = (float*)(uintptr_t)rawState[8];
    uint32_t bVar4 = rawState[9];
    uint32_t vcount = rawState[14];
    float *posBuf = (float*)(uintptr_t)rawState[16];
    float *normBuf = (float*)(uintptr_t)rawState[40];
    uint32_t tricount = rawState[44];
    uint16_t *idxBuf = (uint16_t*)(uintptr_t)rawState[46];

    printf("    Pass %d: rc=%d unsk=%u bVar4=%u vcount=%u tris=%u\n",
           p, rc, unskinned, bVar4, vcount, tricount);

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
      float n0 = isnan(normBuf[0]) ? 0.0f : normBuf[0];
      float n1 = isnan(normBuf[1]) ? 0.0f : normBuf[1];
      float n2 = isnan(normBuf[2]) ? 0.0f : normBuf[2];
      float ne0 = isnan(normBuf[(vcount - 1) * 3 + 0]) ? 0.0f : normBuf[(vcount - 1) * 3 + 0];
      float ne1 = isnan(normBuf[(vcount - 1) * 3 + 1]) ? 0.0f : normBuf[(vcount - 1) * 3 + 1];
      float ne2 = isnan(normBuf[(vcount - 1) * 3 + 2]) ? 0.0f : normBuf[(vcount - 1) * 3 + 2];
      printf("      Nrm[0]: (%.2f, %.2f, %.2f) Nrm[%u]: (%.2f, %.2f, %.2f)\n",
             n0, n1, n2, vcount - 1, ne0, ne1, ne2);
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
  setvbuf(stdout, NULL, _IONBF, 0);

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Character Selection Menu Multi-Object Oracle Test ===\n");

  uint32_t fileCookie = 0;

  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d validCookie=%d\n", rc, (fileCookie != 0));

  for (int fmt = 7; fmt <= 12; ++fmt) {
    api.AllowTextureFormat(fileCookie, fmt);
  }

  uint32_t charSeq[SLOT_COUNT] = {0};
  uint32_t armorSeq[SLOT_COUNT] = {0};
  uint32_t weaponSeq[SLOT_COUNT] = {0};

  for (int i = 0; i < SLOT_COUNT; ++i) {
    const CharacterSelectionSlot *slot = &kSelectionSlots[i];
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s/%s", assetsDir, slot->ModelFile);

    uint32_t modelH[2] = {0};
    rc = api.OpenModel(fileCookie, path, modelH);
    if (rc != 0 || modelH[1] == 0) {
      printf("Slot %d (%s): OpenModel failed rc=%d\n", i, slot->Name, rc);
      continue;
    }

    uint32_t seqH[2] = {0};
    rc = api.OpenSequence(fileCookie, modelH[1], seqH);
    charSeq[i] = seqH[1];

    /* Set character position on its pedestal */
    float pos[3] = { slot->PosX, slot->PosY, slot->PosZ };
    api.SetSequencePosition(fileCookie, seqH[1], pos);

    /* Set character yaw rotation */
    float rad = slot->YawDeg * 3.14159265f / 180.0f;
    float c = cosf(rad);
    float s = sinf(rad);
    float yawMat[9] = {
      c,  s, 0.0f,
     -s,  c, 0.0f,
      0.0f, 0.0f, 1.0f
    };
    api.SetSequenceOrientationM(fileCookie, seqH[1], yawMat);

    /* Add animation if present */
    if (slot->AnimFile) {
      char apath[MAX_PATH];
      snprintf(apath, sizeof(apath), "%s/%s", assetsDir, slot->AnimFile);
      uint32_t animH[2] = {0};
      if (api.OpenAnimation(fileCookie, apath, animH) == 0 && animH[1] != 0) {
        uint32_t ctrlH[4] = {0};
        api.AddControlledAnimation(fileCookie, seqH[1], fileCookie, animH[1], ctrlH);
      }
    }

    /* Add armor if present */
    if (slot->ArmorFile) {
      char armpath[MAX_PATH];
      snprintf(armpath, sizeof(armpath), "%s/%s", assetsDir, slot->ArmorFile);
      uint32_t armModelH[2] = {0};
      if (api.OpenModel(fileCookie, armpath, armModelH) == 0 && armModelH[1] != 0) {
        uint32_t armSeqH[2] = {0};
        api.OpenSequence(fileCookie, armModelH[1], armSeqH);
        armorSeq[i] = armSeqH[1];
        api.WearSequence(fileCookie, armSeqH[1], fileCookie, seqH[1]);
      }
    }

    /* Add weapon if present */
    if (slot->WeaponFile) {
      char weppath[MAX_PATH];
      snprintf(weppath, sizeof(weppath), "%s/%s", assetsDir, slot->WeaponFile);
      uint32_t wepModelH[2] = {0};
      if (api.OpenModel(fileCookie, weppath, wepModelH) == 0 && wepModelH[1] != 0) {
        uint32_t wepSeqH[2] = {0};
        api.OpenSequence(fileCookie, wepModelH[1], wepSeqH);
        weaponSeq[i] = wepSeqH[1];
        api.AttachSequence(fileCookie, wepSeqH[1], 0, fileCookie, seqH[1], 15, 0x1ff, 0);
      }
    }

    printf("Slot %d (%s): Initialized at pos=[%.1f, %.1f, %.1f] yaw=%.1f deg\n",
           i, slot->Name, slot->PosX, slot->PosY, slot->PosZ, slot->YawDeg);
  }

  /* Advance playback time across multiple frames */
  printf("\n--- Advancing Time: 5 Frames (dt=0.0333s) ---\n");
  for (int step = 0; step < 5; ++step) {
    api.AdvanceTime(fileCookie, 0.033333333);
  }

  /* Sequentially render all heroes and their equipment */
  printf("\n--- Rendering Character Selection Scene ---\n");
  for (int i = 0; i < SLOT_COUNT; ++i) {
    if (charSeq[i] == 0) continue;
    char tag[64];
    snprintf(tag, sizeof(tag), "HERO_%s", kSelectionSlots[i].Name);
    DumpSequenceRendering(&api, fileCookie, charSeq[i], tag);

    if (armorSeq[i] != 0) {
      snprintf(tag, sizeof(tag), "ARMOR_%s", kSelectionSlots[i].Name);
      DumpSequenceRendering(&api, fileCookie, armorSeq[i], tag);
    }
    if (weaponSeq[i] != 0) {
      snprintf(tag, sizeof(tag), "WEAPON_%s", kSelectionSlots[i].Name);
      DumpSequenceRendering(&api, fileCookie, weaponSeq[i], tag);
    }
  }

  api.Close(fileCookie);
  FreeGrannyApi(&api);

  printf("\n=== Character Selection Menu Oracle Test Complete ===\n");
  return 0;
}