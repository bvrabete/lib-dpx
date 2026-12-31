#include "dpx.h"
#include "dpx_endian.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static void dpx_copy_str(char *dst, size_t dst_size, const char *src) {
    if (!dst || dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= dst_size) len = dst_size - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

const char *dpx_strerror(dpx_status_t status) {
    switch (status) {
        case DPX_OK: return "Success";
        case DPX_ERR_INVALID_ARG: return "Invalid argument";
        case DPX_ERR_IO: return "I/O error";
        case DPX_ERR_BAD_MAGIC: return "Invalid DPX magic number";
        case DPX_ERR_UNSUPPORTED: return "Unsupported DPX feature";
        case DPX_ERR_CORRUPT: return "Corrupt DPX data";
        case DPX_ERR_OOM: return "Out of memory";
        case DPX_ERR_BUFFER_TOO_SMALL: return "Output buffer too small";
        default: return "Unknown error";
    }
}

uint8_t dpx_descriptor_components(uint8_t descriptor) {
    switch (descriptor) {
        case DPX_DESC_RED:
        case DPX_DESC_GREEN:
        case DPX_DESC_BLUE:
        case DPX_DESC_ALPHA:
        case DPX_DESC_LUMINANCE:
        case DPX_DESC_DEPTH:
            return 1;
        case DPX_DESC_CHROMINANCE:
        case DPX_DESC_COMPOSITE:
            return 2;
        case DPX_DESC_RGB:
            return 3;
        case DPX_DESC_RGBA:
        case DPX_DESC_ABGR:
            return 4;
        default:
            return 0;
    }
}

static uint32_t dpx_max_code_val(uint8_t bit_depth) {
    if (bit_depth >= 32) return 0xFFFFFFFFu;
    return (1u << bit_depth) - 1u;
}

void dpx_header_init(dpx_header_t *hdr, uint32_t width, uint32_t height,
                     dpx_descriptor_t descriptor, uint8_t bit_depth,
                     dpx_packing_t packing, dpx_endian_t endian) {
    if (!hdr) return;
    memset(hdr, 0xFF, sizeof(*hdr));
    hdr->endian = endian;

    /* File header */
    memset(&hdr->file, 0, sizeof(hdr->file));
    hdr->file.magic = (endian == DPX_ENDIAN_BIG) ? DPX_MAGIC_BE : DPX_MAGIC_LE;
    hdr->file.offset = DPX_MIN_HEADER_SIZE;
    memcpy(hdr->file.version, "V2.0\0\0\0\0", 8);
    hdr->file.ditto_key = DPX_UNDEF_U32;
    hdr->file.generic_size = DPX_GENERIC_HEADER_SIZE;
    hdr->file.industry_size = DPX_INDUSTRY_HEADER_SIZE;
    hdr->file.user_size = 0;
    hdr->file.encrypt_key = DPX_UNDEF_U32;

    /* Image info */
    hdr->image.orientation = 0;
    hdr->image.element_count = 1;
    hdr->image.pixels_per_line = width;
    hdr->image.lines_per_element = height;

    for (int i = 0; i < DPX_MAX_ELEMENTS; ++i) {
        dpx_image_element_t *el = &hdr->image.elements[i];
        el->data_sign = 0;
        el->low_data = DPX_UNDEF_U32;
        el->low_quantity = 0.0f;
        el->high_data = DPX_UNDEF_U32;
        el->high_quantity = 0.0f;
        el->descriptor = DPX_UNDEF_U8;
        el->transfer = DPX_UNDEF_U8;
        el->colorimetric = DPX_UNDEF_U8;
        el->bit_depth = DPX_UNDEF_U8;
        el->packing = DPX_UNDEF_U16;
        el->encoding = DPX_ENCODING_NONE;
        el->data_offset = DPX_UNDEF_U32;
        el->eol_padding = 0;
        el->eoi_padding = 0;
        memset(el->description, 0, sizeof(el->description));
    }

    dpx_image_element_t *el0 = &hdr->image.elements[0];
    el0->data_sign = 0;
    el0->low_data = 0;
    el0->high_data = dpx_max_code_val(bit_depth);
    el0->descriptor = (uint8_t)descriptor;
    el0->transfer = 2;     /* Linear */
    el0->colorimetric = 2; /* Linear */
    el0->bit_depth = bit_depth;
    el0->packing = (uint16_t)packing;
    el0->encoding = DPX_ENCODING_NONE;
    el0->data_offset = hdr->file.offset;
    el0->eol_padding = 0;
    el0->eoi_padding = 0;

    /* Source info strings */
    memset(hdr->source.file_name, 0, sizeof(hdr->source.file_name));
    memset(hdr->source.creation_time, 0, sizeof(hdr->source.creation_time));
    memset(hdr->source.input_device, 0, sizeof(hdr->source.input_device));
    memset(hdr->source.input_serial, 0, sizeof(hdr->source.input_serial));

    /* Film info strings */
    memset(hdr->film.film_mfg_id, 0, sizeof(hdr->film.film_mfg_id));
    memset(hdr->film.film_type, 0, sizeof(hdr->film.film_type));
    memset(hdr->film.offset, 0, sizeof(hdr->film.offset));
    memset(hdr->film.prefix, 0, sizeof(hdr->film.prefix));
    memset(hdr->film.count, 0, sizeof(hdr->film.count));
    memset(hdr->film.format, 0, sizeof(hdr->film.format));
    memset(hdr->film.frame_id, 0, sizeof(hdr->film.frame_id));
    memset(hdr->film.slate_info, 0, sizeof(hdr->film.slate_info));

    size_t data_sz = dpx_packed_data_size(hdr, 0);
    hdr->file.file_size = (uint32_t)(hdr->file.offset + data_sz);
}

