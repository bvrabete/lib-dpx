/*
 * dpx.h - Public C99 API for libdpx (SMPTE ST 268-1 / DPX V2.0 image format)
 * Copyright (c) 2026 Brad Vrabete (MIT License)
 *
 * SMPTE DPX codec features (RLE, 32/64-bit float, 1-bit, YCbCr 100-103,
 * multi-element, and user-defined data) informed by Patrick A. Palmer's
 * open-source DPX library (BSD-3-Clause, Copyright (c) 2009 Patrick A. Palmer).
 */

#ifndef DPX_H
#define DPX_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LIBDPX_VERSION_MAJOR 1
#define LIBDPX_VERSION_MINOR 1
#define LIBDPX_VERSION_PATCH 0
#define LIBDPX_VERSION_STRING "1.1.0"

#define DPX_MAGIC_BE 0x53445058u /* "SDPX" */
#define DPX_MAGIC_LE 0x58504453u /* "XPDS" */

#define DPX_FILE_HEADER_SIZE   768u
#define DPX_IMAGE_INFO_SIZE    640u
#define DPX_SOURCE_INFO_SIZE   256u
#define DPX_FILM_INFO_SIZE     256u
#define DPX_TV_INFO_SIZE       128u
#define DPX_GENERIC_HEADER_SIZE (DPX_FILE_HEADER_SIZE + DPX_IMAGE_INFO_SIZE + DPX_SOURCE_INFO_SIZE) /* 1664 */
#define DPX_INDUSTRY_HEADER_SIZE (DPX_FILM_INFO_SIZE + DPX_TV_INFO_SIZE) /* 384 */
#define DPX_MIN_HEADER_SIZE    (DPX_GENERIC_HEADER_SIZE + DPX_INDUSTRY_HEADER_SIZE) /* 2048 */

#define DPX_MAX_ELEMENTS 8

#define DPX_UNDEF_U8   0xFFu
#define DPX_UNDEF_U16  0xFFFFu
#define DPX_UNDEF_U32  0xFFFFFFFFu

typedef enum dpx_status {
    DPX_OK = 0,
    DPX_ERR_INVALID_ARG = -1,
    DPX_ERR_IO = -2,
    DPX_ERR_BAD_MAGIC = -3,
    DPX_ERR_UNSUPPORTED = -4,
    DPX_ERR_CORRUPT = -5,
    DPX_ERR_OOM = -6,
    DPX_ERR_BUFFER_TOO_SMALL = -7
} dpx_status_t;

typedef enum dpx_endian {
    DPX_ENDIAN_BIG = 0,   /* "SDPX" */
    DPX_ENDIAN_LITTLE = 1 /* "XPDS" */
} dpx_endian_t;

typedef enum dpx_packing {
    DPX_PACKING_PACKED = 0,   /* Tightly packed bitstream */
    DPX_PACKING_FILLED_A = 1, /* Method A: filled to 32/16-bit word, LSBs padded */
    DPX_PACKING_FILLED_B = 2  /* Method B: filled to 32/16-bit word, MSBs padded */
} dpx_packing_t;

typedef enum dpx_encoding {
    DPX_ENCODING_NONE = 0,
    DPX_ENCODING_RLE = 1
} dpx_encoding_t;

typedef enum dpx_descriptor {
    DPX_DESC_USER_DEFINED = 0,
    DPX_DESC_RED = 1,
    DPX_DESC_GREEN = 2,
    DPX_DESC_BLUE = 3,
    DPX_DESC_ALPHA = 4,
    DPX_DESC_LUMINANCE = 6,
    DPX_DESC_CHROMINANCE = 7,
    DPX_DESC_DEPTH = 8,
    DPX_DESC_COMPOSITE = 9,
    DPX_DESC_RGB = 50,
    DPX_DESC_RGBA = 51,
    DPX_DESC_ABGR = 52,
    DPX_DESC_CB_Y_CR_Y = 100,    /* YCbCr 4:2:2 (2 components/pixel avg) */
    DPX_DESC_CB_Y_A_CR_Y_A = 101,/* YCbCrA 4:2:2:4 (3 components/pixel avg) */
    DPX_DESC_CB_Y_CR = 102,      /* YCbCr 4:4:4 (3 components/pixel) */
    DPX_DESC_CB_Y_CR_A = 103     /* YCbCrA 4:4:4:4 (4 components/pixel) */
} dpx_descriptor_t;

