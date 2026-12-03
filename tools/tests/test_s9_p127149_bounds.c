#include <assert.h>
#include <stdio.h>
#include "../../drivers/soc/exynos/hakios.p127149_bounds.h"
int main(void){
    const uint32_t m[]={2094000,2093000,2002000,1794000,1539000,1352000,1014000,845000,676000,546000,421000};
    const uint32_t i[]={534000,400000,336000,267000,178000,107000};
    const uint32_t f[]={336000,200000,73000};
    struct p545_ect_snapshot e={0};
    e.mif_n=10;e.int_n=6;
    for(unsigned j=0;j<10;j++)e.mif[j]=(struct p545_ect_pair){m[j+1],j<3?400000:j<5?336000:107000};
    for(unsigned j=0;j<6;j++)e.intr[j]=(struct p545_ect_pair){i[j],j==0?200000:73000};
    struct p149_bound r=p149_bound_cap(&e,m,11,i,6,f,3,2094000,336000);
    assert(!r.valid && r.missing==2094000);
    r=p149_bound_cap(&e,m,11,i,6,f,3,2093000,336000);
    assert(r.valid && r.floor==400000 && r.mask==3);
    r=p149_bound_cap(&e,m,11,i,6,f,3,1352000,336000);
    assert(r.valid && r.floor==336000 && r.mask==7);
    r=p149_bound_cap(&e,m,11,i,6,f,3,1014000,336000);
    assert(r.valid && r.floor==107000 && r.mask==63);
    r=p149_bound_cap(&e,m,11,i,6,f,3,1014000,73000);
    assert(r.valid && r.mask==62);
    assert(!p149_bound_cap(&e,m,11,i,6,f,3,1014000,123000).valid);
    assert(!p149_bound_cap(&e,m,11,i,6,f,3,1014001,336000).valid);
    e.mif[7].master=675000;
    r=p149_bound_cap(&e,m,11,i,6,f,3,1014000,336000);
    assert(!r.valid && r.missing==676000);
    puts("P127149 conditional bounds: PASS");
}
