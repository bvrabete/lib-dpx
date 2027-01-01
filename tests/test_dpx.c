/*
 * test_dpx.c - Unit and round-trip tests for libdpx
 * Copyright (c) 2026 Brad Vrabete (MIT License)
 */

#include "dpx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "Check failed: %s at %s:%d\n", #cond, __FILE__, __LINE__);             \
            abort();                                                                               \
        }                                                                                          \
    } while (0)

typedef struct mem_ctx {
    uint8_t *buf;
    size_t cap;
    size_t pos;
    size_t max_written;
} mem_ctx_t;

static size_t mem_read(void *u, void *dst, size_t sz) {
    mem_ctx_t *m = (mem_ctx_t *)u;
    if (m->pos >= m->cap) return 0;
    size_t avail = m->cap - m->pos;
    size_t n = (sz < avail) ? sz : avail;
    memcpy(dst, m->buf + m->pos, n);
    m->pos += n;
    return n;
}

static size_t mem_write(void *u, const void *src, size_t sz) {
    mem_ctx_t *m = (mem_ctx_t *)u;
    if (m->pos >= m->cap || sz > m->cap - m->pos) return 0;
    memcpy(m->buf + m->pos, src, sz);
    m->pos += sz;
    if (m->pos > m->max_written) m->max_written = m->pos;
    return sz;
}

static int mem_seek(void *u, int64_t off, int whence) {
    mem_ctx_t *m = (mem_ctx_t *)u;
    int64_t tgt = 0;
    if (whence == SEEK_SET)
        tgt = off;
    else if (whence == SEEK_CUR)
        tgt = (int64_t)m->pos + off;
    else if (whence == SEEK_END)
        tgt = (int64_t)m->cap + off;
    else
        return -1;
    if (tgt < 0 || (uint64_t)tgt > m->cap) return -1;
    m->pos = (size_t)tgt;
    return 0;
}

static void test_header_and_metadata(void) {
    dpx_header_t hdr;
    dpx_header_init(&hdr, 1920, 1080, DPX_DESC_RGB, 10, DPX_PACKING_FILLED_A, DPX_ENDIAN_BIG);
    dpx_header_set_file_name(&hdr, "shot_001.dpx");
    dpx_header_set_creator(&hdr, "libdpx-test");
    dpx_header_set_project(&hdr, "FeatureFilm");
    dpx_header_set_copyright(&hdr, "MIT");
    dpx_header_set_create_time(&hdr, "2026:12:31:12:00:00Z");

    uint8_t buf[DPX_MIN_HEADER_SIZE];
    CHECK(dpx_header_encode(&hdr, buf, sizeof(buf)) == DPX_OK);
    CHECK(buf[0] == 'S' && buf[1] == 'D' && buf[2] == 'P' && buf[3] == 'X');

    dpx_header_t out_hdr;
    CHECK(dpx_header_decode(&out_hdr, buf, sizeof(buf)) == DPX_OK);
    CHECK(out_hdr.endian == DPX_ENDIAN_BIG);
    CHECK(out_hdr.image.pixels_per_line == 1920);
    CHECK(out_hdr.image.lines_per_element == 1080);
    CHECK(strcmp(out_hdr.file.file_name, "shot_001.dpx") == 0);
    CHECK(strcmp(out_hdr.file.creator, "libdpx-test") == 0);
    CHECK(strcmp(out_hdr.file.project, "FeatureFilm") == 0);

    buf[0] = 'B';
    CHECK(dpx_header_decode(&out_hdr, buf, sizeof(buf)) == DPX_ERR_BAD_MAGIC);
}

