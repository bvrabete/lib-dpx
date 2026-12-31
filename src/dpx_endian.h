#ifndef DPX_ENDIAN_H
#define DPX_ENDIAN_H

#include <stdint.h>
#include <string.h>

static inline uint16_t dpx_read_u16(const uint8_t *p, int little_endian) {
    if (little_endian) {
        return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
    }
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline uint32_t dpx_read_u32(const uint8_t *p, int little_endian) {
    if (little_endian) {
        return (uint32_t)p[0] |
               ((uint32_t)p[1] << 8) |
               ((uint32_t)p[2] << 16) |
               ((uint32_t)p[3] << 24);
    }
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           (uint32_t)p[3];
}

static inline float dpx_read_f32(const uint8_t *p, int little_endian) {
    uint32_t u = dpx_read_u32(p, little_endian);
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static inline void dpx_write_u16(uint8_t *p, uint16_t v, int little_endian) {
    if (little_endian) {
        p[0] = (uint8_t)(v & 0xFFu);
        p[1] = (uint8_t)((v >> 8) & 0xFFu);
    } else {
        p[0] = (uint8_t)((v >> 8) & 0xFFu);
        p[1] = (uint8_t)(v & 0xFFu);
    }
}

static inline void dpx_write_u32(uint8_t *p, uint32_t v, int little_endian) {
    if (little_endian) {
        p[0] = (uint8_t)(v & 0xFFu);
        p[1] = (uint8_t)((v >> 8) & 0xFFu);
        p[2] = (uint8_t)((v >> 16) & 0xFFu);
        p[3] = (uint8_t)((v >> 24) & 0xFFu);
    } else {
        p[0] = (uint8_t)((v >> 24) & 0xFFu);
        p[1] = (uint8_t)((v >> 16) & 0xFFu);
        p[2] = (uint8_t)((v >> 8) & 0xFFu);
        p[3] = (uint8_t)(v & 0xFFu);
    }
}

static inline void dpx_write_f32(uint8_t *p, float f, int little_endian) {
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    dpx_write_u32(p, u, little_endian);
}

#endif /* DPX_ENDIAN_H */
