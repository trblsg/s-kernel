#ifndef S9_P1564_UPLOAD_H
#define S9_P1564_UPLOAD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#if defined(__aarch64__) || defined(__arm64__)
#include <arm_neon.h>
#endif
/* Copy only the valid bytes of a row. Match the former zeroed scratch
 * exactly, including partial alpha pixels and row padding. No tail read,
 * no page rounding, no direct GPU mapping of the producer. */
static inline void p1564_upload_row(uint8_t *to,const uint8_t *from,size_t row,size_t used,bool alpha,bool bgra){
    if(used>row)used=row;
    size_t at=0;
    if(!alpha){memcpy(to,from,used);at=used;}
    else{
        size_t whole=used&~(size_t)3;
#if defined(__aarch64__) || defined(__arm64__)
        const uint8_t b[16]={1,2,3,0,5,6,7,4,9,10,11,8,13,14,15,12};
        const uint8_t r[16]={3,2,1,0,7,6,5,4,11,10,9,8,15,14,13,12};
        uint8x16_t order=vld1q_u8(bgra?b:r);
        for(;whole-at>=16;at+=16)vst1q_u8(to+at,vqtbl1q_u8(vld1q_u8(from+at),order));
#endif
        for(;whole-at>=4;at+=4){
            to[at]=from[at+(bgra?1:3)];to[at+1]=from[at+2];
            to[at+2]=from[at+(bgra?3:1)];to[at+3]=from[at];
        }
    }
    memset(to+at,0,row-at);
}
static inline bool p1564_upload_span(size_t row,size_t height,size_t width,unsigned pixel){
    return row && height && width && pixel && row<=SIZE_MAX/height && width<=SIZE_MAX/pixel;
}
#endif
