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
 W_READBACK_N,W_READBACK_BYTES,W_TARGET_DIRECT,W_TARGET_MIRROR,W_TARGET_COPY,W_TARGET_INVERT,W_BLUR,
 W_SAME_SEED,W_DIRTY_SEED,W_SAME_BYTES,W_SAME_US,W_COMPARE_N,W_COMPARE_BYTES,W_COMPARE_US,W_EQUAL,W_SNAPSHOT_BYTES,W_SNAPSHOT_US,W_AUDIT_DIRTY,W_G2_INVALID,W_G2_DIFFERENT,W_G2_CLIENT_SAME,W_G2_UNIT_MISMATCH,W_MODE0,W_MODE1,W_MODE2,W_MIRROR_US,W_MIRROR_BYTES,W_DIRECT_GEOM_OK,W_DIRECT_INVERT,W_DIRECT_OTHER,W_FBO_PROBE,W_FBO_BAD,W_N };
/* Bounded copied-sampling-texture identities; no pointers or pixel data. */
#define P1544_SURFACES 8u
struct s9_p1544_surface {
 uint32_t id,texture,status;
 uint64_t span,hash_n,hash_bytes,hash_us,same,dirty,compare_n,compare_bytes,compare_us,equal,snapshot_bytes,snapshot_us;
};
static inline struct s9_p1544_surface *s9_p1544_surface_slot(struct s9_p1544_surface *rows,uint32_t id,uint32_t texture,uint32_t status,uint64_t span){
 if(!id)return NULL;
 for(unsigned i=0;i<P1544_SURFACES;i++){
  if(!rows[i].id){rows[i].id=id;rows[i].texture=texture;rows[i].status=status;rows[i].span=span;}
  if(rows[i].id==id && rows[i].texture==texture && rows[i].status==status && rows[i].span==span)return &rows[i];
 }
 return NULL;
}
struct s9_p1543_wake {
 uint64_t start,until,first,last,report_at,poll_at;
 unsigned gen,closed,partial,frame_live,instance,checkpoint_frames,frame_mode;
 uint64_t base[W_N],sum[W_N],extra[W_N];
 struct s9_p1544_surface frame_surfaces[P1544_SURFACES],surfaces[P1544_SURFACES];
 uint64_t frame_surface_dropped,surface_dropped;
};
static inline bool s9_p1543_accumulate(struct s9_p1543_wake *w,const uint64_t *end,uint64_t at){
 if(!w->frame_live)return false;
 w->frame_live=0;
 if(at>w->until || at<w->first){w->partial++;return false;}
 for(unsigned i=0;i<W_N;i++)if(end[i]<w->base[i]){w->partial++;return false;}
 for(unsigned i=0;i<W_N;i++)w->sum[i]+=end[i]-w->base[i]+w->extra[i];
 w->surface_dropped+=w->frame_surface_dropped;
 for(unsigned i=0;i<P1544_SURFACES && w->frame_surfaces[i].id;i++){
  const struct s9_p1544_surface *a=&w->frame_surfaces[i];
  struct s9_p1544_surface *z=s9_p1544_surface_slot(w->surfaces,a->id,a->texture,a->status,a->span);
  if(!z){w->surface_dropped++;continue;}
  z->hash_n+=a->hash_n;z->hash_bytes+=a->hash_bytes;z->hash_us+=a->hash_us;z->same+=a->same;z->dirty+=a->dirty;
  z->compare_n+=a->compare_n;z->compare_bytes+=a->compare_bytes;z->compare_us+=a->compare_us;z->equal+=a->equal;
  z->snapshot_bytes+=a->snapshot_bytes;z->snapshot_us+=a->snapshot_us;
 }
 w->last=at;return true;
}
#endif
