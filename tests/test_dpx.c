#include "dpx.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_header_and_metadata(void) {
    dpx_header_t hdr;
    dpx_header_init(&hdr, 1920, 1080, DPX_DESC_RGB, 10, DPX_PACKING_FILLED_A, DPX_ENDIAN_BIG);
    dpx_header_set_file_name(&hdr, "shot_001.dpx");
    dpx_header_set_creator(&hdr, "libdpx-test");
    dpx_header_set_project(&hdr, "FeatureFilm");
    dpx_header_set_copyright(&hdr, "MIT");
    dpx_header_set_create_time(&hdr, "2026:12:31:12:00:00Z");

    uint8_t buf[DPX_MIN_HEADER_SIZE];
    assert(dpx_header_encode(&hdr, buf, sizeof(buf)) == DPX_OK);
    assert(buf[0] == 'S' && buf[1] == 'D' && buf[2] == 'P' && buf[3] == 'X');

    dpx_header_t out_hdr;
    assert(dpx_header_decode(&out_hdr, buf, sizeof(buf)) == DPX_OK);
    assert(out_hdr.endian == DPX_ENDIAN_BIG);
    assert(out_hdr.image.pixels_per_line == 1920);
    assert(out_hdr.image.lines_per_element == 1080);
    assert(strcmp(out_hdr.file.file_name, "shot_001.dpx") == 0);
    assert(strcmp(out_hdr.file.creator, "libdpx-test") == 0);
    assert(strcmp(out_hdr.file.project, "FeatureFilm") == 0);

    buf[0] = 'B';
    assert(dpx_header_decode(&out_hdr, buf, sizeof(buf)) == DPX_ERR_BAD_MAGIC);
}

static void test_8bit_and_16bit_roundtrip(void) {
    const uint32_t w = 11, h = 7;
    dpx_endian_t endians[2] = { DPX_ENDIAN_BIG, DPX_ENDIAN_LITTLE };

    /* 8-bit RGBA */
    size_t bytes8 = (size_t)w * h * 4;
    uint8_t *px8 = (uint8_t *)malloc(bytes8);
    assert(px8 != NULL);
    for (size_t i = 0; i < bytes8; ++i) px8[i] = (uint8_t)((i * 37) & 0xFFu);

    for (int e = 0; e < 2; ++e) {
        dpx_header_t hdr;
        dpx_header_init(&hdr, w, h, DPX_DESC_RGBA, 8, DPX_PACKING_PACKED, endians[e]);

        uint8_t mem[8192];
        size_t written = 0;
        assert(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px8) == DPX_OK);

        dpx_header_t out_hdr;
        void *decoded = NULL;
        size_t out_sz = 0;
        assert(dpx_read_memory(mem, written, &out_hdr, &decoded, &out_sz) == DPX_OK);
        assert(out_hdr.endian == endians[e]);
        assert(out_sz == bytes8);
        assert(memcmp(px8, decoded, bytes8) == 0);
        dpx_free(decoded);
    }
    free(px8);

    /* 16-bit RGB */
    size_t samples16 = (size_t)w * h * 3;
    uint16_t *px16 = (uint16_t *)malloc(samples16 * 2);
    assert(px16 != NULL);
    for (size_t i = 0; i < samples16; ++i) px16[i] = (uint16_t)((i * 997) & 0xFFFFu);

    for (int e = 0; e < 2; ++e) {
        dpx_header_t hdr;
        dpx_header_init(&hdr, w, h, DPX_DESC_RGB, 16, DPX_PACKING_PACKED, endians[e]);

        uint8_t mem[8192];
        size_t written = 0;
        assert(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px16) == DPX_OK);

        dpx_header_t out_hdr;
        void *decoded = NULL;
        size_t out_sz = 0;
        assert(dpx_read_memory(mem, written, &out_hdr, &decoded, &out_sz) == DPX_OK);
        assert(out_sz == samples16 * 2);
        assert(memcmp(px16, decoded, out_sz) == 0);
        dpx_free(decoded);
    }
    free(px16);
}

static void test_10bit_and_12bit_all_packings(void) {
    const uint32_t w = 13, h = 5;
    size_t samples = (size_t)w * h * 3;
    uint16_t *px = (uint16_t *)malloc(samples * sizeof(uint16_t));
    assert(px != NULL);

    dpx_packing_t packings[3] = { DPX_PACKING_PACKED, DPX_PACKING_FILLED_A, DPX_PACKING_FILLED_B };
    dpx_endian_t endians[2] = { DPX_ENDIAN_BIG, DPX_ENDIAN_LITTLE };
    uint8_t depths[2] = { 10, 12 };

    for (int d = 0; d < 2; ++d) {
        uint8_t depth = depths[d];
        uint16_t mask = (depth == 10) ? 0x3FFu : 0xFFFu;
        for (size_t i = 0; i < samples; ++i) px[i] = (uint16_t)((i * 73 + 17) & mask);

        for (int p = 0; p < 3; ++p) {
            for (int e = 0; e < 2; ++e) {
                dpx_header_t hdr;
                dpx_header_init(&hdr, w, h, DPX_DESC_RGB, depth, packings[p], endians[e]);

                uint8_t mem[8192];
                size_t written = 0;
                assert(dpx_write_memory(mem, sizeof(mem), &written, &hdr, px) == DPX_OK);

                dpx_header_t out_hdr;
                void *decoded = NULL;
                size_t out_sz = 0;
                assert(dpx_read_memory(mem, written, &out_hdr, &decoded, &out_sz) == DPX_OK);
                assert(out_sz == samples * sizeof(uint16_t));
                assert(memcmp(px, decoded, out_sz) == 0);
                dpx_free(decoded);
            }
        }
    }
    free(px);
}

static void test_file_roundtrip_luminance(void) {
    const uint32_t w = 16, h = 8;
    size_t samples = (size_t)w * h;
    uint16_t *px = (uint16_t *)malloc(samples * sizeof(uint16_t));
    assert(px != NULL);
    for (size_t i = 0; i < samples; ++i) px[i] = (uint16_t)((i * 11) & 0x3FFu);

    const char *tmp_path = "test_dpx_luma.dpx";
    dpx_header_t hdr;
    dpx_header_init(&hdr, w, h, DPX_DESC_LUMINANCE, 10, DPX_PACKING_FILLED_A, DPX_ENDIAN_BIG);
    assert(dpx_write_file(tmp_path, &hdr, px) == DPX_OK);

    dpx_header_t out_hdr;
    void *decoded = NULL;
    size_t out_sz = 0;
    assert(dpx_read_file(tmp_path, &out_hdr, &decoded, &out_sz) == DPX_OK);
    assert(out_sz == samples * sizeof(uint16_t));
    assert(memcmp(px, decoded, out_sz) == 0);

    dpx_free(decoded);
    free(px);
    remove(tmp_path);
}

int main(void) {
    test_header_and_metadata();
    test_8bit_and_16bit_roundtrip();
    test_10bit_and_12bit_all_packings();
    test_file_roundtrip_luminance();
    printf("All libdpx tests passed.\n");
    return 0;
}
