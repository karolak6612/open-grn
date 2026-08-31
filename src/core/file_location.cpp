/**
 * @file file_location.cpp
 * @brief File reader, file-location, and modern chunk-stream implementation.
 */

#include "file_location.h"

#include <cstdlib>
#include <cstring>

#include "grn_signature.inc"
#include "logger.h"

namespace granny {

namespace {

constexpr uint32_t kModernSectionTag = 0xCA5E0100u;
constexpr uint32_t kHeaderMagic0 = 0xCA5E0000u;

/// @brief Open callback type (__stdcall, matches the ABI).
typedef int(__stdcall *OpenCallback)(void *ctx, const char *name,
                                     void **handle_out);
/// @brief Close callback type (__stdcall, matches the ABI).
typedef int(__stdcall *CloseCallback)(void *ctx, void *handle);
/// @brief Seek callback type (__stdcall, matches the ABI).
typedef int(__stdcall *SeekCallback)(void *ctx, void *handle, int32_t distance);
/// @brief Read callback type (__stdcall, matches the ABI).
typedef int(__stdcall *ReadCallback)(void *ctx, void *handle, uint32_t count,
                                     void *buffer);

/**
 * @brief Reads @p count bytes via the reader's read callback.
 * @param reader The reader.
 * @param count Number of bytes to read.
 * @param buffer Destination buffer.
 * @return true on success.
 */
bool ReadInto(FileReader *reader, uint32_t count, void *buffer) {
  ReadCallback read = reinterpret_cast<ReadCallback>(reader->Read);
  const int rc = read(reader->Context, reader->Handle, count, buffer);
  if (rc == 0) {
    reader->Pos += static_cast<int32_t>(count);
    reader->Zero20 = reader->Pos;
  }
  return rc == 0;
}

} // namespace

/**
 * @brief Opens a file by name through the file system's open callback.
 * @param fs File system to use.
 * @param[out] out_reader Receives the new reader on success.
 * @param name File path to open.
 * @return true on success, false when the open callback fails.
 */
bool FileSystemOpenByName(FileSystem *fs, FileReader **out_reader,
                          const char *name) {
#ifdef GRANNY_LOG
  {
    char _safe[kLogPathCap + 1];
    bool _ok = LoggerSafeCopyPath(name, _safe, sizeof(_safe));
    if (_ok) LoggerWrite("FILE_OPEN attempt path=%s", _safe);
    else LoggerWrite("FILE_OPEN bad path=%s", _safe);
  }
#endif
  void *handle = nullptr;
  OpenCallback open = reinterpret_cast<OpenCallback>(fs->Open);
  if (open(fs->Context, name, &handle) != 0) {
#ifdef GRANNY_LOG
    {
      char _safe[kLogPathCap + 1];
      LoggerSafeCopyPath(name, _safe, sizeof(_safe));
      LoggerWrite("FILE_OPEN failed path=%s", _safe);
    }
#endif
    *out_reader = nullptr;
    return false;
  }
#ifdef GRANNY_LOG
  {
    char _safe[kLogPathCap + 1];
    LoggerSafeCopyPath(name, _safe, sizeof(_safe));
    LoggerWrite("FILE_OPEN success path=%s handle=0x%08X", _safe, (unsigned)(uintptr_t)handle);
  }
#endif
  FileReader *reader =
      static_cast<FileReader *>(std::calloc(1, sizeof(FileReader)));
  if (reader == nullptr) {
    CloseCallback close = reinterpret_cast<CloseCallback>(fs->Close);
    close(fs->Context, handle);
    *out_reader = nullptr;
    return false;
  }
  reader->Vtable = nullptr;
  reader->Context = fs->Context;
  reader->Handle = handle;
  reader->Close = fs->Close;
  reader->Seek = fs->Seek;
  reader->Read = fs->Read;
  reader->Pos = 0;
  reader->Size = 0;
  reader->Zero20 = 0;
  reader->Zero24 = 0;
  *out_reader = reader;
  return true;
}

/**
 * @brief Releases a reader (close callback + free).
 * @param reader Reader to release (may be null).
 */
void FileReaderRelease(FileReader *reader) {
  if (reader == nullptr) {
    return;
  }
  CloseCallback close = reinterpret_cast<CloseCallback>(reader->Close);
  close(reader->Context, reader->Handle);
  std::free(reader);
}

/**
 * @brief Reads one byte from the reader.
 * @param reader The reader.
 * @param[out] out_byte Receives the byte.
 * @return true on success, false on EOF/error.
 */
bool FileReaderReadByte(FileReader *reader, uint8_t &out_byte) {
  return ReadInto(reader, 1, &out_byte);
}

/**
 * @brief Reads @p count bytes into @p buffer.
 * @param reader The reader.
 * @param count Number of bytes to read.
 * @param buffer Destination buffer.
 * @return true if all bytes were read.
 */
bool FileReaderRead(FileReader *reader, uint32_t count, void *buffer) {
  return ReadInto(reader, count, buffer);
}

/**
 * @brief Seeks to an absolute offset from the start.
 * @param reader The reader.
 * @param offset Target byte offset.
 * @return true on success.
 */
bool FileReaderSeek(FileReader *reader, int32_t offset) {
  SeekCallback seek = reinterpret_cast<SeekCallback>(reader->Seek);
  const int rc = seek(reader->Context, reader->Handle, offset);
  if (rc == 0) {
    reader->Pos = offset;
    reader->Zero20 = offset;
  }
  return rc == 0;
}

/**
 * @brief Scans for the 64-byte signature, validates the header, and reads the section table.
 * @param loc Location struct to initialize.
 * @param reader Reader positioned at the file start.
 * @return LocationStatus::Ok on success.
 */
LocationStatus FileLocationInit(FileLocation *loc, FileReader *reader) {
  std::memset(loc, 0, sizeof(*loc));
  loc->Reader = reader;

  uint32_t matched = 0;
  uint8_t byte = 0;
  while (matched < sizeof(kGrnFileSignature)) {
    if (!FileReaderReadByte(reader, byte)) {
      return LocationStatus::NotGrnFile;
    }
    if (byte == kGrnFileSignature[matched]) {
      matched += 1;
    } else {
      matched = (byte == kGrnFileSignature[0]) ? 1 : 0;
    }
  }

  if (!FileReaderSeek(reader, 0)) {
    return LocationStatus::NotGrnFile;
  }
  uint8_t signature[sizeof(kGrnFileSignature)];
  if (!FileReaderRead(reader, sizeof(kGrnFileSignature), signature)) {
    return LocationStatus::NotGrnFile;
  }
  if (!FileReaderRead(reader, sizeof(loc->Header), loc->Header)) {
    return LocationStatus::NotGrnFile;
  }

  uint32_t magic0;
  std::memcpy(&magic0, loc->Header, 4);
  if (magic0 != kHeaderMagic0) {
    return LocationStatus::NotGrnFile;
  }

  uint32_t count;
  std::memcpy(&count, loc->Header + 4, 4);
  loc->SectionCount = count;
  if (count == 0) {
    return LocationStatus::SectionFailed;
  }

  SectionEntry *table =
      static_cast<SectionEntry *>(std::calloc(count, sizeof(SectionEntry)));
  if (table == nullptr) {
    return LocationStatus::SectionFailed;
  }
  if (!FileReaderRead(reader, count * sizeof(SectionEntry), table)) {
    std::free(table);
    return LocationStatus::SectionFailed;
  }
  loc->SectionTable = table;
  loc->Valid = 1;
  return LocationStatus::Ok;
}

/**
 * @brief Loads a section by index (seek + read the span to the next section).
 * @param loc Initialized location.
 * @param index Section index to load.
 * @return true on success.
 */
bool FileLocationLoadSection(FileLocation *loc, uint32_t index) {
  SectionEntry *entry = &loc->SectionTable[index];
  if (!FileReaderSeek(loc->Reader, static_cast<int32_t>(entry->Offset))) {
    return false;
  }
  uint32_t span = 0;
  if (index + 1 < loc->SectionCount) {
    span = loc->SectionTable[index + 1].Offset - entry->Offset;
  }
  loc->SectionSize = span;
  loc->SectionData = nullptr;
  if (span != 0) {
    loc->SectionData = static_cast<uint8_t *>(std::malloc(span));
    if (loc->SectionData == nullptr) {
      return false;
    }
  }
  if (!FileReaderRead(loc->Reader, span, loc->SectionData)) {
    std::free(loc->SectionData);
    loc->SectionData = nullptr;
    return false;
  }
  loc->SectionLoaded = 1;
  return true;
}

/**
 * @brief Destroys a file location and frees its section data.
 * @param loc Location to destroy.
 */
void FileLocationDestroy(FileLocation *loc) {
  std::free(loc->SectionTable);
  std::free(loc->SectionData);
  std::memset(loc, 0, sizeof(*loc));
}

// ---------------------------------------------------------------------------
// Modern chunk stream (see file_location.h).
// ---------------------------------------------------------------------------

/**
 * @brief Checks whether the stream index is within bounds.
 * @param stream Chunk stream.
 * @return true if the index is valid.
 */
bool StreamInBounds(const ChunkStream &stream) {
  return stream.index <= (stream.section_size - 0x10) / 0xC;
}

/**
 * @brief Checks whether the stream has more chunks to read.
 * @param stream Chunk stream.
 * @return true if more chunks are available.
 */
bool StreamHasMore(const ChunkStream &stream) {
  return stream.index < stream.total && StreamInBounds(stream);
}

/**
 * @brief Returns the tag of the current chunk.
 * @param stream Chunk stream.
 * @return The chunk tag.
 */
/**
 * @brief Returns the tag of the current chunk.
 * @param stream Chunk stream.
 * @return The chunk tag.
 */
uint32_t StreamTag(const ChunkStream &stream) {
  const uint8_t *chunk = stream.base + 0x10 + stream.index * 0xC;
  uint32_t tag;
  std::memcpy(&tag, chunk, 4);
  return tag;
}

/**
 * @brief Returns a pointer to the current chunk's data.
 * @param stream Chunk stream.
 * @return Pointer to the chunk data.
 */
/**
 * @brief Returns a pointer to the current chunk's data.
 * @param stream Chunk stream.
 * @return Pointer to the chunk data.
 */
const uint8_t *StreamData(const ChunkStream &stream) {
  const uint8_t *chunk = stream.base + 0x10 + stream.index * 0xC;
  uint32_t data_off;
  std::memcpy(&data_off, chunk + 4, 4);
  return stream.base + data_off;
}

/**
 * @brief Advances the stream to the next chunk.
 * @param stream Chunk stream to advance.
 */
/**
 * @brief Advances the stream to the next chunk.
 * @param stream Chunk stream to advance.
 */
void StreamAdvance(ChunkStream &stream) {
  stream.index += 1;
}

/**
 * @brief Builds the file string table from a 0xCA5E0200 chunk.
 * @param ctx Context to populate.
 * @param stream Chunk stream positioned at the string table chunk.
 * @return true on success.
 */
bool ParseStringTableChunk(SectionContext &ctx, const ChunkStream &stream) {
  const uint8_t *data = StreamData(stream);
  uint32_t string_count;
  uint32_t byte_count;
  std::memcpy(&string_count, data, 4);
  std::memcpy(&byte_count, data + 4, 4);

  std::free(ctx.StringData);
  ctx.StringData = nullptr;
  ctx.ByteCount = 0;
  if (byte_count != 0) {
    ctx.StringData = static_cast<char *>(std::malloc(byte_count));
    if (ctx.StringData == nullptr) {
      return false;
    }
    std::memcpy(ctx.StringData, data + 8, byte_count);
    ctx.ByteCount = byte_count;
  }

  std::free(ctx.StringPtrs);
  ctx.StringPtrs = nullptr;
  ctx.StringCount = 0;
  if (string_count != 0) {
    ctx.StringPtrs =
        static_cast<char **>(std::calloc(string_count, sizeof(char *)));
    if (ctx.StringPtrs == nullptr) {
      return false;
    }
    ctx.StringCount = string_count;
  }

  if (ctx.StringCount != 0 && ctx.StringData != nullptr) {
    char *p = ctx.StringData;
    const char *end = ctx.StringData + ctx.ByteCount;
    uint32_t slot = 0;
    ctx.StringPtrs[slot] = ctx.StringData;
    if (slot + 1 < ctx.StringCount) {
      slot += 1;
      while (p != end) {
        if (*p == '\0') {
          ctx.StringPtrs[slot] = p + 1;
          slot += 1;
          if (slot >= ctx.StringCount) {
            break;
          }
        }
        p += 1;
      }
    }
  }
  return true;
}

/**
 * @brief Looks up a string by index from the section context.
 * @param ctx Section context with the string table.
 * @param index String index.
 * @return A retained copy of the string (caller owns), or empty string if out of range.
 */
GrannyString *StreamLookupString(const SectionContext &ctx, uint32_t index) {
  if (index < ctx.StringCount) {
    return StringCreate(ctx.StringPtrs[index]);
  }
  return StringCreate("");
}

/**
 * @brief Frees the section context members.
 * @param ctx Context to destroy.
 */
void SectionContextDestroy(SectionContext &ctx) {
  std::free(ctx.StringPtrs);
  std::free(ctx.StringData);
  std::memset(&ctx, 0, sizeof(ctx));
}

} // namespace granny