typedef struct dpx_file_header {
    uint32_t magic;
    uint32_t offset;
    char     version[8];
    uint32_t file_size;
    uint32_t ditto_key;
    uint32_t generic_size;
    uint32_t industry_size;
    uint32_t user_size;
    char     file_name[100];
    char     create_time[24];
    char     creator[100];
    char     project[200];
    char     copyright[200];
    uint32_t encrypt_key;
} dpx_file_header_t;

typedef struct dpx_image_element {
    uint32_t data_sign;
    uint32_t low_data;
    float    low_quantity;
    uint32_t high_data;
    float    high_quantity;
    uint8_t  descriptor;
    uint8_t  transfer;
    uint8_t  colorimetric;
    uint8_t  bit_depth;
    uint16_t packing;
    uint16_t encoding;
    uint32_t data_offset;
    uint32_t eol_padding;
    uint32_t eoi_padding;
    char     description[32];
} dpx_image_element_t;

typedef struct dpx_image_info {
    uint16_t orientation;
    uint16_t element_count;
    uint32_t pixels_per_line;
    uint32_t lines_per_element;
    dpx_image_element_t elements[DPX_MAX_ELEMENTS];
} dpx_image_info_t;

typedef struct dpx_source_info {
    uint32_t x_offset;
    uint32_t y_offset;
    float    x_center;
    float    y_center;
    uint32_t x_orig_size;
    uint32_t y_orig_size;
    char     file_name[100];
    char     creation_time[24];
    char     input_device[32];
    char     input_serial[32];
    uint16_t border[4];
    uint32_t aspect_ratio[2];
    float    x_scanned_size;
    float    y_scanned_size;
} dpx_source_info_t;

typedef struct dpx_film_info {
    char     film_mfg_id[2];
    char     film_type[2];
    char     offset[2];
    char     prefix[6];
    char     count[4];
    char     format[32];
    uint32_t frame_position;
    uint32_t sequence_len;
    uint32_t held_count;
    float    frame_rate;
    float    shutter_angle;
    char     frame_id[32];
    char     slate_info[100];
} dpx_film_info_t;

typedef struct dpx_tv_info {
    uint32_t time_code;
    uint32_t user_bits;
    uint8_t  interlace;
    uint8_t  field_number;
    uint8_t  video_signal;
    uint8_t  zero;
    float    horz_sample_rate;
    float    vert_sample_rate;
    float    frame_rate;
    float    time_offset;
    float    gamma;
    float    black_level;
    float    black_gain;
    float    break_point;
    float    white_level;
    float    integration_times;
} dpx_tv_info_t;

typedef struct dpx_header {
    dpx_endian_t      endian;
    dpx_file_header_t file;
    dpx_image_info_t  image;
    dpx_source_info_t source;
    dpx_film_info_t   film;
    dpx_tv_info_t     tv;
} dpx_header_t;

/* Custom I/O stream callbacks. */
typedef size_t (*dpx_read_fn)(void *user, void *dst, size_t size);
typedef size_t (*dpx_write_fn)(void *user, const void *src, size_t size);
typedef int (*dpx_seek_fn)(void *user, int64_t offset, int whence);

typedef struct dpx_io {
    void         *user;
    dpx_read_fn   read;
    dpx_write_fn  write;
    dpx_seek_fn   seek;
} dpx_io_t;

/* Return library version string (e.g. "1.0.0"). */
const char *dpx_version(void);

/* Return human-readable error message for a status code. */
const char *dpx_strerror(dpx_status_t status);

/* Return number of color components for a DPX descriptor (0 if unknown). */
uint8_t dpx_descriptor_components(uint8_t descriptor);

