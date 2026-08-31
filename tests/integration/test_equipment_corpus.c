/* Test case validation */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>

#include "../common/test_common.h"

typedef struct {
  char Name[256];
  uint32_t Offset;
  uint32_t Size;
  uint32_t ShardIndex;
} PakFileEntry;

typedef struct {
  FILE *Shards[16];
  int ShardCount;
  PakFileEntry *Entries;
  int EntryCount;
  int EntryCapacity;
} PakFileSystem;

typedef struct {
  PakFileSystem *Fs;
  int ShardIndex;
  uint32_t BaseOffset;
  uint32_t CurrentOffset;
  uint32_t FileSize;
} PakOpenFile;

static PakFileSystem g_PakFs;

static void InitPakFileSystem(const char *pakDir) {
  memset(&g_PakFs, 0, sizeof(g_PakFs));

  for (int s = 0; s < 16; ++s) {
    char path[MAX_PATH];
    FILE *fs = NULL;
    if (s == 0) {
      snprintf(path, sizeof(path), "%s/models.pak", pakDir);
      fs = fopen(path, "rb");
      if (!fs) {
        snprintf(path, sizeof(path), "%s/MODELS.PAK", pakDir);
        fs = fopen(path, "rb");
      }
    }
    if (!fs) {
      snprintf(path, sizeof(path), "%s/models%02d.pak", pakDir, s);
      fs = fopen(path, "rb");
    }
    if (!fs) {
      snprintf(path, sizeof(path), "%s/MODELS%02d.PAK", pakDir, s);
      fs = fopen(path, "rb");
    }
    if (fs) {
      g_PakFs.Shards[s] = fs;
      if (s >= g_PakFs.ShardCount) g_PakFs.ShardCount = s + 1;
    }
  }

  /* Also open Models.tmp if available for rapid lookup */
  char path[MAX_PATH];
  snprintf(path, sizeof(path), "%s/Models.tmp", pakDir);
  FILE *ftmp = fopen(path, "rb");
  if (!ftmp) {
    snprintf(path, sizeof(path), "%s/MODELS.TMP", pakDir);
    ftmp = fopen(path, "rb");
  }
  if (ftmp) {
    uint8_t header[256];
    if (fread(header, 1, 256, ftmp) == 256 && memcmp(header, "MDT\x02", 4) == 0) {
      uint32_t count1 = *(uint32_t*)(header + 16);
      uint32_t count2 = *(uint32_t*)(header + 20);
      uint32_t total = count1 + count2;
      
      if (total > 0 && total < 100000) {
        g_PakFs.Entries = (PakFileEntry*)calloc(total, sizeof(PakFileEntry));
        g_PakFs.EntryCapacity = total;
        
        fseek(ftmp, 0x118, SEEK_SET);

        /* Read count1 entries of 0x4AA bytes */
        for (uint32_t i = 0; i < count1; ++i) {
          uint8_t raw[0x4AA];
          if (fread(raw, 1, 0x4AA, ftmp) != 0x4AA) break;
          char *name = (char*)raw;
          uint32_t off = *(uint32_t*)(raw + 0x24);
          uint32_t sz = *(uint32_t*)(raw + 0x28);
          uint32_t shard = *(uint32_t*)(raw + 0x20);

          if (name[0] != '\0' && sz > 0) {
            strncpy(g_PakFs.Entries[g_PakFs.EntryCount].Name, name, 255);
            g_PakFs.Entries[g_PakFs.EntryCount].Offset = off;
            g_PakFs.Entries[g_PakFs.EntryCount].Size = sz;
            g_PakFs.Entries[g_PakFs.EntryCount].ShardIndex = (shard < 16) ? shard : 0;
            g_PakFs.EntryCount++;
          }
        }

        /* Test validation */
        for (uint32_t i = 0; i < count2; ++i) {
          uint8_t raw[0x100];
          if (fread(raw, 1, 0x100, ftmp) != 0x100) break;
          char *name = (char*)raw;
          uint32_t off = *(uint32_t*)(raw + 0x24);
          uint32_t sz = *(uint32_t*)(raw + 0x28);
          uint32_t shard = *(uint32_t*)(raw + 0x20);

          if (name[0] != '\0' && sz > 0) {
            strncpy(g_PakFs.Entries[g_PakFs.EntryCount].Name, name, 255);
            g_PakFs.Entries[g_PakFs.EntryCount].Offset = off;
            g_PakFs.Entries[g_PakFs.EntryCount].Size = sz;
            g_PakFs.Entries[g_PakFs.EntryCount].ShardIndex = (shard < 16) ? shard : 0;
            g_PakFs.EntryCount++;
          }
        }
      }
    }
    fclose(ftmp);
  }
}