void dpx_header_set_file_name(dpx_header_t *hdr, const char *file_name) {
    if (hdr) dpx_copy_str(hdr->file.file_name, sizeof(hdr->file.file_name), file_name);
}
void dpx_header_set_creator(dpx_header_t *hdr, const char *creator) {
    if (hdr) dpx_copy_str(hdr->file.creator, sizeof(hdr->file.creator), creator);
}
void dpx_header_set_project(dpx_header_t *hdr, const char *project) {
    if (hdr) dpx_copy_str(hdr->file.project, sizeof(hdr->file.project), project);
}
void dpx_header_set_copyright(dpx_header_t *hdr, const char *copyright) {
    if (hdr) dpx_copy_str(hdr->file.copyright, sizeof(hdr->file.copyright), copyright);
}
void dpx_header_set_create_time(dpx_header_t *hdr, const char *create_time) {
    if (hdr) dpx_copy_str(hdr->file.create_time, sizeof(hdr->file.create_time), create_time);
}

static dpx_status_t dpx_validate_element(const dpx_header_t *hdr, uint16_t idx) {
    if (!hdr) return DPX_ERR_INVALID_ARG;
    if (hdr->image.element_count == 0 || hdr->image.element_count > DPX_MAX_ELEMENTS) {
        return DPX_ERR_INVALID_ARG;
    }
    if (idx >= hdr->image.element_count) return DPX_ERR_INVALID_ARG;
    if (hdr->image.pixels_per_line == 0 || hdr->image.lines_per_element == 0) {
        return DPX_ERR_INVALID_ARG;
    }
    const dpx_image_element_t *el = &hdr->image.elements[idx];
    if (dpx_descriptor_components(el->descriptor) == 0) return DPX_ERR_UNSUPPORTED;
    if (el->bit_depth != 8 && el->bit_depth != 10 && el->bit_depth != 12 && el->bit_depth != 16) {
        return DPX_ERR_UNSUPPORTED;
    }
    if (el->packing > DPX_PACKING_FILLED_B) return DPX_ERR_UNSUPPORTED;
    if (el->encoding != DPX_ENCODING_NONE) return DPX_ERR_UNSUPPORTED;
    return DPX_OK;
}

size_t dpx_unpacked_buffer_size(const dpx_header_t *hdr, uint16_t element_index) {
    if (dpx_validate_element(hdr, element_index) != DPX_OK) return 0;
    const dpx_image_element_t *el = &hdr->image.elements[element_index];
    size_t comp = dpx_descriptor_components(el->descriptor);
    size_t w = hdr->image.pixels_per_line;
    size_t h = hdr->image.lines_per_element;
    size_t bpc = (el->bit_depth == 8) ? 1u : 2u;

    if (w > SIZE_MAX / h) return 0;
    size_t px = w * h;
    if (px > SIZE_MAX / comp) return 0;
    size_t samples = px * comp;
    if (samples > SIZE_MAX / bpc) return 0;
    return samples * bpc;
}

static size_t dpx_row_packed_bytes(uint32_t width, uint8_t comp, uint8_t bit_depth, uint16_t packing) {
    size_t row_samples = (size_t)width * comp;
    switch (bit_depth) {
        case 8:
            return row_samples;
        case 16:
            return row_samples * 2u;
        case 10:
            if (packing == DPX_PACKING_PACKED) {
                size_t bits = row_samples * 10u;
                return ((bits + 31u) / 32u) * 4u;
            }
            return ((row_samples + 2u) / 3u) * 4u;
        case 12:
            if (packing == DPX_PACKING_PACKED) {
                size_t bits = row_samples * 12u;
                return ((bits + 31u) / 32u) * 4u;
            }
            return row_samples * 2u;
        default:
            return 0;
    }
}

size_t dpx_packed_data_size(const dpx_header_t *hdr, uint16_t element_index) {
    if (dpx_validate_element(hdr, element_index) != DPX_OK) return 0;
    const dpx_image_element_t *el = &hdr->image.elements[element_index];
    uint8_t comp = dpx_descriptor_components(el->descriptor);
    size_t row_bytes = dpx_row_packed_bytes(hdr->image.pixels_per_line, comp, el->bit_depth, el->packing);
    size_t eol = (el->eol_padding == DPX_UNDEF_U32) ? 0 : el->eol_padding;
    size_t row_stride = row_bytes + eol;
    if (row_stride > SIZE_MAX / hdr->image.lines_per_element) return 0;
    return row_stride * hdr->image.lines_per_element;
}

