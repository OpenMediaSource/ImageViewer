#ifndef __IMAGE_PPM_H__
#define __IMAGE_PPM_H__
#include <stdint.h>
#include "imagedefines.h"

// ============================================================================
// PBM / PGM / PPM image I/O (Netpbm format family).
//
// Supported types (all 8-bit output):
//   P1 (ASCII PBM)    P2 (ASCII PGM)    P3 (ASCII PPM)
//   P4 (binary PBM)   P5 (binary PGM)   P6 (binary PPM)
//
// Return values use the project-wide ImageError enum (imagedefines.h).
// ============================================================================

/**
 * @brief PNM format type — determines the magic number and encoding.
 *
 * P1..P3 are ASCII (human-readable), P4..P6 are binary (compact).
 * P1/P4 = PBM (bitmap), P2/P5 = PGM (grayscale), P3/P6 = PPM (RGB).
 */
typedef enum _PPMType
{
    PPMType_FMT_P1 = 0,  ///< ASCII PBM (0/1 values per pixel)
    PPMType_FMT_P2,      ///< ASCII PGM (grayscale text)
    PPMType_FMT_P3,      ///< ASCII PPM (RGB text)
    PPMType_FMT_P4,      ///< Binary PBM (1 bit per pixel, packed)
    PPMType_FMT_P5,      ///< Binary PGM (8-bit grayscale)
    PPMType_FMT_P6       ///< Binary PPM (8-bit RGB interleaved)
} PPMType;

/**
 * @brief Read a PNM (PBM/PGM/PPM) file and decode to raw 8-bit pixels.
 * @param filename  Path to the PNM file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Number of channels: 1 for PBM/PGM, 3 for PPM.
 * @param type      [out] Detected PPMType (P1..P6).
 * @param image     [out] Pointer to decoded pixel buffer (malloc'd).
 *                        Lifetime shared via the owner parameter.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int PpmRead(const char* filename, int& width, int& height,
            int& channels, int& type, unsigned char*& image);

/**
 * @brief Write raw 8-bit pixel data to a PNM file.
 * @param filename  Output file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  Number of channels (1 for PBM/PGM, 3 for PPM).
 * @param type      PPMType specifying the output format (P1..P6).
 * @param image     Row-major interleaved pixel data.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int PpmWrite(const char* filename, int width, int height,
             int channels, int type, unsigned char* image);
#endif
