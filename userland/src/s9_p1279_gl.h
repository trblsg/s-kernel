/* Rev9 bounded, context-local accumulators. No policy decisions. */
#ifndef S9_P1279_GL_H
#define S9_P1279_GL_H
#include <stdint.h>
#include <string.h>
/* Timing only: independently subsample each legacy diagnostic stream
 * when explicit stride256 is selected. Never used by freshness decisions. */
static inline int s9_p1526_diag_sample(int selected,unsigned stride,unsigned *serial){
    if(!selected)return 0;
    return stride!=256u || (((*serial)++&7u)==0);
}
enum {P9_SHARE_OK,P9_SHARE_DISABLED,P9_INVERT,P9_ALPHA,P9_FORMAT,P9_PLANE,P9_DIMENSIONS,P9_SHARE_BACKEND,
      P9_MIRROR_DISABLED,P9_MIRROR_NOT_TARGET,P9_MIRROR_BACKEND,P9_MIRROR_OK,P9_SHARE_REASONS};
struct s9_p1279_gl {
    uint64_t first,last,wall,max_wall,attach,zero_wall,zero_hash_bytes,zero_hash_us;
    uint64_t hash_bytes,hash_us,frame_hash_bytes,frame_hash_us,cpu,paired_wall;
    uint64_t p1522_timed_bytes;
    uint32_t p1522_hash_n,p1522_timed_n;
    uint64_t share_bytes[P9_SHARE_REASONS],share_us[P9_SHARE_REASONS];
    uint64_t upload_bytes,lock_us,convert_us,teximage_us;
    uint64_t p13_draw,p13_present,p13_sync,p13_copy,p13_stage_wall,p13_first_us,p13_refill_us;
    uint32_t p13_stage_n,p13_stage_invalid,p13_first_n,p13_refill_n;
    uint64_t p14_arrays_native,p14_arrays_other,p14_elements_native,p14_elements_other;
    uint32_t p14_draw_serial,p14_arrays_n,p14_elements_n,p14_hash_reason[6];
    uint32_t frames,zero_frames,hash_same,hash_dirty,cpu_n,share_n[P9_SHARE_REASONS];
    uint32_t upload_n,flush_n,finish_n,fence_n,blit_n;
    uint32_t backend_n[9],backend_last_error;
    uint32_t seed_changed_refill,same_seed_hash_same,same_seed_hash_dirty,hash_initial,hash_other;
    uint32_t import_stage_n[8];
    uint64_t seed_hash_bytes[4],seed_hash_us[4];
    uint64_t backend_bytes[9];
    uint64_t p11_compare_bytes,p11_compare_us,p11_snapshot_bytes,p11_snapshot_us,p11_skip_bytes;
    uint32_t p11_compare_n,p11_equal,p11_dirty,p11_snapshots,p11_budget_denied,p11_skips,p11_audit_dirty,p12_checks,p12_upload_denied,p12_switches;
};
static inline void s9_p1279_begin(struct s9_p1279_gl *p,uint64_t now){if(!p->first)p->first=now;}
static inline void s9_p1279_hash(struct s9_p1279_gl *p,uint64_t bytes,uint64_t us,int same){
    p->hash_bytes+=bytes;p->hash_us+=us;p->frame_hash_bytes+=bytes;p->frame_hash_us+=us;
    if(same)p->hash_same++;else p->hash_dirty++;
}
static inline void s9_p1279_share(struct s9_p1279_gl *p,unsigned reason,uint64_t bytes,uint64_t us){
    if(reason>=P9_SHARE_REASONS)return;
    p->share_n[reason]++;p->share_bytes[reason]+=bytes;p->share_us[reason]+=us;
}
static inline void s9_p1279_backend(struct s9_p1279_gl *p,unsigned status,uint64_t bytes){
    unsigned stage=(status>>17)&7u;
    p->import_stage_n[stage]++;
    status&=0x1ffffu;
    unsigned bucket=status<8?status:8;p->backend_n[bucket]++;p->backend_bytes[bucket]+=bytes;p->backend_last_error=status;
}
static inline void s9_p1279_frame(struct s9_p1279_gl *p,uint64_t now,uint64_t wall,uint64_t attach,unsigned uploads,int valid,uint64_t cpu,uint64_t paired){
    if(!p->first)p->first=now;
    p->last=now;p->frames++;p->wall+=wall;p->attach+=attach;if(wall>p->max_wall)p->max_wall=wall;
    if(!uploads){p->zero_frames++;p->zero_wall+=wall;p->zero_hash_bytes+=p->frame_hash_bytes;p->zero_hash_us+=p->frame_hash_us;}
    p->frame_hash_bytes=p->frame_hash_us=0;
    if(valid && cpu<=paired){p->cpu_n++;p->cpu+=cpu;p->paired_wall+=paired;}
}
static inline int s9_p1279_report_due(const struct s9_p1279_gl *p,uint64_t now){return p->frames && now>=p->first && now-p->first>=5000000u;}
static inline void s9_p1279_reset(struct s9_p1279_gl *p,uint64_t now){memset(p,0,sizeof(*p));p->first=now;}
#endif