dpx_status_t dpx_header_decode(dpx_header_t *hdr, const uint8_t *buf, size_t buf_size) {
    if (!hdr || !buf) return DPX_ERR_INVALID_ARG;
    if (buf_size < DPX_GENERIC_HEADER_SIZE) return DPX_ERR_BUFFER_TOO_SMALL;

    memset(hdr, 0, sizeof(*hdr));
    int le = 0;
    if (buf[0] == 'S' && buf[1] == 'D' && buf[2] == 'P' && buf[3] == 'X') {
        le = 0;
        hdr->endian = DPX_ENDIAN_BIG;
    } else if (buf[0] == 'X' && buf[1] == 'P' && buf[2] == 'D' && buf[3] == 'S') {
        le = 1;
        hdr->endian = DPX_ENDIAN_LITTLE;
    } else {
        return DPX_ERR_BAD_MAGIC;
    }

    /* File header (0..767) */
    hdr->file.magic = dpx_read_u32(buf + 0, le);
    hdr->file.offset = dpx_read_u32(buf + 4, le);
    memcpy(hdr->file.version, buf + 8, 8);
    hdr->file.file_size = dpx_read_u32(buf + 16, le);
    hdr->file.ditto_key = dpx_read_u32(buf + 20, le);
    hdr->file.generic_size = dpx_read_u32(buf + 24, le);
    hdr->file.industry_size = dpx_read_u32(buf + 28, le);
    hdr->file.user_size = dpx_read_u32(buf + 32, le);
    memcpy(hdr->file.file_name, buf + 36, 100);
    memcpy(hdr->file.create_time, buf + 136, 24);
    memcpy(hdr->file.creator, buf + 160, 100);
    memcpy(hdr->file.project, buf + 260, 200);
    memcpy(hdr->file.copyright, buf + 460, 200);
    hdr->file.encrypt_key = dpx_read_u32(buf + 660, le);

    /* Image info (768..1407) */
    const uint8_t *ih = buf + 768;
    hdr->image.orientation = dpx_read_u16(ih + 0, le);
    hdr->image.element_count = dpx_read_u16(ih + 2, le);
    hdr->image.pixels_per_line = dpx_read_u32(ih + 4, le);
    hdr->image.lines_per_element = dpx_read_u32(ih + 8, le);
    if (hdr->image.element_count == 0 || hdr->image.element_count > DPX_MAX_ELEMENTS) {
        return DPX_ERR_CORRUPT;
    }

    for (int i = 0; i < DPX_MAX_ELEMENTS; ++i) {
        const uint8_t *ep = ih + 12 + (size_t)i * 72;
        dpx_image_element_t *el = &hdr->image.elements[i];
        el->data_sign = dpx_read_u32(ep + 0, le);
        el->low_data = dpx_read_u32(ep + 4, le);
        el->low_quantity = dpx_read_f32(ep + 8, le);
        el->high_data = dpx_read_u32(ep + 12, le);
        el->high_quantity = dpx_read_f32(ep + 16, le);
        el->descriptor = ep[20];
        el->transfer = ep[21];
        el->colorimetric = ep[22];
        el->bit_depth = ep[23];
        el->packing = dpx_read_u16(ep + 24, le);
        el->encoding = dpx_read_u16(ep + 26, le);
        el->data_offset = dpx_read_u32(ep + 28, le);
        el->eol_padding = dpx_read_u32(ep + 32, le);
        el->eoi_padding = dpx_read_u32(ep + 36, le);
        memcpy(el->description, ep + 40, 32);
    }

    /* Source info (1408..1663) */
    const uint8_t *sh = buf + 1408;
    hdr->source.x_offset = dpx_read_u32(sh + 0, le);
    hdr->source.y_offset = dpx_read_u32(sh + 4, le);
    hdr->source.x_center = dpx_read_f32(sh + 8, le);
    hdr->source.y_center = dpx_read_f32(sh + 12, le);
    hdr->source.x_orig_size = dpx_read_u32(sh + 16, le);
    hdr->source.y_orig_size = dpx_read_u32(sh + 20, le);
    memcpy(hdr->source.file_name, sh + 24, 100);
    memcpy(hdr->source.creation_time, sh + 124, 24);
    memcpy(hdr->source.input_device, sh + 148, 32);
    memcpy(hdr->source.input_serial, sh + 180, 32);
    for (int i = 0; i < 4; ++i) hdr->source.border[i] = dpx_read_u16(sh + 212 + (size_t)i * 2, le);
    hdr->source.aspect_ratio[0] = dpx_read_u32(sh + 220, le);
    hdr->source.aspect_ratio[1] = dpx_read_u32(sh + 224, le);
    hdr->source.x_scanned_size = dpx_read_f32(sh + 228, le);
    hdr->source.y_scanned_size = dpx_read_f32(sh + 232, le);

    /* Industry headers (1664..2047) if present */
    if (buf_size >= DPX_MIN_HEADER_SIZE && hdr->file.industry_size >= DPX_INDUSTRY_HEADER_SIZE) {
        const uint8_t *fh = buf + 1664;
        memcpy(hdr->film.film_mfg_id, fh + 0, 2);
        memcpy(hdr->film.film_type, fh + 2, 2);
        memcpy(hdr->film.offset, fh + 4, 2);
        memcpy(hdr->film.prefix, fh + 6, 6);
        memcpy(hdr->film.count, fh + 12, 4);
        memcpy(hdr->film.format, fh + 16, 32);
        hdr->film.frame_position = dpx_read_u32(fh + 48, le);
        hdr->film.sequence_len = dpx_read_u32(fh + 52, le);
        hdr->film.held_count = dpx_read_u32(fh + 56, le);
        hdr->film.frame_rate = dpx_read_f32(fh + 60, le);
        hdr->film.shutter_angle = dpx_read_f32(fh + 64, le);
        memcpy(hdr->film.frame_id, fh + 68, 32);
        memcpy(hdr->film.slate_info, fh + 100, 100);

        const uint8_t *th = buf + 1920;
        hdr->tv.time_code = dpx_read_u32(th + 0, le);
        hdr->tv.user_bits = dpx_read_u32(th + 4, le);
        hdr->tv.interlace = th[8];
        hdr->tv.field_number = th[9];
        hdr->tv.video_signal = th[10];
        hdr->tv.zero = th[11];
        hdr->tv.horz_sample_rate = dpx_read_f32(th + 12, le);
        hdr->tv.vert_sample_rate = dpx_read_f32(th + 16, le);
        hdr->tv.frame_rate = dpx_read_f32(th + 20, le);
        hdr->tv.time_offset = dpx_read_f32(th + 24, le);
        hdr->tv.gamma = dpx_read_f32(th + 28, le);
        hdr->tv.black_level = dpx_read_f32(th + 32, le);
        hdr->tv.black_gain = dpx_read_f32(th + 36, le);
        hdr->tv.break_point = dpx_read_f32(th + 40, le);
        hdr->tv.white_level = dpx_read_f32(th + 44, le);
        hdr->tv.integration_times = dpx_read_f32(th + 48, le);
    }

    return DPX_OK;
}