static void test_8bit_and_16bit_roundtrip(void) {
    const uint32_t w = 11, h = 7;
    dpx_endian_t endians[2] = {DPX_ENDIAN_BIG, DPX_ENDIAN_LITTLE};

    size_t bytes8 = (size_t)w * h * 4;
    uint8_t *px8 = (uint8_t *)malloc(bytes8);
    CHECK(px8 != NULL);
    for (size_t i = 0; i < bytes8; ++i)
        px8[i] = (uint8_t)((i * 37) & 0xFFu);

    for (int e = 0; e < 2; ++e) {
        dpx_header_t hdr;
        dpx_header_init(&hdr, w, h, DPX_DESC_RGBA, 8, DPX_PACKING_PACKED, endians[e]);

        uint8_t mem[8192];
        size_t written = 0;
        CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px8) == DPX_OK);

        dpx_header_t out_hdr;
        void *decoded = NULL;
        size_t out_sz = 0;
        CHECK(dpx_read_memory(mem, written, &out_hdr, &decoded, &out_sz) == DPX_OK);
        CHECK(out_hdr.endian == endians[e]);
        CHECK(out_sz == bytes8);
        CHECK(memcmp(px8, decoded, bytes8) == 0);
        dpx_free(decoded);
    }
    free(px8);

    size_t samples16 = (size_t)w * h * 3;
    uint16_t *px16 = (uint16_t *)malloc(samples16 * 2);
    CHECK(px16 != NULL);
    for (size_t i = 0; i < samples16; ++i)
        px16[i] = (uint16_t)((i * 997) & 0xFFFFu);

    for (int e = 0; e < 2; ++e) {
        dpx_header_t hdr;
        dpx_header_init(&hdr, w, h, DPX_DESC_RGB, 16, DPX_PACKING_PACKED, endians[e]);

        uint8_t mem[8192];
        size_t written = 0;
        CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px16) == DPX_OK);

        dpx_header_t out_hdr;
        void *decoded = NULL;
        size_t out_sz = 0;
        CHECK(dpx_read_memory(mem, written, &out_hdr, &decoded, &out_sz) == DPX_OK);
        CHECK(out_sz == samples16 * 2);
        CHECK(memcmp(px16, decoded, out_sz) == 0);
        dpx_free(decoded);
    }
    free(px16);
}

static void test_10bit_and_12bit_all_packings(void) {
    const uint32_t w = 13, h = 5;
    size_t samples = (size_t)w * h * 3;
    uint16_t *px = (uint16_t *)malloc(samples * sizeof(uint16_t));
    CHECK(px != NULL);

    dpx_packing_t packings[3] = {DPX_PACKING_PACKED, DPX_PACKING_FILLED_A, DPX_PACKING_FILLED_B};
    dpx_endian_t endians[2] = {DPX_ENDIAN_BIG, DPX_ENDIAN_LITTLE};
    uint8_t depths[2] = {10, 12};

    for (int d = 0; d < 2; ++d) {
        uint8_t depth = depths[d];
        uint16_t mask = (depth == 10) ? 0x3FFu : 0xFFFu;
        for (size_t i = 0; i < samples; ++i)
            px[i] = (uint16_t)((i * 73 + 17) & mask);

        for (int p = 0; p < 3; ++p) {
            for (int e = 0; e < 2; ++e) {
                dpx_header_t hdr;
                dpx_header_init(&hdr, w, h, DPX_DESC_RGB, depth, packings[p], endians[e]);

                uint8_t mem[8192];
                size_t written = 0;
                CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px) == DPX_OK);

                dpx_header_t out_hdr;
                void *decoded = NULL;
                size_t out_sz = 0;
                CHECK(dpx_read_memory(mem, written, &out_hdr, &decoded, &out_sz) == DPX_OK);
                CHECK(out_sz == samples * sizeof(uint16_t));
                CHECK(memcmp(px, decoded, out_sz) == 0);
                dpx_free(decoded);
            }
        }
    }
    free(px);
}