static void FreePakFileSystem(void) {
  for (int s = 0; s < 16; ++s) {
    if (g_PakFs.Shards[s]) {
      fclose(g_PakFs.Shards[s]);
      g_PakFs.Shards[s] = NULL;
    }
  }
  if (g_PakFs.Entries) {
    free(g_PakFs.Entries);
    g_PakFs.Entries = NULL;
  }
  g_PakFs.EntryCount = 0;
}

static int __stdcall EnginePakOpen(void *context, const char *name, void **outFileHandle) {
  (void)context;
  if (!name || !outFileHandle) return 13;

  /* Strip path components or check basename */
  const char *baseName = strrchr(name, '/');
  if (!baseName) baseName = strrchr(name, '\\');
  baseName = baseName ? baseName + 1 : name;

  for (int i = 0; i < g_PakFs.EntryCount; ++i) {
    if (_stricmp(baseName, g_PakFs.Entries[i].Name) == 0 || _stricmp(name, g_PakFs.Entries[i].Name) == 0) {
      int shard = g_PakFs.Entries[i].ShardIndex;
      if (g_PakFs.Shards[shard]) {
        PakOpenFile *handle = (PakOpenFile*)malloc(sizeof(PakOpenFile));
        handle->Fs = &g_PakFs;
        handle->ShardIndex = shard;
        handle->BaseOffset = g_PakFs.Entries[i].Offset;
        handle->CurrentOffset = 0;
        handle->FileSize = g_PakFs.Entries[i].Size;
        *outFileHandle = handle;
        return 0; /* success */
      }
    }
  }

  *outFileHandle = NULL;
  return 13;
}

static int __stdcall EnginePakClose(void *context, void *fileHandle) {
  (void)context;
  if (fileHandle) {
    free(fileHandle);
  }
  return 0;
}

static int __stdcall EnginePakSeek(void *context, void *fileHandle, int offset) {
  (void)context;
  if (!fileHandle) return 13;
  PakOpenFile *handle = (PakOpenFile*)fileHandle;

  if (offset < 0) offset = 0;
  if ((uint32_t)offset > handle->FileSize) offset = (int)handle->FileSize;
  handle->CurrentOffset = (uint32_t)offset;
  return 0;
}