dpx_status_t dpx_header_encode(const dpx_header_t *hdr, uint8_t *buf, size_t buf_size) {
    if (!hdr || !buf) return DPX_ERR_INVALID_ARG;
    if (buf_size < DPX_MIN_HEADER_SIZE) return DPX_ERR_BUFFER_TOO_SMALL;
    if (hdr->image.element_count == 0 || hdr->image.element_count > DPX_MAX_ELEMENTS) {
        return DPX_ERR_INVALID_ARG;
    }

    int le = (hdr->endian == DPX_ENDIAN_LITTLE) ? 1 : 0;
    memset(buf, 0, DPX_MIN_HEADER_SIZE);

    /* File header (0..767) */
    dpx_write_u32(buf + 0, DPX_MAGIC_BE, le); /* Writes "SDPX" in BE or "XPDS" in LE */
    dpx_write_u32(buf + 4, hdr->file.offset, le);
    memcpy(buf + 8, hdr->file.version, 8);
    dpx_write_u32(buf + 16, hdr->file.file_size, le);
    dpx_write_u32(buf + 20, hdr->file.ditto_key, le);
    dpx_write_u32(buf + 24, DPX_GENERIC_HEADER_SIZE, le);
    dpx_write_u32(buf + 28, DPX_INDUSTRY_HEADER_SIZE, le);
    dpx_write_u32(buf + 32, hdr->file.user_size, le);
    memcpy(buf + 36, hdr->file.file_name, 100);
    memcpy(buf + 136, hdr->file.create_time, 24);
    memcpy(buf + 160, hdr->file.creator, 100);
    memcpy(buf + 260, hdr->file.project, 200);
    memcpy(buf + 460, hdr->file.copyright, 200);
    dpx_write_u32(buf + 660, hdr->file.encrypt_key, le);

    /* Image info (768..1407) */
    uint8_t *ih = buf + 768;
    dpx_write_u16(ih + 0, hdr->image.orientation, le);
    dpx_write_u16(ih + 2, hdr->image.element_count, le);
    dpx_write_u32(ih + 4, hdr->image.pixels_per_line, le);
    dpx_write_u32(ih + 8, hdr->image.lines_per_element, le);

    for (int i = 0; i < DPX_MAX_ELEMENTS; ++i) {
        uint8_t *ep = ih + 12 + (size_t)i * 72;
        const dpx_image_element_t *el = &hdr->image.elements[i];
        dpx_write_u32(ep + 0, el->data_sign, le);
        dpx_write_u32(ep + 4, el->low_data, le);
        dpx_write_f32(ep + 8, el->low_quantity, le);
        dpx_write_u32(ep + 12, el->high_data, le);
        dpx_write_f32(ep + 16, el->high_quantity, le);
        ep[20] = el->descriptor;
        ep[21] = el->transfer;
        ep[22] = el->colorimetric;
        ep[23] = el->bit_depth;
        dpx_write_u16(ep + 24, el->packing, le);
        dpx_write_u16(ep + 26, el->encoding, le);
        dpx_write_u32(ep + 28, el->data_offset, le);
        dpx_write_u32(ep + 32, el->eol_padding, le);
        dpx_write_u32(ep + 36, el->eoi_padding, le);
        memcpy(ep + 40, el->description, 32);
    }

    /* Source info (1408..1663) */
    uint8_t *sh = buf + 1408;
    dpx_write_u32(sh + 0, hdr->source.x_offset, le);
    dpx_write_u32(sh + 4, hdr->source.y_offset, le);
    dpx_write_f32(sh + 8, hdr->source.x_center, le);
    dpx_write_f32(sh + 12, hdr->source.y_center, le);
    dpx_write_u32(sh + 16, hdr->source.x_orig_size, le);
    dpx_write_u32(sh + 20, hdr->source.y_orig_size, le);
    memcpy(sh + 24, hdr->source.file_name, 100);
    memcpy(sh + 124, hdr->source.creation_time, 24);
    memcpy(sh + 148, hdr->source.input_device, 32);
    memcpy(sh + 180, hdr->source.input_serial, 32);
    for (int i = 0; i < 4; ++i) dpx_write_u16(sh + 212 + (size_t)i * 2, hdr->source.border[i], le);
    dpx_write_u32(sh + 220, hdr->source.aspect_ratio[0], le);
    dpx_write_u32(sh + 224, hdr->source.aspect_ratio[1], le);
    dpx_write_f32(sh + 228, hdr->source.x_scanned_size, le);
    dpx_write_f32(sh + 232, hdr->source.y_scanned_size, le);

    /* Film info (1664..1919) */
    uint8_t *fh = buf + 1664;
    memcpy(fh + 0, hdr->film.film_mfg_id, 2);
    memcpy(fh + 2, hdr->film.film_type, 2);
    memcpy(fh + 4, hdr->film.offset, 2);
    memcpy(fh + 6, hdr->film.prefix, 6);
    memcpy(fh + 12, hdr->film.count, 4);
    memcpy(fh + 16, hdr->film.format, 32);
    dpx_write_u32(fh + 48, hdr->film.frame_position, le);
    dpx_write_u32(fh + 52, hdr->film.sequence_len, le);
    dpx_write_u32(fh + 56, hdr->film.held_count, le);
    dpx_write_f32(fh + 60, hdr->film.frame_rate, le);
    dpx_write_f32(fh + 64, hdr->film.shutter_angle, le);
    memcpy(fh + 68, hdr->film.frame_id, 32);
    memcpy(fh + 100, hdr->film.slate_info, 100);

    /* TV info (1920..2047) */
    uint8_t *th = buf + 1920;
    dpx_write_u32(th + 0, hdr->tv.time_code, le);
    dpx_write_u32(th + 4, hdr->tv.user_bits, le);
    th[8] = hdr->tv.interlace;
    th[9] = hdr->tv.field_number;
    th[10] = hdr->tv.video_signal;
    th[11] = hdr->tv.zero;
    dpx_write_f32(th + 12, hdr->tv.horz_sample_rate, le);
    dpx_write_f32(th + 16, hdr->tv.vert_sample_rate, le);
    dpx_write_f32(th + 20, hdr->tv.frame_rate, le);
    dpx_write_f32(th + 24, hdr->tv.time_offset, le);
    dpx_write_f32(th + 28, hdr->tv.gamma, le);
    dpx_write_f32(th + 32, hdr->tv.black_level, le);
    dpx_write_f32(th + 36, hdr->tv.black_gain, le);
    dpx_write_f32(th + 40, hdr->tv.break_point, le);
    dpx_write_f32(th + 44, hdr->tv.white_level, le);
    dpx_write_f32(th + 48, hdr->tv.integration_times, le);

    return DPX_OK;
}

