#include "../common/test_common.h"

/* Custom PAK simulation callbacks matching Engine's cGrannyModelManager_grnUsePak */
typedef struct MockPakFile {
  FILE *fp;
  long offset;
  long size;
} MockPakFile;

static int __stdcall MockPakOpen(const char *name, void **outFileHandle) {
  printf("PAK_Open: %s\n", name ? name : "(null)");
  if (!name || !outFileHandle) return 1; /* failure */
  FILE *fp = fopen(name, "rb");
  if (!fp) {
    *outFileHandle = NULL;
    return 1;
  }
  MockPakFile *pak = (MockPakFile*)malloc(sizeof(MockPakFile));
  pak->fp = fp;
  pak->offset = 0;
  fseek(fp, 0, SEEK_END);
  pak->size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  *outFileHandle = pak;
  return 0; /* success */
}

static int __stdcall MockPakClose(void *fileHandle) {
  printf("PAK_Close\n");
  if (!fileHandle) return 1;
  MockPakFile *pak = (MockPakFile*)fileHandle;
  if (pak->fp) fclose(pak->fp);
  free(pak);
  return 0;
}

static int __stdcall MockPakRead(void *fileHandle, void *buffer, int bytesToRead, int *bytesRead) {
  if (!fileHandle || !buffer || !bytesRead) return 1;
  MockPakFile *pak = (MockPakFile*)fileHandle;
  size_t readCount = fread(buffer, 1, (size_t)bytesToRead, pak->fp);
  *bytesRead = (int)readCount;
  return (readCount == (size_t)bytesToRead) ? 0 : 1;
}

static int __stdcall MockPakSeek(void *fileHandle, int offset, int origin) {
  if (!fileHandle) return 1;
  MockPakFile *pak = (MockPakFile*)fileHandle;
  int seekOrigin = (origin == 0) ? SEEK_SET : ((origin == 1) ? SEEK_CUR : SEEK_END);
  return (fseek(pak->fp, (long)offset, seekOrigin) == 0) ? 0 : 1;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path>\n", argv[0]);
    return 1;
  }

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Filesystem & Error Handling Oracle Test ===\n");

  /* Test 1: Error Code Explanation */
  for (int err = 0; err <= 19; ++err) {
    const char *msg = NULL;
    int rcErr = api.ExplainErrorCode(err, &msg);
    printf("ExplainErrorCode(%d): rc=%d msg='%s'\n", err, rcErr, msg ? msg : "(null)");
  }

  /* Test 2: Session Lifecycle */
  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d cookie_set=%d\n", rc, fileCookie != 0);

  /* Test 3: Set Filesystem Callbacks */
  rc = api.SetFilesystem(fileCookie, (void*)MockPakOpen, (void*)MockPakClose, (void*)MockPakRead, (void*)MockPakSeek);
  printf("SetFilesystem: rc=%d\n", rc);

  /* Test 4: Reset Filesystem back to default */
  rc = api.ResetFilesystem(fileCookie);
  printf("ResetFilesystem: rc=%d\n", rc);

  /* Test 5: Close Session */
  rc = api.Close(fileCookie);
  printf("Close session: rc=%d\n", rc);

  FreeGrannyApi(&api);
  return 0;
}