static void test_rle_float_double_1bit_ycbcr(void) {
    /* 1. RLE (8-bit RGB) */
    const uint32_t w = 16, h = 4;
    uint8_t px8[16 * 4 * 3];
    for (size_t i = 0; i < sizeof(px8); ++i)
        px8[i] = (i % 24 < 12) ? 77 : (uint8_t)(i & 0xFFu);

    dpx_header_t hdr;
    dpx_header_init(&hdr, w, h, DPX_DESC_RGB, 8, DPX_PACKING_PACKED, DPX_ENDIAN_BIG);
    hdr.image.elements[0].encoding = DPX_ENCODING_RLE;

    uint8_t mem[16384];
    size_t written = 0;
    CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px8) == DPX_OK);

    dpx_header_t out_hdr;
    void *dec = NULL;
    size_t out_sz = 0;
    CHECK(dpx_read_memory(mem, written, &out_hdr, &dec, &out_sz) == DPX_OK);
    CHECK(out_sz == sizeof(px8));
    CHECK(memcmp(px8, dec, sizeof(px8)) == 0);
    dpx_free(dec);

    /* 2. 32-bit float & 64-bit double (BE and LE) */
    float pxf[8 * 2 * 3];
    for (size_t i = 0; i < 48; ++i)
        pxf[i] = (float)i * 0.125f - 1.5f;
    dpx_header_init(&hdr, 8, 2, DPX_DESC_RGB, 32, DPX_PACKING_PACKED, DPX_ENDIAN_LITTLE);
    CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, pxf) == DPX_OK);
    CHECK(dpx_read_memory(mem, written, &out_hdr, &dec, &out_sz) == DPX_OK);
    CHECK(out_sz == sizeof(pxf));
    CHECK(memcmp(pxf, dec, sizeof(pxf)) == 0);
    dpx_free(dec);

    double pxd[4 * 2];
    for (size_t i = 0; i < 8; ++i)
        pxd[i] = (double)i * 1.25 - 3.0;
    dpx_header_init(&hdr, 4, 2, DPX_DESC_LUMINANCE, 64, DPX_PACKING_PACKED, DPX_ENDIAN_BIG);
    CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, pxd) == DPX_OK);
    CHECK(dpx_read_memory(mem, written, &out_hdr, &dec, &out_sz) == DPX_OK);
    CHECK(out_sz == sizeof(pxd));
    CHECK(memcmp(pxd, dec, sizeof(pxd)) == 0);
    dpx_free(dec);

    /* 3. 1-bit bilevel */
    uint8_t px1[10 * 3];
    for (size_t i = 0; i < sizeof(px1); ++i)
        px1[i] = (uint8_t)(i % 3 == 0 ? 1 : 0);
    dpx_header_init(&hdr, 10, 3, DPX_DESC_ALPHA, 1, DPX_PACKING_PACKED, DPX_ENDIAN_BIG);
    CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px1) == DPX_OK);
    CHECK(dpx_read_memory(mem, written, &out_hdr, &dec, &out_sz) == DPX_OK);
    CHECK(out_sz == sizeof(px1));
    CHECK(memcmp(px1, dec, sizeof(px1)) == 0);
    dpx_free(dec);

    /* 4. YCbCr 4:2:2 (100) and 4:4:4 (102) + eol_padding */
    uint8_t yuv422[6 * 2 * 2]; /* width=6 -> 6/2 * 4 = 12 samples/row */
    for (size_t i = 0; i < sizeof(yuv422); ++i)
        yuv422[i] = (uint8_t)(16 + i * 5);
    dpx_header_init(&hdr, 6, 2, DPX_DESC_CB_Y_CR_Y, 8, DPX_PACKING_PACKED, DPX_ENDIAN_BIG);
    hdr.image.elements[0].eol_padding = 4;
    CHECK(dpx_write_memory(mem, sizeof(mem), &written, &hdr, yuv422) == DPX_OK);
    CHECK(dpx_read_memory(mem, written, &out_hdr, &dec, &out_sz) == DPX_OK);
    CHECK(out_sz == sizeof(yuv422));
    CHECK(memcmp(yuv422, dec, sizeof(yuv422)) == 0);
    dpx_free(dec);
}