static int dpx_io_read_exact(const dpx_io_t *io, void *dst, size_t size) {
    uint8_t *p = (uint8_t *)dst;
    size_t total = 0;
    while (total < size) {
        size_t n = io->read(io->user, p + total, size - total);
        if (n == 0) return DPX_ERR_IO;
        total += n;
    }
    return DPX_OK;
}

static int dpx_io_write_exact(const dpx_io_t *io, const void *src, size_t size) {
    const uint8_t *p = (const uint8_t *)src;
    size_t total = 0;
    while (total < size) {
        size_t n = io->write(io->user, p + total, size - total);
        if (n == 0) return DPX_ERR_IO;
        total += n;
    }
    return DPX_OK;
}

static void dpx_unpack_row(const uint8_t *src, void *dst, size_t row_samples,
                           uint8_t bit_depth, uint16_t packing, int le) {
    if (bit_depth == 8) {
        memcpy(dst, src, row_samples);
        return;
    }

    uint16_t *out = (uint16_t *)dst;
    if (bit_depth == 16) {
        for (size_t i = 0; i < row_samples; ++i) {
            out[i] = dpx_read_u16(src + i * 2, le);
        }
        return;
    }

    if (bit_depth == 12) {
        if (packing == DPX_PACKING_FILLED_A) {
            for (size_t i = 0; i < row_samples; ++i) {
                out[i] = (uint16_t)(dpx_read_u16(src + i * 2, le) >> 4);
            }
        } else if (packing == DPX_PACKING_FILLED_B) {
            for (size_t i = 0; i < row_samples; ++i) {
                out[i] = (uint16_t)(dpx_read_u16(src + i * 2, le) & 0x0FFFu);
            }
        } else {
            /* Packing 0: tightly packed 12-bit bitstream in 32-bit words */
            uint64_t acc = 0;
            int bits = 0;
            size_t widx = 0;
            for (size_t i = 0; i < row_samples; ++i) {
                while (bits < 12) {
                    uint32_t w = dpx_read_u32(src + widx * 4, le);
                    widx++;
                    acc |= ((uint64_t)w << bits);
                    bits += 32;
                }
                out[i] = (uint16_t)(acc & 0x0FFFu);
                acc >>= 12;
                bits -= 12;
            }
        }
        return;
    }

    if (bit_depth == 10) {
        if (packing == DPX_PACKING_FILLED_A) {
            size_t i = 0;
            size_t widx = 0;
            while (i < row_samples) {
                uint32_t w = dpx_read_u32(src + widx * 4, le);
                widx++;
                if (i < row_samples) out[i++] = (uint16_t)((w >> 22) & 0x3FFu);
                if (i < row_samples) out[i++] = (uint16_t)((w >> 12) & 0x3FFu);
                if (i < row_samples) out[i++] = (uint16_t)((w >> 2) & 0x3FFu);
            }
        } else if (packing == DPX_PACKING_FILLED_B) {
            size_t i = 0;
            size_t widx = 0;
            while (i < row_samples) {
                uint32_t w = dpx_read_u32(src + widx * 4, le);
                widx++;
                if (i < row_samples) out[i++] = (uint16_t)(w & 0x3FFu);
                if (i < row_samples) out[i++] = (uint16_t)((w >> 10) & 0x3FFu);
                if (i < row_samples) out[i++] = (uint16_t)((w >> 20) & 0x3FFu);
            }
        } else {
            /* Packing 0: tightly packed 10-bit bitstream in 32-bit words */
            uint64_t acc = 0;
            int bits = 0;
            size_t widx = 0;
            for (size_t i = 0; i < row_samples; ++i) {
                while (bits < 10) {
                    uint32_t w = dpx_read_u32(src + widx * 4, le);
                    widx++;
                    acc |= ((uint64_t)w << bits);
                    bits += 32;
                }
                out[i] = (uint16_t)(acc & 0x3FFu);
                acc >>= 10;
                bits -= 10;
            }
        }
    }
}