static int __stdcall EnginePakRead(void *context, void *fileHandle, int bytesToRead, void *buffer) {
  (void)context;
  if (!fileHandle || !buffer || bytesToRead <= 0) return 13;
  PakOpenFile *handle = (PakOpenFile*)fileHandle;

  if (handle->CurrentOffset + (uint32_t)bytesToRead > handle->FileSize) {
    bytesToRead = (int)(handle->FileSize - handle->CurrentOffset);
  }
  if (bytesToRead <= 0) {
    return 0;
  }

  FILE *fp = g_PakFs.Shards[handle->ShardIndex];
  if (!fp) return 13;
  long seekPos = (long)(handle->BaseOffset + handle->CurrentOffset);
  fseek(fp, seekPos, SEEK_SET);
  size_t n = fread(buffer, 1, (size_t)bytesToRead, fp);
  handle->CurrentOffset += (uint32_t)n;
  return (n == (size_t)bytesToRead) ? 0 : 13;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [pak_dir]\n", argv[0]);
    return 1;
  }

  const char *pakDir = (argc >= 3) ? argv[2] : "E:/Games/Engine Gold/PAK";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Gold Item & Equipment 3D Orientation Oracle Test ===\n");

  InitPakFileSystem(pakDir);

  uint32_t fileCookie = 0;

  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d validCookie=%d\n", rc, (fileCookie != 0));

  /* Register PAK Filesystem */
  rc = api.SetFilesystem(fileCookie, (void*)EnginePakOpen, (void*)EnginePakClose, (void*)EnginePakSeek, (void*)EnginePakRead);
  printf("SetFilesystem: rc=%d\n", rc);

  /* Allow Direct3D texture formats */
  for (int fmt = 7; fmt <= 12; ++fmt) {
    api.AllowTextureFormat(fileCookie, fmt);
  }

  /* Broad real Engine Gold Items across all classes and equipment types */
  const char *items[] = {
    "SERAARMOR01.GRN",
    "SERABOOTS01.GRN",
    "SERAGLOVES01.GRN",
    "SERAWINGS01.GRN",
    "SERASHIELD02.GRN",
    "SERASHOULDER02.GRN",
    "SERAARMOR02.GRN",
    "SERABELT02.GRN",
    "AXE_2H.GRN",
    "AXE_WAR.GRN",
    "BOW_LONG.GRN",
    "BOW_SHORT.GRN",
    "SWORD_2HANDED.GRN",
    "SWORD_BASTARD.GRN",
    "SHIELD_KITE.GRN",
    "SHIELD_ROUND.GRN",
    "SHIELD_TOWER.GRN",
    "DAGGER.GRN",
    "STAFF_MAGE.GRN",
    "HAMMER_WAR.GRN",
    "DAEM_SCHWERT01.GRN",
    "DAEM_SCHWERT02.GRN",
    "DAEM_SCHWERT03.GRN",
    "DAEM_SCHWERT04.GRN"
  };
  int numItems = sizeof(items) / sizeof(items[0]);

  for (int i = 0; i < numItems; ++i) {
    printf("\n--- Testing Item: %s ---\n", items[i]);

    uint32_t modelH[2] = {0, 0};
    rc = api.OpenModel(fileCookie, items[i], modelH);
    printf("OpenModel('%s'): rc=%d hasHandle=%d\n", items[i], rc, (modelH[1] != 0));
    if (rc != 0 || modelH[1] == 0) continue;

    /* Drain external textures */
    int texCount = 0;
    api.GetNewTexturesLeft(fileCookie, &texCount);
    for (int t = 0; t < texCount; ++t) {
      uint32_t texState[32];
      memset(texState, 0, sizeof(texState));
      api.LockNextNewTexture(fileCookie, texState);
      api.UnlockNewTexture(texState, 0x2000 + t);
    }

    /* Test 1: GrannyTransformModel with translation + scaling */
    float modPos[3] = {10.0f, -5.0f, 2.5f};
    float modMat[9] = {
      2.0f, 0.0f, 0.0f,
      0.0f, 2.0f, 0.0f,
      0.0f, 0.0f, 2.0f
    };
    rc = api.TransformModel(fileCookie, modelH[1], modPos, modMat);
    printf("TransformModel(scale=2.0, pos=[10,-5,2.5]): rc=%d\n", rc);

    /* Test 2: Create Sequence and apply Engine's exact orientation matrix */
    uint32_t seqH[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, modelH[1], seqH);
    printf("OpenSequence: rc=%d hasHandle=%d\n", rc, (seqH[1] != 0));

    if (seqH[1] != 0) {
      /* Engine's 3D sequence position */
      float seqPos[3] = {150.0f, 250.0f, 75.0f};
      rc = api.SetSequencePosition(fileCookie, seqH[1], seqPos);
      printf("SetSequencePosition([150,250,75]): rc=%d\n", rc);

      /* Test validation */
      float c = 0.70710678f;
      float s = 0.70710678f;
      float yawMat[9] = {
        c,  s, 0.0f,
       -s,  c, 0.0f,
        0.0f, 0.0f, 1.0f
      };
      rc = api.SetSequenceOrientationM(fileCookie, seqH[1], yawMat);
      printf("SetSequenceOrientationM(Yaw 45 deg): rc=%d\n", rc);

      /* Test 3: Query bone state after transform (flags = 0x1F) */
      uint32_t boneState[64];
      memset(boneState, 0, sizeof(boneState));
      rc = api.GetBoneState(fileCookie, seqH[1], 0, 0x1F, boneState);
      float *bPos = (float*)(boneState + 8);
      float *bMat = (float*)(boneState + 11);
      printf("GetBoneState[0]: rc=%d pos=[%.2f, %.2f, %.2f] mat0=[%.2f, %.2f, %.2f]\n",
             rc, bPos[0], bPos[1], bPos[2], bMat[0], bMat[1], bMat[2]);

      /* Test 4: Lock Sequence for Rendering (Engine flags 0x39) */
      uint32_t lockBuf[8];
      memset(lockBuf, 0, sizeof(lockBuf));
      rc = api.LockSequenceForRendering(fileCookie, seqH[1], 0x39, lockBuf);
      printf("LockSequenceForRendering(0x39): rc=%d\n", rc);

      int renderStatesLeft = 0;
      api.GetRenderingStatesLeft(fileCookie, seqH[1], &renderStatesLeft);
      printf("Rendering states count: %d\n", renderStatesLeft);

      for (int sIdx = 0; sIdx < renderStatesLeft; ++sIdx) {
        uint32_t rawState[64];
        memset(rawState, 0, sizeof(rawState));
        rc = api.LockNextRenderingState(fileCookie, seqH[1], rawState);

        uint32_t unskinned = rawState[7];
        uint32_t bVar4 = rawState[9];
        uint32_t vcount = rawState[14];
        uint32_t tricount = rawState[44];
        float *d3dWorldMatrix = (float*)(uintptr_t)rawState[8];

        printf("  RenderState[%d]: rc=%d unskinned=%u bVar4=%u vcount=%u tris=%u\n",
               sIdx, rc, unskinned, bVar4, vcount, tricount);

        if (d3dWorldMatrix != NULL) {
          printf("    D3D World Matrix Row 0: [%.4f, %.4f, %.4f, %.4f]\n",
                 d3dWorldMatrix[0], d3dWorldMatrix[1], d3dWorldMatrix[2], d3dWorldMatrix[3]);
          printf("    D3D World Matrix Row 1: [%.4f, %.4f, %.4f, %.4f]\n",
                 d3dWorldMatrix[4], d3dWorldMatrix[5], d3dWorldMatrix[6], d3dWorldMatrix[7]);
          printf("    D3D World Matrix Row 2: [%.4f, %.4f, %.4f, %.4f]\n",
                 d3dWorldMatrix[8], d3dWorldMatrix[9], d3dWorldMatrix[10], d3dWorldMatrix[11]);
          printf("    D3D World Matrix Row 3: [%.4f, %.4f, %.4f, %.4f]\n",
                 d3dWorldMatrix[12], d3dWorldMatrix[13], d3dWorldMatrix[14], d3dWorldMatrix[15]);
        }

        float *pos = (float*)(uintptr_t)rawState[16];
        float *nrm = (float*)(uintptr_t)rawState[40];
        uint16_t *tris = (uint16_t*)(uintptr_t)rawState[46];
        if (pos && vcount > 0) {
          printf("    Pos[0]: (%.2f, %.2f, %.2f) Pos[%u]: (%.2f, %.2f, %.2f)\n",
                 pos[0], pos[1], pos[2], vcount - 1, pos[(vcount - 1) * 3], pos[(vcount - 1) * 3 + 1], pos[(vcount - 1) * 3 + 2]);
        }
        if (nrm && vcount > 0) {
          printf("    Nrm[0]: (%.2f, %.2f, %.2f) Nrm[%u]: (%.2f, %.2f, %.2f)\n",
                 nrm[0], nrm[1], nrm[2], vcount - 1, nrm[(vcount - 1) * 3], nrm[(vcount - 1) * 3 + 1], nrm[(vcount - 1) * 3 + 2]);
        }
        if (tris && tricount > 0) {
          printf("    Tri[0]: (%u, %u, %u) Tri[%u]: (%u, %u, %u)\n",
                 tris[0], tris[1], tris[2], tricount - 1, tris[(tricount - 1) * 3], tris[(tricount - 1) * 3 + 1], tris[(tricount - 1) * 3 + 2]);
        }

        api.UnlockRenderingState(rawState);
      }

      api.UnlockRendering(fileCookie, seqH[1]);
      api.CloseSequence(fileCookie, seqH[1]);
    }

    api.CloseModel(fileCookie, modelH[1]);
  }

  api.ResetFilesystem(fileCookie);
  api.Close(fileCookie);
  FreePakFileSystem();
  FreeGrannyApi(&api);

  printf("\n=== Gold Item & Equipment Orientation Test Complete ===\n");
  return 0;
}