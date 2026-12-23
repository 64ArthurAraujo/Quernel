#pragma once
#include <stdint.h>

// Manually include errno.h so that there is no need
// to go to all inclusions and also add errno.h.
// (need to remember to do this later)
#include "../errno.h" 

#define EINVSIG 500 /* Invalid file system signature */
#define EBADFS 501 /* The file system contain bad values, rendering it unmountable */


static char upper(char c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }

static inline uint16_t be16(const uint8_t *p) { return (p[0] << 8) | p[1]; }
static inline uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}
static inline uint64_t be64(const uint8_t *p)
{
    return ((uint64_t)be32(p) << 32) | be32(p + 4);
}