static void dpx_pack_row(const void *src, uint8_t *dst, size_t row_samples,
                         uint8_t bit_depth, uint16_t packing, int le) {
    if (bit_depth == 8) {
        memcpy(dst, src, row_samples);
        return;
    }

    const uint16_t *in = (const uint16_t *)src;
    if (bit_depth == 16) {
        for (size_t i = 0; i < row_samples; ++i) {
            dpx_write_u16(dst + i * 2, in[i], le);
        }
        return;
    }

    if (bit_depth == 12) {
        if (packing == DPX_PACKING_FILLED_A) {
            for (size_t i = 0; i < row_samples; ++i) {
                dpx_write_u16(dst + i * 2, (uint16_t)((in[i] & 0x0FFFu) << 4), le);
            }
        } else if (packing == DPX_PACKING_FILLED_B) {
            for (size_t i = 0; i < row_samples; ++i) {
                dpx_write_u16(dst + i * 2, (uint16_t)(in[i] & 0x0FFFu), le);
            }
        } else {
            uint64_t acc = 0;
            int bits = 0;
            size_t widx = 0;
            for (size_t i = 0; i < row_samples; ++i) {
                acc |= ((uint64_t)(in[i] & 0x0FFFu) << bits);
                bits += 12;
                while (bits >= 32) {
                    dpx_write_u32(dst + widx * 4, (uint32_t)(acc & 0xFFFFFFFFu), le);
                    widx++;
                    acc >>= 32;
                    bits -= 32;
                }
            }
            if (bits > 0) {
                dpx_write_u32(dst + widx * 4, (uint32_t)(acc & 0xFFFFFFFFu), le);
            }
        }
        return;
    }

    if (bit_depth == 10) {
        if (packing == DPX_PACKING_FILLED_A) {
            size_t i = 0;
            size_t widx = 0;
            while (i < row_samples) {
                uint32_t s0 = (i < row_samples) ? (in[i++] & 0x3FFu) : 0u;
                uint32_t s1 = (i < row_samples) ? (in[i++] & 0x3FFu) : 0u;
                uint32_t s2 = (i < row_samples) ? (in[i++] & 0x3FFu) : 0u;
                uint32_t w = (s0 << 22) | (s1 << 12) | (s2 << 2);
                dpx_write_u32(dst + widx * 4, w, le);
                widx++;
            }
        } else if (packing == DPX_PACKING_FILLED_B) {
            size_t i = 0;
            size_t widx = 0;
            while (i < row_samples) {
                uint32_t s0 = (i < row_samples) ? (in[i++] & 0x3FFu) : 0u;
                uint32_t s1 = (i < row_samples) ? (in[i++] & 0x3FFu) : 0u;
                uint32_t s2 = (i < row_samples) ? (in[i++] & 0x3FFu) : 0u;
                uint32_t w = s0 | (s1 << 10) | (s2 << 20);
                dpx_write_u32(dst + widx * 4, w, le);
                widx++;
            }
        } else {
            uint64_t acc = 0;
            int bits = 0;
            size_t widx = 0;
            for (size_t i = 0; i < row_samples; ++i) {
                acc |= ((uint64_t)(in[i] & 0x3FFu) << bits);
                bits += 10;
                while (bits >= 32) {
                    dpx_write_u32(dst + widx * 4, (uint32_t)(acc & 0xFFFFFFFFu), le);
                    widx++;
                    acc >>= 32;
                    bits -= 32;
                }
            }
            if (bits > 0) {
                dpx_write_u32(dst + widx * 4, (uint32_t)(acc & 0xFFFFFFFFu), le);
            }
        }
    }
}

