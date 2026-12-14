/* SPDX-License-Identifier: MIT
 * S9 P0: four independent 64-bit streams to checksum ALL IOSurface bytes.
 *
 * The old single-dependency hash reads an 8-byte word, multiplies,
 * shifts and XORs before it can begin the next word. The new fast path
 * advances FOUR independent accumulators per 32-byte block, allowing
 * the arm64 backend to overlap the multiplies and memory operations.
 * A straightforward scalar reference computes the EXACT SAME digest.
 *
 * This is a 64-bit NON-CRYPTOGRAPHIC checksum, not a promise of
 * collision-free change detection. The old hash was probabilistic too
 * and skipped a trailing 1..7 bytes; P0 covers those trailing bytes.
 *
 * The digest scheme must match the stored per-surface sum. P12.3.1
 * explicitly tags the scheme and forces refresh on migration; the scalar
 * and fast 4-lane implementations remain byte-for-byte equivalent.
 */
#ifndef S9_IOSHASH4_H
#define S9_IOSHASH4_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define S9_IOSHASH4_MULT UINT64_C(0x9e3779b97f4a7c15)
static inline uint64_t s9_ioshash4_step(uint64_t h, uint64_t word, unsigned bytes) {
    h = (h ^ word ^ ((uint64_t)bytes << 56)) * S9_IOSHASH4_MULT;
    return h ^ (h >> 29);
}
static inline void s9_ioshash4_init(uint64_t lane[4], size_t size) {
    lane[0] = UINT64_C(0x243f6a8885a308d3) ^ (uint64_t)size;
    lane[1] = UINT64_C(0x13198a2e03707344) ^ ((uint64_t)size << 1);
    lane[2] = UINT64_C(0xa4093822299f31d0) ^ ((uint64_t)size << 2);
    lane[3] = UINT64_C(0x082efa98ec4e6c89) ^ ((uint64_t)size << 3);
}
static inline uint64_t s9_ioshash4_finish(const uint64_t lane[4], size_t size) {
    uint64_t out = ((uint64_t)size ^ UINT64_C(0x452821e638d01377));
    for (unsigned i = 0; i < 4; ++i) {
        out = (out ^ lane[i]) * UINT64_C(0xbf58476d1ce4e5b9);
        out ^= out >> 31;
    }
    return out;
}
/* Portable C11 reference used by tests and on-device sampled verification. */
static inline uint64_t s9_ioshash4_reference(const void *data, size_t size) {
    const uint8_t *base = (const uint8_t *)data;
    uint64_t lane[4];
    s9_ioshash4_init(lane, size);
    for (size_t at = 0, index = 0; at < size; ++index) {
        size_t take = size - at < 8 ? size - at : 8;
        uint64_t word = 0;
        memcpy(&word, base + at, take);
        lane[index & 3] = s9_ioshash4_step(lane[index & 3], word, (unsigned)take);
        at += take;
    }
    return s9_ioshash4_finish(lane, size);
}
/* Fast implementation: four independent loads and hash lanes per chunk. */
static inline uint64_t s9_ioshash4_fast(const void *data, size_t size) {
    const uint8_t *base = (const uint8_t *)data;
    uint64_t lane[4];
    size_t at = 0;
    unsigned index = 0;
    s9_ioshash4_init(lane, size);
    for (; size - at >= 32; at += 32) {
        uint64_t w0, w1, w2, w3;
        memcpy(&w0, base + at, 8);
        memcpy(&w1, base + at + 8, 8);
        memcpy(&w2, base + at + 16, 8);
        memcpy(&w3, base + at + 24, 8);
        lane[0] = s9_ioshash4_step(lane[0], w0, 8);
        lane[1] = s9_ioshash4_step(lane[1], w1, 8);
        lane[2] = s9_ioshash4_step(lane[2], w2, 8);
        lane[3] = s9_ioshash4_step(lane[3], w3, 8);
    }
    for (; at < size; index++) {
        const size_t take = size - at < 8 ? size - at : 8;
        uint64_t word = 0;
        memcpy(&word, base + at, take);
        lane[index & 3] = s9_ioshash4_step(lane[index & 3], word, (unsigned)take);
        at += take;
    }
    return s9_ioshash4_finish(lane, size);
}
/* P1550: same digest, four 32B steps per loop. No read beyond size,
 * no seed-based skipping and no change to the existing tail semantics.
 * Separate entry permits c49 rollback and target timing comparison. */