static void test_multi_element_and_user_data(void) {
    uint8_t mem[16384];
    mem_ctx_t wctx = {mem, sizeof(mem), 0, 0};
    dpx_io_t wio = {&wctx, NULL, mem_write, mem_seek};

    dpx_header_t hdr;
    dpx_header_init(&hdr, 4, 2, DPX_DESC_RGB, 8, DPX_PACKING_PACKED, DPX_ENDIAN_BIG);
    hdr.image.element_count = 2;
    hdr.image.elements[1] = hdr.image.elements[0];
    hdr.image.elements[1].descriptor = DPX_DESC_ALPHA;
    hdr.image.elements[1].bit_depth = 8;

    const char user_msg[] = "DalsaOriginUserMetadata123456789";
    hdr.file.user_size = (uint32_t)sizeof(user_msg);

    uint8_t rgb[4 * 2 * 3];
    uint8_t alpha[4 * 2];
    for (size_t i = 0; i < sizeof(rgb); ++i)
        rgb[i] = (uint8_t)(i + 10);
    for (size_t i = 0; i < sizeof(alpha); ++i)
        alpha[i] = (uint8_t)(200 + i);

    const void *elems[2] = {rgb, alpha};
    CHECK(dpx_write_elements_io(&wio, &hdr, elems, user_msg) == DPX_OK);

    mem_ctx_t rctx = {mem, wctx.max_written, 0, 0};
    dpx_io_t rio = {&rctx, mem_read, NULL, mem_seek};

    dpx_header_t out_hdr;
    void *dec0 = NULL, *dec1 = NULL, *udata = NULL;
    size_t sz0 = 0, sz1 = 0, usz = 0;

    CHECK(dpx_read_element_io(&rio, &out_hdr, 0, &dec0, &sz0) == DPX_OK);
    CHECK(sz0 == sizeof(rgb) && memcmp(rgb, dec0, sz0) == 0);

    rctx.pos = 0;
    CHECK(dpx_read_element_io(&rio, &out_hdr, 1, &dec1, &sz1) == DPX_OK);
    CHECK(sz1 == sizeof(alpha) && memcmp(alpha, dec1, sz1) == 0);

    CHECK(dpx_read_user_data_io(&rio, &out_hdr, &udata, &usz) == DPX_OK);
    CHECK(usz == sizeof(user_msg) && memcmp(user_msg, udata, usz) == 0);

    dpx_free(dec0);
    dpx_free(dec1);
    dpx_free(udata);
}

static void test_file_roundtrip_luminance(void) {
    const uint32_t w = 16, h = 8;
    size_t samples = (size_t)w * h;
    uint16_t *px = (uint16_t *)malloc(samples * sizeof(uint16_t));
    CHECK(px != NULL);
    for (size_t i = 0; i < samples; ++i)
        px[i] = (uint16_t)((i * 11) & 0x3FFu);

    const char *tmp_path = "test_dpx_luma.dpx";
    dpx_header_t hdr;
    dpx_header_init(&hdr, w, h, DPX_DESC_LUMINANCE, 10, DPX_PACKING_FILLED_A, DPX_ENDIAN_BIG);
    CHECK(dpx_write_file(tmp_path, &hdr, px) == DPX_OK);

    dpx_header_t out_hdr;
    void *decoded = NULL;
    size_t out_sz = 0;
    CHECK(dpx_read_file(tmp_path, &out_hdr, &decoded, &out_sz) == DPX_OK);
    CHECK(out_sz == samples * sizeof(uint16_t));
    CHECK(memcmp(px, decoded, out_sz) == 0);

    dpx_free(decoded);
    free(px);
    remove(tmp_path);
}

int main(void) {
    test_header_and_metadata();
    test_8bit_and_16bit_roundtrip();
    test_10bit_and_12bit_all_packings();
    test_rle_float_double_1bit_ycbcr();
    test_multi_element_and_user_data();
    test_file_roundtrip_luminance();
    printf("All libdpx tests passed.\n");
    return 0;
}