dpx_status_t dpx_read_element_io(const dpx_io_t *io, dpx_header_t *hdr, uint16_t element_index,
                                 void **out_pixels, size_t *out_size) {
    if (!io || !io->read || !hdr || !out_pixels) return DPX_ERR_INVALID_ARG;
    *out_pixels = NULL;
    if (out_size) *out_size = 0;

    uint8_t hdr_buf[DPX_MIN_HEADER_SIZE];
    if (dpx_io_read_exact(io, hdr_buf, DPX_GENERIC_HEADER_SIZE) != DPX_OK) return DPX_ERR_IO;

    /* Peek endianness and industry_size to decide whether to read remaining 384 bytes */
    int le = (hdr_buf[0] == 'X' && hdr_buf[1] == 'P' && hdr_buf[2] == 'D' && hdr_buf[3] == 'S') ? 1 : 0;
    uint32_t ind_size = dpx_read_u32(hdr_buf + 28, le);
    size_t hdr_read = DPX_GENERIC_HEADER_SIZE;
    if (ind_size >= DPX_INDUSTRY_HEADER_SIZE) {
        if (dpx_io_read_exact(io, hdr_buf + DPX_GENERIC_HEADER_SIZE, DPX_INDUSTRY_HEADER_SIZE) != DPX_OK) {
            return DPX_ERR_IO;
        }
        hdr_read = DPX_MIN_HEADER_SIZE;
    }

    dpx_status_t st = dpx_header_decode(hdr, hdr_buf, hdr_read);
    if (st != DPX_OK) return st;

    st = dpx_validate_element(hdr, element_index);
    if (st != DPX_OK) return st;

    const dpx_image_element_t *el = &hdr->image.elements[element_index];
    uint32_t data_off = (el->data_offset != DPX_UNDEF_U32) ? el->data_offset : hdr->file.offset;
    if (data_off > hdr_read) {
        if (io->seek) {
            if (io->seek(io->user, (int64_t)data_off, SEEK_SET) != 0) return DPX_ERR_IO;
        } else {
            size_t skip = data_off - hdr_read;
            uint8_t scratch[256];
            while (skip > 0) {
                size_t chunk = (skip < sizeof(scratch)) ? skip : sizeof(scratch);
                if (dpx_io_read_exact(io, scratch, chunk) != DPX_OK) return DPX_ERR_IO;
                skip -= chunk;
            }
        }
    }

    size_t unpacked_bytes = dpx_unpacked_buffer_size(hdr, element_index);
    if (unpacked_bytes == 0) return DPX_ERR_INVALID_ARG;

    uint8_t *pixels = (uint8_t *)malloc(unpacked_bytes);
    if (!pixels) return DPX_ERR_OOM;

    uint8_t comp = dpx_descriptor_components(el->descriptor);
    size_t row_samples = (size_t)hdr->image.pixels_per_line * comp;
    size_t row_packed = dpx_row_packed_bytes(hdr->image.pixels_per_line, comp, el->bit_depth, el->packing);
    size_t eol = (el->eol_padding == DPX_UNDEF_U32) ? 0 : el->eol_padding;
    size_t row_stride = row_packed + eol;
    size_t out_bpc = (el->bit_depth == 8) ? 1u : 2u;
    size_t row_unpacked = row_samples * out_bpc;

    uint8_t *row_buf = (uint8_t *)malloc(row_stride);
    if (!row_buf) {
        free(pixels);
        return DPX_ERR_OOM;
    }

    int file_le = (hdr->endian == DPX_ENDIAN_LITTLE) ? 1 : 0;
    for (uint32_t y = 0; y < hdr->image.lines_per_element; ++y) {
        if (dpx_io_read_exact(io, row_buf, row_stride) != DPX_OK) {
            free(row_buf);
            free(pixels);
            return DPX_ERR_IO;
        }
        dpx_unpack_row(row_buf, pixels + (size_t)y * row_unpacked, row_samples,
                       el->bit_depth, el->packing, file_le);
    }

    free(row_buf);
    *out_pixels = pixels;
    if (out_size) *out_size = unpacked_bytes;
    return DPX_OK;
}

dpx_status_t dpx_read_io(const dpx_io_t *io, dpx_header_t *hdr,
                         void **out_pixels, size_t *out_size) {
    return dpx_read_element_io(io, hdr, 0, out_pixels, out_size);
}

dpx_status_t dpx_write_io(const dpx_io_t *io, const dpx_header_t *hdr,
                          const void *pixels) {
    if (!io || !io->write || !hdr || !pixels) return DPX_ERR_INVALID_ARG;
    dpx_status_t st = dpx_validate_element(hdr, 0);
    if (st != DPX_OK) return st;

    dpx_header_t out_hdr = *hdr;
    if (out_hdr.file.offset < DPX_MIN_HEADER_SIZE) {
        out_hdr.file.offset = DPX_MIN_HEADER_SIZE;
    }
    out_hdr.image.elements[0].data_offset = out_hdr.file.offset;
    size_t packed_sz = dpx_packed_data_size(&out_hdr, 0);
    out_hdr.file.file_size = (uint32_t)(out_hdr.file.offset + packed_sz);

    uint8_t hdr_buf[DPX_MIN_HEADER_SIZE];
    st = dpx_header_encode(&out_hdr, hdr_buf, sizeof(hdr_buf));
    if (st != DPX_OK) return st;

    if (dpx_io_write_exact(io, hdr_buf, DPX_MIN_HEADER_SIZE) != DPX_OK) return DPX_ERR_IO;

    /* Pad up to data offset if offset > 2048 */
    if (out_hdr.file.offset > DPX_MIN_HEADER_SIZE) {
        size_t pad = out_hdr.file.offset - DPX_MIN_HEADER_SIZE;
        uint8_t zero[256];
        memset(zero, 0, sizeof(zero));
        while (pad > 0) {
            size_t chunk = (pad < sizeof(zero)) ? pad : sizeof(zero);
            if (dpx_io_write_exact(io, zero, chunk) != DPX_OK) return DPX_ERR_IO;
            pad -= chunk;
        }
    }

    const dpx_image_element_t *el = &out_hdr.image.elements[0];
    uint8_t comp = dpx_descriptor_components(el->descriptor);
    size_t row_samples = (size_t)out_hdr.image.pixels_per_line * comp;
    size_t row_packed = dpx_row_packed_bytes(out_hdr.image.pixels_per_line, comp, el->bit_depth, el->packing);
    size_t eol = (el->eol_padding == DPX_UNDEF_U32) ? 0 : el->eol_padding;
    size_t row_stride = row_packed + eol;
    size_t in_bpc = (el->bit_depth == 8) ? 1u : 2u;
    size_t row_unpacked = row_samples * in_bpc;

    uint8_t *row_buf = (uint8_t *)calloc(row_stride, 1);
    if (!row_buf) return DPX_ERR_OOM;

    int file_le = (out_hdr.endian == DPX_ENDIAN_LITTLE) ? 1 : 0;
    const uint8_t *in_bytes = (const uint8_t *)pixels;
    for (uint32_t y = 0; y < out_hdr.image.lines_per_element; ++y) {
        dpx_pack_row(in_bytes + (size_t)y * row_unpacked, row_buf, row_samples,
                     el->bit_depth, el->packing, file_le);
        if (dpx_io_write_exact(io, row_buf, row_stride) != DPX_OK) {
            free(row_buf);
            return DPX_ERR_IO;
        }
    }

    free(row_buf);
    return DPX_OK;
}

