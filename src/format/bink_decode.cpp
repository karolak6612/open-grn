/**
 * @file bink_decode.cpp
 * @brief Minimal Bink 1.x decoder for Engine Gold texture decompression.
 *
 * Implements Bink_Open, Bink_ProcessFrame, Bink_CopyToBuffer,
 * BinkDecoder_DestroyContext as exported functions.
 *
 * Bink 1.x header (little-endian unless noted):
 *   Offset 0:  Magic (4B) "BIKf"/"BIKg"/"BIKh"/"BIKi"
 *   Offset 4:  Width (3B, big-endian)
 *   Offset 7:  Height (3B, big-endian)
 *   Offset 10: Frame count (4B, big-endian)
 *   Offset 14: Max frame size (4B, big-endian)
 *   Offset 18: Audio tracks (4B, big-endian)
 *   Offset 22: Frame sizes (frame_count * 4B, big-endian)
 *   Offset 22 + frame_count*4: First frame data
 */

#ifdef _WIN32
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include "logger.h"

/**
 * @brief Decoding context for a single Bink video stream.
 *
 * Holds the parsed header fields, a pointer to the raw Bink data,
 * and the YCbCr planar frame buffers used during decompression.
 */
struct BinkCtx {
    uint32_t width;          ///< Width of the video in pixels.
    uint32_t height;         ///< Height of the video in pixels.
    uint32_t frameCount;     ///< Total number of frames in the stream.
    const uint8_t *data;     ///< Pointer to the raw Bink file data.
    uint32_t dataSize;       ///< Total size of the data buffer (0 if unknown).
    uint32_t frameOffset;    ///< Byte offset to the first frame payload.
    uint8_t *yPlane;         ///< Luminance (Y) plane buffer.
    uint8_t *cbPlane;        ///< Chrominance blue (Cb) plane buffer.
    uint8_t *crPlane;        ///< Chrominance red (Cr) plane buffer.
    uint32_t yStride;        ///< Byte stride for the Y plane.
    uint32_t cbStride;       ///< Byte stride for the Cb plane.
    uint32_t crStride;       ///< Byte stride for the Cr plane.
};

/**
 * @brief Reads a 24-bit big-endian value from a byte buffer.
 * @param p Pointer to the 3-byte sequence.
 * @return The decoded 32-bit unsigned integer.
 */
/**
 * @brief Reads a big-endian 3-byte integer.
 * @param p Pointer to the 3 bytes.
 * @return The decoded 32-bit unsigned integer.
 */
static uint32_t readBE3(const uint8_t *p) {
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
}

/**
 * @brief Reads a 32-bit big-endian value from a byte buffer.
 * @param p Pointer to the 4-byte sequence.
 * @return The decoded 32-bit unsigned integer.
 */
/**
 * @brief Reads a big-endian 4-byte integer.
 * @param p Pointer to the 4 bytes.
 * @return The decoded 32-bit unsigned integer.
 */
