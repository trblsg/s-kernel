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
#endif