/* FILE* adapters */
static size_t dpx_fp_read(void *user, void *dst, size_t size) {
    return fread(dst, 1, size, (FILE *)user);
}
static size_t dpx_fp_write(void *user, const void *src, size_t size) {
    return fwrite(src, 1, size, (FILE *)user);
}
static int dpx_fp_seek(void *user, int64_t offset, int whence) {
#if defined(_WIN32)
    return _fseeki64((FILE *)user, offset, whence);
#else
    return fseeko((FILE *)user, (off_t)offset, whence);
#endif
}

dpx_status_t dpx_read_fp(FILE *fp, dpx_header_t *hdr,
                         void **out_pixels, size_t *out_size) {
    if (!fp) return DPX_ERR_INVALID_ARG;
    dpx_io_t io = { fp, dpx_fp_read, NULL, dpx_fp_seek };
    return dpx_read_io(&io, hdr, out_pixels, out_size);
}

dpx_status_t dpx_write_fp(FILE *fp, const dpx_header_t *hdr,
                          const void *pixels) {
    if (!fp) return DPX_ERR_INVALID_ARG;
    dpx_io_t io = { fp, NULL, dpx_fp_write, dpx_fp_seek };
    return dpx_write_io(&io, hdr, pixels);
}

dpx_status_t dpx_read_file(const char *path, dpx_header_t *hdr,
                           void **out_pixels, size_t *out_size) {
    if (!path) return DPX_ERR_INVALID_ARG;
    FILE *fp = fopen(path, "rb");
    if (!fp) return DPX_ERR_IO;
    dpx_status_t st = dpx_read_fp(fp, hdr, out_pixels, out_size);
    fclose(fp);
    return st;
}

dpx_status_t dpx_write_file(const char *path, const dpx_header_t *hdr,
                            const void *pixels) {
    if (!path) return DPX_ERR_INVALID_ARG;
    FILE *fp = fopen(path, "wb");
    if (!fp) return DPX_ERR_IO;
    dpx_status_t st = dpx_write_fp(fp, hdr, pixels);
    if (fclose(fp) != 0 && st == DPX_OK) st = DPX_ERR_IO;
    return st;
}

/* Memory adapters */
typedef struct dpx_mem_stream {
    uint8_t *buf;
    size_t   size;
    size_t   pos;
    size_t   max_written;
} dpx_mem_stream_t;

static size_t dpx_mem_read(void *user, void *dst, size_t size) {
    dpx_mem_stream_t *m = (dpx_mem_stream_t *)user;
    if (m->pos >= m->size) return 0;
    size_t avail = m->size - m->pos;
    size_t n = (size < avail) ? size : avail;
    memcpy(dst, m->buf + m->pos, n);
    m->pos += n;
    return n;
}

static size_t dpx_mem_write(void *user, const void *src, size_t size) {
    dpx_mem_stream_t *m = (dpx_mem_stream_t *)user;
    if (m->pos >= m->size || size > m->size - m->pos) return 0;
    memcpy(m->buf + m->pos, src, size);
    m->pos += size;
    if (m->pos > m->max_written) m->max_written = m->pos;
    return size;
}

static int dpx_mem_seek(void *user, int64_t offset, int whence) {
    dpx_mem_stream_t *m = (dpx_mem_stream_t *)user;
    int64_t target = 0;
    if (whence == SEEK_SET) target = offset;
    else if (whence == SEEK_CUR) target = (int64_t)m->pos + offset;
    else if (whence == SEEK_END) target = (int64_t)m->size + offset;
    else return -1;
    if (target < 0 || (uint64_t)target > m->size) return -1;
    m->pos = (size_t)target;
    return 0;
}

dpx_status_t dpx_read_memory(const void *data, size_t size, dpx_header_t *hdr,
                             void **out_pixels, size_t *out_size) {
    if (!data || size < DPX_GENERIC_HEADER_SIZE) return DPX_ERR_INVALID_ARG;
    dpx_mem_stream_t m = { (uint8_t *)data, size, 0, 0 };
    dpx_io_t io = { &m, dpx_mem_read, NULL, dpx_mem_seek };
    return dpx_read_io(&io, hdr, out_pixels, out_size);
}

dpx_status_t dpx_write_memory(void *data, size_t capacity, size_t *out_written,
                              const dpx_header_t *hdr, const void *pixels) {
    if (!data || capacity < DPX_MIN_HEADER_SIZE) return DPX_ERR_BUFFER_TOO_SMALL;
    dpx_mem_stream_t m = { (uint8_t *)data, capacity, 0, 0 };
    dpx_io_t io = { &m, NULL, dpx_mem_write, dpx_mem_seek };
    dpx_status_t st = dpx_write_io(&io, hdr, pixels);
    if (out_written) *out_written = m.max_written;
    return st;
}

void dpx_free(void *ptr) {
    free(ptr);
}
