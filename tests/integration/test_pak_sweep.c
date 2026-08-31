/* Archive asset loading validation sweep. */
#include "../common/test_common.h"
#include "../common/pak_reader.inc"

static void DrainTextures(GrannyApi *api, uint32_t fc) {
  int n = 0;
  api->GetNewTexturesLeft(fc, &n);
  for (int t = 0; t < n; ++t) {
    uint32_t ts[32];
    memset(ts, 0, sizeof(ts));
    api->LockNextNewTexture(fc, ts);
    api->UnlockNewTexture(ts, 0x2000 + t);
  }
}

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s <granny.dll> <pakDir> [startIndex] [mode]\n", argv[0]);
    return 2;
  }
  const long startIndex = (argc >= 4) ? strtol(argv[3], NULL, 10) : 0;
  const int mode = (argc >= 5) ? (int)strtol(argv[4], NULL, 10) : 0;

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 2;

  InitPakFileSystem(argv[2]);
  printf("PAK entries: %d\n", g_PakFs.EntryCount);
  if (g_PakFs.EntryCount <= 0) { printf("no PAK entries\n"); return 2; }

  uint32_t fc = 0;
  int rc = OpenGrannySession(&api, &fc);
  if (rc != 0) { printf("OpenVersion rc=%d\n", rc); return 2; }
  for (int f = 7; f <= 12; ++f) api.AllowTextureFormat(fc, f);
  rc = api.SetFilesystem(fc, (void*)EnginePakOpen, (void*)EnginePakClose,
                         (void*)EnginePakSeek, (void*)EnginePakRead);
  printf("SetFilesystem rc=%d\n", rc);

  static const float kPos[3] = {42000.0f, 186800.0f, 25.0f};
  static const float kRot[9] = {1,0,0, 0,1,0, 0,0,1};

  for (long i = startIndex; i < g_PakFs.EntryCount; ++i) {
    const char *name = g_PakFs.Entries[i].Name;
    printf("IDX %ld %s\n", i, name);

    uint32_t mh[2] = {0, 0};
    rc = api.OpenModel(fc, name, mh);
    DrainTextures(&api, fc);
    if (rc != 0 || mh[1] == 0) { printf("  open rc=%d\n", rc); continue; }

    uint32_t sh[2] = {0, 0};
    if (api.OpenSequence(fc, mh[1], sh) == 0 && sh[1] != 0) {
      api.SetSequencePosition(fc, sh[1], kPos);
      api.SetSequenceOrientationM(fc, sh[1], kRot);

      uint32_t ah[2] = {0, 0};
      uint32_t ctrl[4] = {0, 0, 0, 0};
      if (mode == 2 && api.OpenAnimation(fc, name, ah) == 0 && ah[1] != 0) {
        api.AddControlledAnimation(fc, sh[1], fc, ah[1], ctrl);
      }
      api.AdvanceTime(fc, 0.033333);

      uint32_t lock[8];
      memset(lock, 0, sizeof(lock));
      if (api.LockSequenceForRendering(fc, sh[1], 0x39, lock) == 0) {
        int states = 0;
        api.GetRenderingStatesLeft(fc, sh[1], &states);
        uint32_t vok = 0, iok = 0;
        for (int s = 0; s < states; ++s) {
          uint32_t st[64];
          memset(st, 0, sizeof(st));
          if (api.LockNextRenderingState(fc, sh[1], st) != 0) break;
          uint32_t vcount = st[0x0E];
          uint32_t tris = st[0x2C];
          const float *pos = (const float *)(uintptr_t)st[0x10];
          const uint16_t *idxs = (const uint16_t *)(uintptr_t)st[0x2E];
          if (pos && vcount) for (uint32_t v = 0; v < vcount * 3; ++v) vok += (pos[v] == pos[v]);
          if (idxs && tris) for (uint32_t t = 0; t < tris * 3; ++t) iok += (idxs[t] < vcount);
          api.UnlockRenderingState(st);
        }
        api.UnlockRendering(fc, sh[1]);
        printf("  states=%d vok=%u iok=%u\n", states, vok, iok);
      } else {
        printf("  lock failed\n");
      }
      if (ctrl[2]) api.RemoveControlledAnimation(fc, sh[1], ctrl[2]);
      if (ah[1]) api.CloseAnimation(fc, ah[1]);
      api.CloseSequence(fc, sh[1]);
    }
    api.CloseModel(fc, mh[1]);
  }

  api.ResetFilesystem(fc);
  api.Close(fc);
  FreeGrannyApi(&api);
  printf("SWEEP COMPLETE\n");
  return 0;
}