/**
 * @file file_location.h
 * @brief File reader, file-location, and modern chunk-stream machinery for .grn loading.
 *
 * Provides the reader abstraction, section table parsing, and chunk iteration
 * used by the model and animation loaders.
 */

#ifndef GRANNY_RUNTIME_FILE_LOCATION_H
#define GRANNY_RUNTIME_FILE_LOCATION_H

#include <cstdint>

#include <granny/grn_format.h>

#include "file_system.h"
#include "granny_string.h"

namespace granny {

/**
 * @brief The 0x28-byte file reader created by FileSystem open-by-name.
 *
 * Wraps platform file handles and provides position-tracked read/seek.
 */
struct FileReader {
  void *Vtable;   ///< +0x00 (not used internally)
  void *Context;  ///< +0x04 opaque context for callbacks
  void *Handle;   ///< +0x08 platform file handle
  void *Close;    ///< +0x0C close callback
  void *Seek;     ///< +0x10 seek callback
  void *Read;     ///< +0x14 read callback
  int32_t Pos;    ///< +0x18 current position
  int32_t Size;   ///< +0x1C file size
  int32_t Zero20; ///< +0x20
  int32_t Zero24; ///< +0x24
};

static_assert(sizeof(FileReader) == 0x28, "file reader is 0x28 bytes");

/**
 * @brief Section table entry (0x14 bytes).
 */
struct SectionEntry {
  uint32_t Tag;    ///< +0x00 section tag (0xCA5E0100 for modern stream header)
  uint32_t Field4; ///< +0x04 (observed, meaning not pinned)
  uint32_t Offset; ///< +0x08 file offset used by the seek callback
  uint32_t FieldC; ///< +0x0C
  uint32_t Field10;///< +0x10
};

static_assert(sizeof(SectionEntry) == 0x14, "section entry is 0x14 bytes");
static_assert(sizeof(SectionEntry) == sizeof(GrnSectionEntry),
              "SectionEntry must match GrnSectionEntry");
static_assert(sizeof(GrnChunkEntry) == 0x0C, "GrnChunkEntry 0xC");
static_assert(GRN_CHUNK_ENTRY_SIZE == 0x0C, "GRN_CHUNK_ENTRY_SIZE");
static_assert(GRN_CHUNK_TABLE_OFFSET == 0x10, "GRN_CHUNK_TABLE_OFFSET");

/**
 * @brief File-location struct built by FileLocationInit (0x38 bytes).
 *
 * Manages signature validation, header reading, and section table loading.
 */
struct FileLocation {
  uint8_t Valid;         ///< +0x00 signature+header validated
  uint8_t SectionRead;   ///< +0x01
  uint8_t SectionLoaded; ///< +0x02
  uint8_t Pad03;
  FileReader *Reader;    ///< +0x04 associated reader
  uint8_t Header[0x20];  ///< +0x08 raw header (magic0, section count, ...)
  uint32_t SectionCount; ///< +0x28 number of sections
  SectionEntry *SectionTable; ///< +0x2C section table array
  uint32_t SectionSize;  ///< +0x30 loaded section byte count
  uint8_t *SectionData;  ///< +0x34 loaded section data
};

static_assert(sizeof(FileLocation) == 0x38, "file location is 0x38 bytes");
static_assert(sizeof(GrnHeader) == 0x20, "GrnHeader is 32 bytes");
static_assert(GRN_SIGNATURE_SIZE == 64u, "signature is 64 bytes");

/**
 * @brief Opens a file by name through the file system's open callback.
 * @param fs File system to use.
 * @param[out] out_reader Receives the new reader on success.
 * @param name File path to open.
 * @return true on success, false when the open callback fails.
 */
bool FileSystemOpenByName(FileSystem *fs, FileReader **out_reader,
                          const char *name);

/**
 * @brief Releases a reader (close callback + free).
 * @param reader Reader to release (may be null).
 */
void FileReaderRelease(FileReader *reader);

/**
 * @brief Reads one byte from the reader.
 * @param reader The reader.
 * @param[out] out_byte Receives the byte.
 * @return true on success, false on EOF/error.
 */
bool FileReaderReadByte(FileReader *reader, uint8_t &out_byte);

/**
 * @brief Reads `count` bytes into `buffer`.
 * @param reader The reader.
 * @param count Number of bytes to read.
 * @param buffer Destination buffer.
 * @return true if all bytes were read.
 */
bool FileReaderRead(FileReader *reader, uint32_t count, void *buffer);

/**
 * @brief Seeks to an absolute offset from the start.
 * @param reader The reader.
 * @param offset Target byte offset.
 * @return true on success.
 */
bool FileReaderSeek(FileReader *reader, int32_t offset);

/**
 * @brief Result of FileLocationInit.
 */
enum class LocationStatus {
  Ok,            ///< signature found, header validated, section table read
  NotGrnFile,    ///< signature/header/magic mismatch -> result 1
  SectionFailed, ///< section count < 2 or table/load failure -> result 0xE
};

/**
 * @brief Scans for the 64-byte signature, validates the header, and reads the section table.
 * @param loc Location struct to initialize.
 * @param reader Reader positioned at the file start.
 * @return LocationStatus::Ok on success.
 */
LocationStatus FileLocationInit(FileLocation *loc, FileReader *reader);

/**
 * @brief Loads a section by index (seek + read the span to the next section).
 * @param loc Initialized location.
 * @param index Section index to load.
 * @return true on success.
 */
bool FileLocationLoadSection(FileLocation *loc, uint32_t index);

/**
 * @brief Destroys a file location and frees its section data.
 * @param loc Location to destroy.
 */
void FileLocationDestroy(FileLocation *loc);

/**
 * @brief Modern chunk-stream iterator.
 *
 * Iterates 0xC-byte chunk table entries: {tag@0, data_off@4, size@8}.
 * Data = base + data_off; iteration advances by index += 1.
 */
struct ChunkStream {
  const uint8_t *base; ///< section data
  uint32_t section_size; ///< total section byte count
  uint32_t index;      ///< current chunk index
  uint32_t total;      ///< total chunk count
};

/**
 * @brief Checks whether the stream index is within bounds.
 * @param stream Chunk stream.
 * @return true if the index is valid.
 */
bool StreamInBounds(const ChunkStream &stream);

/**
 * @brief Checks whether the stream has more chunks to read.
 * @param stream Chunk stream.
 * @return true if more chunks are available.
 */
bool StreamHasMore(const ChunkStream &stream);

/**
 * @brief Returns the tag of the current chunk.
 * @param stream Chunk stream.
 * @return The chunk tag.
 */
uint32_t StreamTag(const ChunkStream &stream);

/**
 * @brief Returns a pointer to the current chunk's data.
 * @param stream Chunk stream.
 * @return Pointer to the chunk data.
 */
const uint8_t *StreamData(const ChunkStream &stream);

/**
 * @brief Advances the stream to the next chunk.
 * @param stream Chunk stream to advance.
 */
void StreamAdvance(ChunkStream &stream);

/**
 * @brief Section context holding the file string table.
 *
 * Built from a 0xCA5E0200 chunk: {string_count@0, byte_count@4, strings...}.
 */
struct SectionContext {
  uint32_t StringCount; ///< number of strings
  char **StringPtrs;    ///< pointer table into StringData
  uint32_t ByteCount;   ///< total byte count of string data
  char *StringData;     ///< NUL-terminated string blob
};

/**
 * @brief Builds the file string table from a 0xCA5E0200 chunk.
 * @param ctx Context to populate.
 * @param stream Chunk stream positioned at the string table chunk.
 * @return true on success.
 */
bool ParseStringTableChunk(SectionContext &ctx, const ChunkStream &stream);

/**
 * @brief Looks up a string by index from the section context.
 * @param ctx Section context with the string table.
 * @param index String index.
 * @return A retained copy of the string (caller owns), or empty string if out of range.
 */
GrannyString *StreamLookupString(const SectionContext &ctx, uint32_t index);

/**
 * @brief Frees the section context members.
 * @param ctx Context to destroy.
 */
void SectionContextDestroy(SectionContext &ctx);

} // namespace granny

#endif /* GRANNY_RUNTIME_FILE_LOCATION_H */