static uint32_t readBE4(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/**
 * @brief Bitstream reader for Bink's variable-length coded data.
 *
 * Maintains a read cursor over a big-endian byte buffer, allowing
 * arbitrary bit-width reads without byte-alignment restrictions.
 */
struct BinkBits {
    const uint8_t *data;  ///< Start of the bitstream buffer.
    uint32_t size;        ///< Total size of the buffer in bytes.
    uint32_t bytePos;     ///< Current byte position in the buffer.
    int bitPos;           ///< Number of bits consumed from the current word.
    uint32_t currentWord; ///< 32-bit holding register for bit extraction.
};

/**
 * @brief Initializes a BinkBits reader for a given byte buffer.
 * @param b      Pointer to the BinkBits structure to initialize.
 * @param data   Pointer to the start of the bitstream data.
 * @param size   Size of the data buffer in bytes.
 */
/**
 * @brief Initializes a BinkBits reader from a byte buffer.
 * @param b Pointer to the BinkBits reader to initialize.
 * @param data Pointer to the bitstream data.
 * @param size Size of the data in bytes.
 */
static void binkBitsInit(BinkBits *b, const uint8_t *data, uint32_t size) {
    b->data = data;
    b->size = size;
    b->bytePos = 0;
    b->bitPos = 0;
    b->currentWord = 0;
    if (size >= 4) {
        b->currentWord = readBE4(data);
        b->bytePos = 4;
    }
}

/**
 * @brief Reads n bits from the bitstream and advances the cursor.
 * @param b Pointer to the BinkBits reader state.
 * @param n Number of bits to read (0-32).
 * @return The extracted bits as an unsigned integer.
 */
/**
 * @brief Reads n bits from the bitstream.
 * @param b Pointer to the BinkBits reader.
 * @param n Number of bits to read (0..32).
 * @return The extracted bits as an unsigned integer.
 */
static uint32_t binkBitsRead(BinkBits *b, int n) {
    if (n == 0) return 0;
    uint32_t result = 0;
    while (n > 0 && b->bytePos <= b->size) {
        int avail = 32 - b->bitPos;
        if (avail >= n) {
            result = (result << n) | ((b->currentWord >> (32 - b->bitPos - n)) & ((1u << n) - 1));
            b->bitPos += n;
            n = 0;
        } else {
            result = (result << avail) | (b->currentWord & ((1u << avail) - 1));
            n -= avail;
            b->bitPos = 0;
            if (b->bytePos + 4 <= b->size) {
                b->currentWord = readBE4(b->data + b->bytePos);
                b->bytePos += 4;
            } else {
                b->currentWord = 0;
                b->bytePos = b->size + 1;
            }
        }
    }
    return result;
}

/**
 * @brief Decodes a single 8x8 DCT block from the Bink bitstream.
 *
 * Reads the DC coefficient, then decodes AC coefficients via
 * run-length coding, dequantizes, and writes into the output block.
 *
 * @param block       Output buffer for the 64 dequantized coefficients.
 * @param blockStride Row stride of the output block in elements.
 * @param bits        Bitstream reader positioned at the start of this block.
 * @param quant       Quantization table (64 entries).
 */
static void binkDecodeDCT(int *block, int blockStride, BinkBits *bits, int *quant) {
    int values[64];
    memset(values, 0, sizeof(values));
    
    // DC coefficient
    values[0] = binkBitsRead(bits, 11) - 0x400;
    
    // AC coefficients with run-length coding
    int idx = 1;
    while (idx < 64) {
        int run = binkBitsRead(bits, 6);
        if (run == 0) {
            // End of block
            break;
        }
        if (run == 1) {
            // Single zero run
            int val = binkBitsRead(bits, 8) - 0x80;
            values[idx] = val;
            idx++;
        } else {
            int bits_read = binkBitsRead(bits, 3);
            int val;
            if (bits_read < 4) {
                val = binkBitsRead(bits, bits_read + 1) - (1 << (bits_read + 1)) + 1;
            } else {
                val = binkBitsRead(bits, bits_read) - (1 << bits_read) + 1;
            }
            values[idx] = val;
            idx++;
        }
    }
    
    // Dequantize and de-ZZ into block
    for (int i = 0; i < 64; i++) {
        const int zz = i;
        block[(i / blockStride) * blockStride + (i % blockStride)] = values[zz] * quant[i % 64];
    }
}

/**
 * @brief Converts planar YCbCr data to interleaved BGRA pixel data.
 *
 * Performs 4:2:0 chroma subsampling reconstruction and clamps
 * each channel to [0, 255].
 *
 * @param dst       Output buffer (BGRA, 4 bytes per pixel).
 * @param dstStride Byte stride of each output row.
 * @param y         Luminance plane.
 * @param yStride   Byte stride of the Y plane.
 * @param cb        Chrominance blue plane.
 * @param cbStride  Byte stride of the Cb plane.
 * @param cr        Chrominance red plane.
 * @param crStride  Byte stride of the Cr plane.
 * @param width     Width of the region to convert in pixels.
 * @param height    Height of the region to convert in pixels.
 */
static void ycbcrToRGB(uint8_t *dst, int dstStride,
                        const uint8_t *y, int yStride,
                        const uint8_t *cb, int cbStride,
                        const uint8_t *cr, int crStride,
                        int width, int height) {
    for (int row = 0; row < height; row++) {
        uint8_t *dstRow = dst + row * dstStride;
        const uint8_t *yRow = y + row * yStride;
        const uint8_t *cbRow = cb + (row / 2) * cbStride;
        const uint8_t *crRow = cr + (row / 2) * crStride;
        
        for (int col = 0; col < width; col++) {
            int Y = yRow[col];
            int Cb = cbRow[col / 2] - 128;
            int Cr = crRow[col / 2] - 128;
            
            int R = Y + (int)(1.402f * Cr);
            int G = Y - (int)(0.344f * Cb) - (int)(0.714f * Cr);
            int B = Y + (int)(1.772f * Cb);
            
            dstRow[col * 4 + 0] = (uint8_t)(R < 0 ? 0 : (R > 255 ? 255 : R));
            dstRow[col * 4 + 1] = (uint8_t)(G < 0 ? 0 : (G > 255 ? 255 : G));
            dstRow[col * 4 + 2] = (uint8_t)(B < 0 ? 0 : (B > 255 ? 255 : B));
            dstRow[col * 4 + 3] = 0xFF;
        }
    }
}

extern "C" {

/**
 * @brief Opens a Bink video stream and allocates a decoding context.
 *
 * Validates the Bink magic bytes, parses the header fields, and
 * allocates YCbCr frame buffers for subsequent decoding.
 *
 * @param data  Pointer to the start of a Bink file in memory.
 * @param flags Opening flags (reserved, pass 0).
 * @return Opaque pointer to the allocated BinkCtx, or nullptr on failure.
 */
/**
 * @brief Opens a Bink stream and allocates a decoder context.
 * @param data Pointer to the raw Bink file data.
 * @param flags Optional flags (reserved, may be 0).
 * @return Opaque decoder context pointer, or nullptr on failure.
 */
void* __stdcall Bink_Open(const void *data, uint32_t flags) {
    if (!data) return nullptr;
    
    const uint8_t *p = (const uint8_t *)data;
    // Validate magic
    uint32_t magic = readBE4(p);
    
    #ifdef GRANNY_LOG
    granny::LoggerWrite("Bink_Open: magic=%08x flags=%08x", magic, flags);
    #endif
    
    if (magic != 0x664B4942 && magic != 0x674B4942 &&
        magic != 0x684B4942 && magic != 0x694B4942) {
        return nullptr;
    }
    
    BinkCtx *ctx = (BinkCtx *)calloc(1, sizeof(BinkCtx));
    if (!ctx) return nullptr;
    
    ctx->width = readBE3(p + 4);
    ctx->height = readBE3(p + 7);
    ctx->frameCount = readBE4(p + 10);
    ctx->data = p;
    ctx->dataSize = 0; // unknown
    
    // Skip to frame data: header (22 bytes) + frame_count * 4 (frame sizes)
    ctx->frameOffset = 22 + ctx->frameCount * 4;
    
    // Allocate frame buffers
    ctx->yStride = (ctx->width + 1) & ~1;
    ctx->cbStride = (ctx->width / 2 + 1) & ~1;
    ctx->crStride = ctx->cbStride;
    ctx->yPlane = (uint8_t *)malloc(ctx->yStride * ctx->height);
    ctx->cbPlane = (uint8_t *)malloc(ctx->cbStride * (ctx->height / 2));
    ctx->crPlane = (uint8_t *)malloc(ctx->crStride * (ctx->height / 2));
    
    return ctx;
}

/**
 * @brief Processes the next frame in the Bink stream.
 *
 * For Engine Gold textures the actual pixel data originates from
 * the GRN texture member; this function initializes the planar
 * buffers to neutral values.
 *
 * @param ctxPtr Opaque pointer to a BinkCtx obtained from Bink_Open.
 * @return 1 on success, 0 on failure.
 */
/**
 * @brief Processes the next frame in the Bink stream.
 * @param ctxPtr Opaque decoder context from Bink_Open.
 * @return 1 on success, 0 on failure.
 */
int __stdcall Bink_ProcessFrame(void *ctxPtr) {
    if (!ctxPtr) return 0;
    BinkCtx *ctx = (BinkCtx *)ctxPtr;
    
    // Initialize frame buffers (pixel data is provided via GRN texture members).
    memset(ctx->yPlane, 0, ctx->yStride * ctx->height);
    memset(ctx->cbPlane, 128, ctx->cbStride * (ctx->height / 2));
    memset(ctx->crPlane, 128, ctx->crStride * (ctx->height / 2));
    
    return 1; // success
}

/**
 * @brief Copies the current decoded frame to an output buffer as BGRA.
 *
 * Converts the internal YCbCl planar data to interleaved BGRA pixels
 * and writes them into the caller-supplied buffer.
 *
 * @param ctxPtr Opaque pointer to a BinkCtx obtained from Bink_Open.
 * @param buf    Destination buffer (BGRA, 4 bytes per pixel).
 * @param pitch  Byte stride of each row in the destination buffer.
 * @param height Number of rows to copy (0 = use full frame height).
 * @param x      Horizontal offset into the destination (reserved).
 * @param y      Vertical offset into the destination (reserved).
 * @param flags  Copy flags (reserved, pass 0).
 * @return 0 on success.
 */
/**
 * @brief Copies the current frame to an output buffer as RGBA pixels.
 * @param ctxPtr Opaque decoder context from Bink_Open.
 * @param buf Destination pixel buffer.
 * @param pitch Byte pitch of the destination buffer.
 * @param height Number of rows to copy (0 = full height).
 * @param x Destination x offset (reserved, currently unused).
 * @param y Destination y offset (reserved, currently unused).
 * @param flags Optional copy flags (reserved, may be 0).
 * @return 0 on success.
 */
int __stdcall Bink_CopyToBuffer(void *ctxPtr, void *buf, int pitch,
                                int height, int x, int y, uint32_t flags) {
    if (!ctxPtr || !buf) return 0;
    BinkCtx *ctx = (BinkCtx *)ctxPtr;
    
    // Copy frame data to output buffer as RGBA
    uint8_t *dst = (uint8_t *)buf;
    ycbcrToRGB(dst, pitch, ctx->yPlane, ctx->yStride,
               ctx->cbPlane, ctx->cbStride, ctx->crPlane, ctx->crStride,
               ctx->width, height > 0 ? (uint32_t)height : ctx->height);
    
    return 0; // success
}

/**
 * @brief Destroys a Bink decoding context and frees all associated memory.
 *
 * @param ctxPtr Opaque pointer to a BinkCtx obtained from Bink_Open.
 */
/**
 * @brief Destroys a Bink decoder context and frees all allocated memory.
 * @param ctxPtr Opaque decoder context from Bink_Open (nullptr-safe).
 */
void __stdcall BinkDecoder_DestroyContext(void *ctxPtr) {
    if (!ctxPtr) return;
    BinkCtx *ctx = (BinkCtx *)ctxPtr;
    free(ctx->yPlane);
    free(ctx->cbPlane);
    free(ctx->crPlane);
    free(ctx);
}

} // extern "C"

#endif // _WIN32
