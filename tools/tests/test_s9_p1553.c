#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1553_lifecycle.h"
#include "../../userland/src/s9_p1553_input.h"
int main(void){
    struct p1553_lifecycle s={0};
    assert(p1553_lifecycle_note(&s,true,5,0));
    assert(p1553_lifecycle_note(&s,true,5,0));
    assert(s.changes==0 && s.por_edges==0);
    assert(!p1553_lifecycle_note(&s,true,5,0x19));
    assert(s.blocked && s.hardreset_edges==1 && s.changes==1);
    assert(!p1553_lifecycle_note(&s,true,5,0));
    s=(struct p1553_lifecycle){0};
    assert(p1553_lifecycle_note(&s,true,0,0));
    assert(!p1553_lifecycle_note(&s,true,5,0) && s.por_edges==1);
    assert(p1553_irq_changes(false,0,0,0));
    assert(!p1553_irq_changes(true,0x80,0,0));
    assert(p1553_irq_changes(true,0x40,0,0));
    assert(p1553_irq_changes(true,0,0x40,0));
    assert(p1553_irq_changes(true,0,0,0x80));
    for(unsigned n=1;n<=8;n++)assert(p1553_records(n*32,32,8)==n);
    assert(!p1553_records(33,32,8));assert(!p1553_records(288,32,8));
    assert(!p1553_records(-1,32,8));assert(!p1553_records(0,32,8));
    struct p1553_wrap_request r={0x10000,1271,1823,0x42475241,4,5088,9275420};
    assert(sizeof(r)==32 && p1553_wrap_candidate(&r));
    uint32_t out[7]={129,9275420,1271,1823,5088,0,0x42475241};
    assert(p1553_wrap_result(&r,out));
    out[1]++;assert(!p1553_wrap_result(&r,out));
    assert(p1553_region_contains(0x10000,0x1000000,r.address,r.size));
    assert(!p1553_region_contains(0x10000,r.size-1,r.address,r.size));
    assert(!p1553_region_contains(0x11000,0x1000000,r.address,r.size));
    r.address=UINT64_MAX-1;assert(!p1553_wrap_candidate(&r));
    puts("PASS P1553 lifecycle, exact wrap ABI, VM extent and batch record validation");
    return 0;
}
