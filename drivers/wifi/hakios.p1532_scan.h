/* Fixed-size semantic shape, no SSID/BSSID content or hash-based authority. */
#ifndef HAKIOS_P1532_SCAN_H
#define HAKIOS_P1532_SCAN_H
#define P1532_SCAN_HISTORY 8u
struct p1532_scan_shape {
    uint16_t freq[64],dwell;
    uint8_t n,passive,wildcard,bands;
};
static bool p1532_scan_key(struct p1532_scan_shape *k,const struct hakios_sta_scan *w){
    memset(k,0,sizeof(*k));
    if(w->frequency_count>64 || w->ssid_length>32)return false;
    k->dwell=w->dwell_ms;k->passive=!!w->passive;k->wildcard=!w->ssid_length;
    if(!k->wildcard)return false; /* directed names never grouped */
    for(unsigned i=0;i<w->frequency_count;i++){
        uint16_t f=w->frequencies[i];
        if(!f)return false;
        unsigned j=0;while(j<k->n && k->freq[j]<f)j++;
        if(j<k->n && k->freq[j]==f)continue;
        for(unsigned x=k->n;x>j;x--)k->freq[x]=k->freq[x-1];
        k->freq[j]=f;k->n++;
        k->bands|=f>=2400 && f<2500?1:f>=4900 && f<5925?2:f>=5925 && f<7125?4:8;
    }
    return true;
}
struct p1532_scan_row {
    struct p1532_scan_shape key;
    uint64_t epoch,done,ticks,serial;
    uint64_t backend_hash,submit_ns,wait_ns;
    unsigned backend_seen,effective,effective_bands,effective_n;
    uint16_t effective_freq[64];
};
#endif
