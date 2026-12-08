/* P1543: render-thread-only, independent wake totals. No GL state changes.
 * A partial frame, counter regression, or missing edge is not a zero sample. */
#ifndef S9_P1543_WAKE_H
#define S9_P1543_WAKE_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
enum { W_FRAMES,W_BLIT,W_FINISH,W_FENCE,W_FLUSH,W_UPLOAD_N,W_UPLOAD_BYTES,
 W_HASH_BYTES,W_HASH_US,W_DRAW,W_PRESENT,W_SYNC,W_COPY,W_STAGE_N,W_CPU_N,W_CPU_US,W_PAIRED_WALL,
 W_G2_ATTEMPTS,W_G2_CANDIDATES,W_G2_SKIP,W_G2_EXEC,W_SHARE_OK,W_INVERT,W_SHARE_BACKEND,W_MIRROR_OK,
 W_READBACK_N,W_READBACK_BYTES,W_TARGET_DIRECT,W_TARGET_MIRROR,W_TARGET_COPY,W_TARGET_INVERT,W_BLUR,W_N };
struct s9_p1543_wake {
 uint64_t start,until,first,last,report_at,poll_at;
 unsigned gen,closed,partial,frame_live,instance;
 uint64_t base[W_N],sum[W_N],extra[W_N];
};
static inline bool s9_p1543_accumulate(struct s9_p1543_wake *w,const uint64_t *end,uint64_t at){
 if(!w->frame_live)return false;
 w->frame_live=0;
 if(at>w->until || at<w->first){w->partial++;return false;}
 for(unsigned i=0;i<W_N;i++)if(end[i]<w->base[i]){w->partial++;return false;}
 for(unsigned i=0;i<W_N;i++)w->sum[i]+=end[i]-w->base[i]+w->extra[i];
 w->last=at;return true;
}
#endif
