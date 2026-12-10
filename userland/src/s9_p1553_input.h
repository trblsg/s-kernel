#ifndef S9_P1553_INPUT_H
#define S9_P1553_INPUT_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define P1553_BATCH 8u
/* A read may return fewer records than requested. Only whole records
 * are processed; an unexpected partial record terminates like old ABI. */
static inline unsigned p1553_records(long bytes,size_t record,unsigned capacity){
    if(bytes<=0 || !record || (size_t)bytes%record || (size_t)bytes/record>capacity)return 0;
    return (unsigned)((size_t)bytes/record);
}
struct p1553_wrap_request {uint64_t address;uint32_t width,height,format,bpe,stride,size;};
/* Exact known wrap selector/shape, only large BGRA candidates.
 * No reading pixels, changing a pointer, or guessing another ABI. */
static inline bool p1553_wrap_candidate(const struct p1553_wrap_request *r){
    return r->address && r->size>=1048576u && r->format==0x42475241u && r->bpe==4 &&
        r->width && r->height && (uint64_t)r->width*4<=r->stride &&
        (uint64_t)(r->height-1)*r->stride+(uint64_t)r->width*4<=r->size &&
        r->address<=UINT64_MAX-r->size;
}
/* Result is the pinned MiniIOSurface reply: sid/geometry at 0x18..0x30.
 * Require exact geometry before correlating with kernel provenance. */
static inline bool p1553_wrap_result(const struct p1553_wrap_request *r,const uint32_t out[7]){
    return out[0] && out[1]==r->size && out[2]==r->width && out[3]==r->height &&
        out[4]==r->stride && out[5]==0 && out[6]==r->format;
}
static inline bool p1553_region_contains(uint64_t base,uint64_t size,uint64_t address,uint64_t length){
    return base<=address && address-base<=size && length<=size-(address-base);
}
#endif
