#include "../common/test_common.h"

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [fixture.grn]\n", argv[0]);
    return 1;
  }

  const char *fixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMBIE.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Model Loading & Transform Oracle Test ===\n");
  printf("Target fixture: %s\n", fixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  /* Test 1: Open Model */
  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, fixture, modelHandle);
  printf("OpenModel: rc=%d handle_valid=%d\n", rc, (modelHandle[0] != 0 && modelHandle[1] != 0));

  if (rc == 0 && modelHandle[1] != 0) {
    /* Test 2: Query Bone Count */
    /* Verify bone count on active sequence. */
  uint32_t mlSeq[2] = {0, 0};
  rc = api.OpenSequence(fileCookie, modelHandle[1], mlSeq);
  printf("OpenSequence: rc=%d valid=%d\n", rc, mlSeq[1] != 0);
  uint32_t boneCount = 0;
  rc = api.GetBoneCount(fileCookie, mlSeq[1], &boneCount);
  printf("GetBoneCount: rc=%d count=%u\n", rc, boneCount);

    /* Test 3: Model Transform with Engine coordinate scale */
    float scale[3] = { 1.0f, 1.0f, 1.0f };
    float matrix[9] = {
      1.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 1.0f
    };
    rc = api.TransformModel(fileCookie, modelHandle[1], scale, matrix);
    printf("TransformModel (Identity): rc=%d\n", rc);

    /* Test 4: Model Transform with Engine scaling */
    scale[0] = 0.5f; scale[1] = 0.5f; scale[2] = 0.5f;
    rc = api.TransformModel(fileCookie, modelHandle[1], scale, matrix);
    printf("TransformModel (Scale 0.5): rc=%d\n", rc);

    /* Test 5: Close Model */
    if (mlSeq[1]) api.CloseSequence(fileCookie, mlSeq[1]);
    rc = api.CloseModel(fileCookie, modelHandle[1]);
    printf("CloseModel: rc=%d\n", rc);
  }

  rc = api.Close(fileCookie);
  printf("Close session: rc=%d\n", rc);

  FreeGrannyApi(&api);
  return 0;
}