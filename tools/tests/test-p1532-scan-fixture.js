const fs=require('node:fs'),path=require('node:path');
const h=fs.readFileSync(path.resolve(__dirname,'../../drivers/wifi/hakios.p1532_scan.h'),'utf8');
const pre=`
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
struct hakios_sta_scan {unsigned frequency_count,ssid_length,dwell_ms,passive;uint16_t frequencies[64];};
`;
const post=`
int main(void){
    struct hakios_sta_scan a={.frequency_count=3,.dwell_ms=120,.passive=1,.frequencies={2462,2412,2437}};
    struct hakios_sta_scan b={.frequency_count=4,.dwell_ms=120,.passive=1,.frequencies={2437,2462,2412,2462}};
    struct p1532_scan_shape x,y;
    assert(p1532_scan_key(&x,&a)&&p1532_scan_key(&y,&b));
    assert(x.n==3&&x.bands==1&&!memcmp(&x,&y,sizeof(x)));
    b.dwell_ms=100;assert(p1532_scan_key(&y,&b)&&memcmp(&x,&y,sizeof(x)));
    b.dwell_ms=120;b.frequencies[0]=5180;assert(p1532_scan_key(&y,&b)&&y.bands==3&&memcmp(&x,&y,sizeof(x)));
    b.ssid_length=1;assert(!p1532_scan_key(&y,&b));b.ssid_length=0;
    b.frequency_count=65;assert(!p1532_scan_key(&y,&b));
    b.frequency_count=0;assert(p1532_scan_key(&y,&b)&&y.n==0&&memcmp(&x,&y,sizeof(x)));
    puts("PASS actual P1532 semantic key: order/duplicates, dwell, bands, directed/oversize, all-channel sentinel");
    return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+h+post);
