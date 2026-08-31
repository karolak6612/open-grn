/* PAK archive reader and filesystem callback bindings. */
typedef struct PakFileEntry {

  char Name[256];
  uint32_t Offset;
  uint32_t Size;
  uint32_t ShardIndex;
} PakFileEntry;

typedef struct PakFileSystem {
  FILE *Shards[16];
  int ShardCount;
  PakFileEntry *Entries;
  int EntryCount;
  int EntryCapacity;
} PakFileSystem;

typedef struct PakOpenFile {
  PakFileSystem *Fs;
  int ShardIndex;
  uint32_t BaseOffset;
  uint32_t CurrentOffset;
  uint32_t FileSize;
} PakOpenFile;

static PakFileSystem g_PakFs;

static void InitPakFileSystem(const char *pakDir) {
  memset(&g_PakFs, 0, sizeof(g_PakFs));
  char path[512];

  /* Open main models.pak */
  snprintf(path, sizeof(path), "%s/models.pak", pakDir);
  FILE *f0 = fopen(path, "rb");
  if (!f0) {
    /* Fallback to lowercase or current dir */
    snprintf(path, sizeof(path), "%s/MODELS.PAK", pakDir);
    f0 = fopen(path, "rb");
  }
  if (f0) {
    g_PakFs.Shards[0] = f0;
    g_PakFs.ShardCount = 1;
  }

  /* Open shards models01.pak .. models15.pak if present */
  for (int s = 1; s < 16; ++s) {
    snprintf(path, sizeof(path), "%s/models%02d.pak", pakDir, s);
    FILE *fs = fopen(path, "rb");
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

/* Engine PAK Granny File System Callbacks */
static int __stdcall EnginePakOpen(void *context, const char *name, void **outFileHandle) {
  (void)context;
  if (!name || !outFileHandle) return 13;

  /* Check in loaded PAK entries */
  for (int i = 0; i < g_PakFs.EntryCount; ++i) {
    if (_stricmp(name, g_PakFs.Entries[i].Name) == 0) {
      int shard = g_PakFs.Entries[i].ShardIndex;
      if (g_PakFs.Shards[shard]) {
        PakOpenFile *handle = (PakOpenFile*)malloc(sizeof(PakOpenFile));
        handle->Fs = &g_PakFs;
        handle->ShardIndex = shard;
        handle->BaseOffset = g_PakFs.Entries[i].Offset;
        handle->CurrentOffset = 0;
        handle->FileSize = g_PakFs.Entries[i].Size;
        *outFileHandle = handle;
        printf("    [PAK Open] '%s' -> shard=%d off=%u sz=%u\n", name, shard, handle->BaseOffset, handle->FileSize);
        return 0; /* success */
      }
    }
  }

  /* Strip path components or check basename */
  const char *baseName = strrchr(name, '/');
  if (!baseName) baseName = strrchr(name, '\\');
  baseName = baseName ? baseName + 1 : name;

  for (int i = 0; i < g_PakFs.EntryCount; ++i) {
    if (_stricmp(baseName, g_PakFs.Entries[i].Name) == 0) {
      int shard = g_PakFs.Entries[i].ShardIndex;
      if (g_PakFs.Shards[shard]) {
        PakOpenFile *handle = (PakOpenFile*)malloc(sizeof(PakOpenFile));
        handle->Fs = &g_PakFs;
        handle->ShardIndex = shard;
        handle->BaseOffset = g_PakFs.Entries[i].Offset;
        handle->CurrentOffset = 0;
        handle->FileSize = g_PakFs.Entries[i].Size;
        *outFileHandle = handle;
        printf("    [PAK Open Basename] '%s' -> shard=%d off=%u sz=%u\n", baseName, shard, handle->BaseOffset, handle->FileSize);
        return 0; /* success */
      }
    }
  }

  printf("    [PAK Open FAILED] '%s'\n", name);
  *outFileHandle = NULL;
  return 13; /* not found: GrannyUnableToOpenFile */
}

static int __stdcall EnginePakClose(void *context, void *fileHandle) {
  (void)context;
  if (!fileHandle) return 0;
  PakOpenFile *handle = (PakOpenFile*)fileHandle;
  free(handle);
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
    /* Test case validation */
    return 13;
  }

  FILE *fp = g_PakFs.Shards[handle->ShardIndex];
  if (!fp) return 13;
  long seekPos = (long)(handle->BaseOffset + handle->CurrentOffset);
  fseek(fp, seekPos, SEEK_SET);
  size_t n = fread(buffer, 1, (size_t)bytesToRead, fp);
  handle->CurrentOffset += (uint32_t)n;
  return (n == (size_t)bytesToRead) ? 0 : 13;
}
