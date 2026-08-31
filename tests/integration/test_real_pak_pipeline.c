#include "../common/test_common.h"

#include "../common/pak_reader.inc"

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [pak_dir]\n", argv[0]);
    return 1;
  }

  const char *pakDir = (argc >= 3) ? argv[2] : "E:/Games/Engine Gold/PAK";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Real PAK Filesystem & Character Pipeline Oracle Test ===\n");
  printf("PAK Directory: %s\n", pakDir);

  InitPakFileSystem(pakDir);
  printf("Loaded PAK entries: %d\n", g_PakFs.EntryCount);

  uint32_t fileCookie = 0;

  /* OpenGrannySession already passes Engine's exact version strings, so the
     old retry-with-the-real-strings fallback here is dead code. */
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d validCookie=%d\n", rc, (fileCookie != 0));

  /* Step 1: Register Real Engine PAK Filesystem Callbacks */
  rc = api.SetFilesystem(fileCookie, (void*)EnginePakOpen, (void*)EnginePakClose, (void*)EnginePakSeek, (void*)EnginePakRead);
  printf("SetFilesystem: rc=%d\n", rc);

  /* Step 2: Register Engine Direct3D Texture Formats */
  for (int fmt = 7; fmt <= 12; ++fmt) {
    api.AllowTextureFormat(fileCookie, fmt);
  }

  /* Step 3: Load Real Models directly via PAK filesystem */
  const char *testModels[] = {
    "SERAPHIM.GRN",
    "SERAARMOR01.GRN",
    "SERABOOTS01.GRN",
    "SERAGLOVES01.GRN",
    "SERAHAIR01.GRN",
    "SERAHELMET01.GRN",
    "ZOMBIE.GRN"
  };
  int numModels = sizeof(testModels) / sizeof(testModels[0]);

  for (int m = 0; m < numModels; ++m) {
    uint32_t modelH[2] = {0, 0};
    rc = api.OpenModel(fileCookie, testModels[m], modelH);
    printf("OpenModel('%s'): rc=%d hasHandle=%d\n", testModels[m], rc, (modelH[1] != 0));

    if (rc == 0 && modelH[1] != 0) {
      /* Query texture count and verify texture metadata */
      int texCount = 0;
      api.GetNewTexturesLeft(fileCookie, &texCount);
      printf("  Textures pending: %d\n", texCount);

      for (int t = 0; t < texCount; ++t) {
        uint32_t texState[32];
        memset(texState, 0, sizeof(texState));
        int rcTex = api.LockNextNewTexture(fileCookie, texState);
        const char *texName = (const char*)(uintptr_t)texState[1];
        printf("    Tex[%u]: rc=%d name='%s' fmt=%u dims=(%ux%u) has_pixels=%d\n",
               t, rcTex, texName ? texName : "(null)", texState[4], texState[5], texState[6], (texState[10] != 0));
        api.UnlockNewTexture(texState, 0x1000 + t);
      }

      /* Test sequence playback and Direct3D rendering pass */
      uint32_t seqH[2] = {0, 0};
      rc = api.OpenSequence(fileCookie, modelH[1], seqH);
      printf("  OpenSequence: rc=%d hasHandle=%d\n", rc, (seqH[1] != 0));

      if (seqH[1] != 0) {
        /* Set position and yaw matrix */
        float pos[3] = {100.0f, 200.0f, 50.0f};
        api.SetSequencePosition(fileCookie, seqH[1], pos);

        float matrix[9] = {1,0,0, 0,1,0, 0,0,1};
        api.SetSequenceOrientationM(fileCookie, seqH[1], matrix);

        /* Lock sequence for rendering with Engine flags (0x39) */
        uint32_t lockBuf[8];
        memset(lockBuf, 0, sizeof(lockBuf));
        rc = api.LockSequenceForRendering(fileCookie, seqH[1], 0x39, lockBuf);
        printf("  LockSequenceForRendering(0x39): rc=%d\n", rc);

        int renderStatesLeft = 0;
        api.GetRenderingStatesLeft(fileCookie, seqH[1], &renderStatesLeft);
        printf("  Rendering states count: %d\n", renderStatesLeft);

        for (int s = 0; s < renderStatesLeft; ++s) {
          uint32_t rawState[64];
          memset(rawState, 0, sizeof(rawState));
          rc = api.LockNextRenderingState(fileCookie, seqH[1], rawState);
          printf("    RenderState[%d]: rc=%d hasMatCookie=%d unskinned=%u bVar4=%u vcount=%d tris=%d\n",
                 s, rc, (rawState[6] != 0), rawState[7], rawState[9], rawState[14], rawState[44]);
          api.UnlockRenderingState(rawState);
        }

        api.UnlockRendering(fileCookie, seqH[1]);
        api.CloseSequence(fileCookie, seqH[1]);
      }

      api.CloseModel(fileCookie, modelH[1]);
    }
  }

  /* Reset filesystem and close session */
  api.ResetFilesystem(fileCookie);
  api.Close(fileCookie);
  FreePakFileSystem();
  FreeGrannyApi(&api);

  printf("=== Real PAK Test Complete ===\n");
  return 0;
}