static inline uint64_t s9_ioshash4_unroll(const void *data,size_t size){
    const uint8_t *base=(const uint8_t *)data;
    uint64_t lane[4];
    size_t at=0;unsigned index=0;
    s9_ioshash4_init(lane,size);
    for(;size-at>=128;at+=128){
#define S9_HASH4_BLOCK(o) do { \
    uint64_t w0,w1,w2,w3; \
    memcpy(&w0,base+at+(o),8);memcpy(&w1,base+at+(o)+8,8); \
    memcpy(&w2,base+at+(o)+16,8);memcpy(&w3,base+at+(o)+24,8); \
    lane[0]=s9_ioshash4_step(lane[0],w0,8);lane[1]=s9_ioshash4_step(lane[1],w1,8); \
    lane[2]=s9_ioshash4_step(lane[2],w2,8);lane[3]=s9_ioshash4_step(lane[3],w3,8); \
} while(0)
        S9_HASH4_BLOCK(0);S9_HASH4_BLOCK(32);S9_HASH4_BLOCK(64);S9_HASH4_BLOCK(96);
    }
    for(;size-at>=32;at+=32){S9_HASH4_BLOCK(0);}
#undef S9_HASH4_BLOCK
    for(;at<size;index++){
        size_t take=size-at<8?size-at:8;
        uint64_t word=0;memcpy(&word,base+at,take);
        lane[index&3]=s9_ioshash4_step(lane[index&3],word,(unsigned)take);
        at+=take;
    }
    return s9_ioshash4_finish(lane,size);
}
/* P1579 experiment: 64-byte loop, four explicit accumulators, same
 * byte span, same word order and exact same final digest. Unlike P1550
 * the candidate uses only two 32-byte blocks per loop. The caller
 * limits selection to alternating observed large hashes. */
static inline __attribute__((unused)) uint64_t s9_ioshash4_pair79(const void *data,size_t size){
    const uint8_t *base=(const uint8_t *)data;
    uint64_t lane[4];size_t at=0;unsigned index=0;
    s9_ioshash4_init(lane,size);
    uint64_t a=lane[0],b=lane[1],c=lane[2],d=lane[3];
#define S9_HASH79_BLOCK(off) do { \
    uint64_t w0,w1,w2,w3; \
    memcpy(&w0,base+at+(off),8);memcpy(&w1,base+at+(off)+8,8); \
    memcpy(&w2,base+at+(off)+16,8);memcpy(&w3,base+at+(off)+24,8); \
    a=s9_ioshash4_step(a,w0,8);b=s9_ioshash4_step(b,w1,8); \
    c=s9_ioshash4_step(c,w2,8);d=s9_ioshash4_step(d,w3,8); \
} while(0)
    for(;size-at>=64;at+=64){S9_HASH79_BLOCK(0);S9_HASH79_BLOCK(32);}
    for(;size-at>=32;at+=32){S9_HASH79_BLOCK(0);}
#undef S9_HASH79_BLOCK
    lane[0]=a;lane[1]=b;lane[2]=c;lane[3]=d;
    for(;at<size;index++){
        size_t take=size-at<8?size-at:8;
        uint64_t word=0;memcpy(&word,base+at,take);
        lane[index&3]=s9_ioshash4_step(lane[index&3],word,(unsigned)take);
        at+=take;
    }
    return s9_ioshash4_finish(lane,size);
}
#endif
