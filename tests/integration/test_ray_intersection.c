#include "../common/test_common.h"

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path> [fixture.grn]\n", argv[0]);
    return 1;
  }

  const char *fixture = (argc >= 3) ? argv[2] : "GRN_assets/ZOMBIE.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Ray Intersection & Picking Oracle Test ===\n");
  printf("Target fixture: %s\n", fixture);

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  uint32_t modelHandle[2] = {0, 0};
  rc = api.OpenModel(fileCookie, fixture, modelHandle);
  printf("OpenModel: rc=%d\n", rc);

  if (rc == 0 && modelHandle[1] != 0) {
    uint32_t seqHandle[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, modelHandle[1], seqHandle);
    printf("OpenSequence: rc=%d\n", rc);

    if (seqHandle[1] != 0) {
      /* Step 1: Define Ray Origin and Direction (Shooting through center of model) */
      float rayOrigin[3] = { 0.0f, 0.0f, 100.0f };
      float rayDir[3] = { 0.0f, 0.0f, -1.0f };
      uint32_t rayLockBuffer[8];
      memset(rayLockBuffer, 0, sizeof(rayLockBuffer));

      /* Step 2: Lock Sequence for Ray Intersection */
      rc = api.LockSequenceForRayIntersection(fileCookie, seqHandle[1], rayOrigin, rayDir, rayLockBuffer);
      printf("LockSequenceForRayIntersection: rc=%d\n", rc);

      /* Test case validation */
      uint32_t hitCount = 0;
      rc = api.GetIntersectionsLeft(rayLockBuffer[0], rayLockBuffer[1], &hitCount);
      printf("GetIntersectionsLeft: rc=%d count=%u\n", rc, hitCount);

      /* Step 4: Extract Intersections. The out record is a struct, not three
         separate out params; dump it as raw dwords so any layout change shows. */
      for (uint32_t h = 0; h < hitCount && h < 8; ++h) {
        uint32_t hit[16];
        memset(hit, 0, sizeof(hit));
        rc = api.GetNextIntersection(rayLockBuffer[0], rayLockBuffer[1], hit);
        printf("GetNextIntersection[%u]: rc=%d", h, rc);
        /* Test case validation */
        for (int w = 0; w < 6; ++w) printf(" [%d]=%.4f", w, ((const float *)hit)[w]);
        /* [7] and [9] are pointers into the session's stored ray, so their
           VALUES differ between the two DLLs - compare presence only. */
        printf(" [6]=%u [7]=%s [8]=%u [9]=%s",
               hit[6], hit[7] ? "P" : "0", hit[8], hit[9] ? "P" : "0");
        printf("\n");
      }

      /* Step 5: Unlock Ray Intersection */
      rc = api.UnlockIntersection(rayLockBuffer[0], rayLockBuffer[1]);
      printf("UnlockIntersection: rc=%d\n", rc);

      api.CloseSequence(fileCookie, seqHandle[1]);
    }

    api.CloseModel(fileCookie, modelHandle[1]);
  }

  api.Close(fileCookie);
  FreeGrannyApi(&api);
  return 0;
}