/* Initialize a DPX V2.0 header with standard SMPTE defaults (no hardcoded app strings). */
void dpx_header_init(dpx_header_t *hdr, uint32_t width, uint32_t height,
                     dpx_descriptor_t descriptor, uint8_t bit_depth,
                     dpx_packing_t packing, dpx_endian_t endian);

/* Optional metadata setters (safely null-terminate and truncate). */
void dpx_header_set_file_name(dpx_header_t *hdr, const char *file_name);
void dpx_header_set_creator(dpx_header_t *hdr, const char *creator);
void dpx_header_set_project(dpx_header_t *hdr, const char *project);
void dpx_header_set_copyright(dpx_header_t *hdr, const char *copyright);
void dpx_header_set_create_time(dpx_header_t *hdr, const char *create_time);

/* Compute unpacked host-endian pixel buffer size in bytes for an element:
 * - 1-bit / 8-bit -> uint8_t per sample (1-bit values are 0 or 1)
 * - 10/12/16-bit  -> uint16_t per sample
 * - 32-bit        -> float per sample
 * - 64-bit        -> double per sample
 */
size_t dpx_unpacked_buffer_size(const dpx_header_t *hdr, uint16_t element_index);

/* Compute packed on-disk byte size for an element (unencoded). */
size_t dpx_packed_data_size(const dpx_header_t *hdr, uint16_t element_index);

/* Low-level header serialization/deserialization (2048-byte base header). */
dpx_status_t dpx_header_decode(dpx_header_t *hdr, const uint8_t *buf, size_t buf_size);
dpx_status_t dpx_header_encode(const dpx_header_t *hdr, uint8_t *buf, size_t buf_size);

/* Read/write element 0 (or specific element) via custom I/O callbacks.
 * On read: *out_pixels is allocated with malloc() and must be freed with dpx_free().
 * Sample types: 1/8-bit -> uint8_t[], 10/12/16-bit -> uint16_t[], 32-bit -> float[], 64-bit -> double[].
 */
dpx_status_t dpx_read_io(const dpx_io_t *io, dpx_header_t *hdr,
                         void **out_pixels, size_t *out_size);
dpx_status_t dpx_write_io(const dpx_io_t *io, const dpx_header_t *hdr,
                          const void *pixels);

dpx_status_t dpx_read_element_io(const dpx_io_t *io, dpx_header_t *hdr, uint16_t element_index,
                                 void **out_pixels, size_t *out_size);

/* Multi-element and user-defined data I/O:
 * - element_pixels[i] points to the pixel buffer for element i (0 .. hdr->image.element_count - 1).
 * - user_data (optional, NULL if none) holds hdr->file.user_size bytes written after the base header.
 */
dpx_status_t dpx_write_elements_io(const dpx_io_t *io, const dpx_header_t *hdr,
                                   const void *const *element_pixels,
                                   const void *user_data);

/* Read user-defined data block (hdr->file.user_size bytes) into *out_user_data (free with dpx_free). */
dpx_status_t dpx_read_user_data_io(const dpx_io_t *io, const dpx_header_t *hdr,
                                   void **out_user_data, size_t *out_size);

/* Convenience wrappers for FILE*, file paths, and memory buffers. */
dpx_status_t dpx_read_file(const char *path, dpx_header_t *hdr,
                           void **out_pixels, size_t *out_size);
dpx_status_t dpx_write_file(const char *path, const dpx_header_t *hdr,
                            const void *pixels);

dpx_status_t dpx_read_fp(FILE *fp, dpx_header_t *hdr,
                         void **out_pixels, size_t *out_size);
dpx_status_t dpx_write_fp(FILE *fp, const dpx_header_t *hdr,
                          const void *pixels);

dpx_status_t dpx_read_memory(const void *data, size_t size, dpx_header_t *hdr,
                             void **out_pixels, size_t *out_size);
dpx_status_t dpx_write_memory(void *data, size_t capacity, size_t *out_written,
                              const dpx_header_t *hdr, const void *pixels);

/* Free pixel buffer allocated by dpx_read_*. */
void dpx_free(void *ptr);

#ifdef __cplusplus
}
#endif

#endif /* DPX_H */
