#include "../common/test_common.h"

/* Structure matching Granny New Texture Lock extracted by Engine cGranny_bindTextures */
#pragma pack(push, 4)
typedef struct EngineTextureLock {
  uint32_t TextureId;
  const char *TextureName;
  uint32_t Flags;
  int32_t Width;
  int32_t Height;
  int32_t BytesPerPixel;
  int32_t Pitch;
  void *PixelData;
} EngineTextureLock;
#pragma pack(pop)

/* Verify handle validity. */
int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [fixture.grn]\n", argv[0]);
    return 1;
  }

  const char *fixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMBIE.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Texture Pipeline Oracle Test ===\n");
  printf("Target fixture: %s\n", fixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  /* Step 1: Register D3D texture formats supported by Engine (format 7=ARGB8888, 8=ARGB1555, 9=ARGB4444, 11=RGB565) */
  int formats[] = { 7, 8, 9, 11, 10, 12 };
  for (int i = 0; i < 6; ++i) {
    rc = api.AllowTextureFormat(fileCookie, formats[i]);
    printf("AllowTextureFormat(%d): rc=%d\n", formats[i], rc);
  }

  /* Step 2: Open Model which contains texture references */
  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, fixture, modelHandle);
  printf("OpenModel: rc=%d\n", rc);

  /* Step 3: Query New Textures Left */
  int newTexCount = 0;
  rc = api.GetNewTexturesLeft(fileCookie, &newTexCount);
  printf("GetNewTexturesLeft: rc=%d count=%d\n", rc, newTexCount);

  /* Step 4: Iterate and lock each new texture */
  for (int t = 0; t < newTexCount; ++t) {
    uint32_t rawTextureStruct[32];
    memset(rawTextureStruct, 0, sizeof(rawTextureStruct));
    rc = api.LockNextNewTexture(fileCookie, rawTextureStruct);
    printf("LockNextNewTexture[%d]: rc=%d validId=%d has_pixels=%d\n",
           t, rc, (rawTextureStruct[0] != 0), (rawTextureStruct[7] != 0));
    /* Test case validation */
    printf("  lock[%d]:", t);
    for (int f = 4; f <= 9; ++f) printf(" [%d]=%u", f, rawTextureStruct[f]);
    printf(" [1..3]=%d%d%d [10]=%s\n",
           rawTextureStruct[1] != 0, rawTextureStruct[2] != 0,
           rawTextureStruct[3] != 0, rawTextureStruct[10] ? "P" : "0");

    /* Test validation */
    uint32_t fakeD3DCookie = (uint32_t)(0x1000 + t * 0x10);
    rc = api.UnlockNewTexture(rawTextureStruct, fakeD3DCookie);
    printf("UnlockNewTexture[%d]: rc=%d\n", t, rc);
  }

  /* Step 5: Advance time and check for expired textures */
  rc = api.AdvanceTime(fileCookie, 0.033333);
  printf("AdvanceTime: rc=%d\n", rc);

  int expiredCount = 0;
  rc = api.GetExpiredTexturesLeft(fileCookie, &expiredCount);
  printf("GetExpiredTexturesLeft: rc=%d count=%d\n", rc, expiredCount);

  for (int e = 0; e < expiredCount; ++e) {
    void *expiredCookie = NULL;
    rc = api.GetNextExpiredTextureCookie(fileCookie, &expiredCookie);
    printf("GetNextExpiredTextureCookie[%d]: rc=%d cookie=%p\n", e, rc, expiredCookie);
  }

  if (modelHandle[1] != 0) {
    api.CloseModel(fileCookie, modelHandle[1]);
  }
  api.Close(fileCookie);
  FreeGrannyApi(&api);
  return 0;
}