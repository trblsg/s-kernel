#ifndef HAKIOS_P1553_LIFECYCLE_H
#define HAKIOS_P1553_LIFECYCLE_H
#include <stdint.h>
#include <stdbool.h>
/* Raw status, not a read-to-clear IRQ or a POR handler. A boot POR
 * value can persist. A new message or read failure after baseline
 * invalidates source permission for this boot. No IC reset or rearm. */
struct p1553_lifecycle {
    bool seen,blocked;
    uint8_t sysmsg,pdmsg;
    unsigned changes,por_edges,hardreset_edges,invalid;
};
static inline bool p1553_lifecycle_note(struct p1553_lifecycle *s,bool valid,uint8_t sysmsg,uint8_t pdmsg){
    if(!valid){
        if(s->invalid<0xffffffffu)s->invalid++;
        if(s->seen)s->blocked=true;
        return false;
    }
    if(s->seen && (s->sysmsg!=sysmsg || s->pdmsg!=pdmsg)){
        if(s->changes<0xffffffffu)s->changes++;
        if(s->sysmsg!=sysmsg && sysmsg==5 && s->por_edges<0xffffffffu)s->por_edges++;
        if(s->pdmsg!=pdmsg && pdmsg==0x19 && s->hardreset_edges<0xffffffffu)s->hardreset_edges++;
        s->blocked=true;
    }
    s->seen=true;s->sysmsg=sysmsg;s->pdmsg=pdmsg;
    if((sysmsg!=0 && sysmsg!=5) || pdmsg!=0)s->blocked=true;
    return !s->blocked;
}
/* The sole USB worker drains UIC/CC/PD after its opcode work.
 * Ignore APCmdRes alone (bit7 UIC). Any other observed event or failed
 * drain invalidates an elevated lease's generation. No IRQ write/mask. */
static inline bool p1553_irq_changes(bool valid,uint8_t uic,uint8_t cc,uint8_t pd){
    return !valid || (uic&0x7fu) || cc || pd;
}
/* Exact P1553 block predicates, expose reason separately from raw IRQ.
 * Initial latch is not proof of live fault; do not waive the block. */
static inline unsigned p1554_irq_reason(bool valid,bool baseline,uint8_t uic,uint8_t cc,uint8_t pd,uint8_t sysmsg,uint8_t pdmsg){
    return (!valid?1u:0u)|((uic&0x40u) && sysmsg!=0 && (baseline || sysmsg!=5)?2u:0u)|
        ((pd&0x80u) && pdmsg!=0?4u:0u)|(cc&0xb0u?8u:0u);
}
/* Samsung max77705_vconnsc_irq interprets ConnStat as WATER/DRY.
 * This class is only an observed state, never permission to clear fault. */
static inline unsigned p1554_water_class(bool valid,uint8_t irq_cc,uint8_t cc1){
    if(!valid)return 3u;
    if(!(irq_cc&0x10u))return 0u;
    return (cc1&2u)?2u:1u;
}
/* Vendor VCONNSC reports WATER/DRY via ConnStat. An initial DRY
 * notification alone need not permanently poison a coherent source.
 * Do not waive any concurrent live fault, VSAFE0V, or other IRQ.
 * Hard reset in sink is quarantine, not a source-side VBUS toggle. */
static inline unsigned p1555_irq_reason(bool valid,bool baseline,uint8_t uic,uint8_t cc,uint8_t pd,uint8_t sysmsg,uint8_t pdmsg,uint8_t cc0,uint8_t cc1){
    unsigned reason=p1554_irq_reason(valid,baseline,uic,cc,pd,sysmsg,pdmsg);
    unsigned pin=cc0>>6,rp=(cc0>>4)&3u;
    bool coherent=(cc0&7u)==1u && (pin==1u || pin==2u) && rp && !(cc1&0x3eu);
    if(valid && !baseline && reason==8u && (cc&0xb0u)==0x10u && coherent &&
       p1554_water_class(valid,cc,cc1)==1u)return 0;
    return reason;
}
/* Vendor CCStat enumeration in max77705.h. Observation only:
 * 0 no connection, 1 sink, 2 source, 3..7 other, 4 invalid class. */
static inline unsigned p1565_cc_class(bool valid,uint8_t cc0){
    if(!valid)return 4u;
    unsigned state=cc0&7u;
    return state<=2u?state:3u;
}
#endif
