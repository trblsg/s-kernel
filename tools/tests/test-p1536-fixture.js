const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const f=fs.readFileSync(path.resolve(__dirname,'../../drivers/power/exynos/hakios.p1533_floor.h'),'utf8').replace(/\r\n/g,'\n');
const a=f.indexOf('static uint64_t p1536_expected_hash('),z=f.indexOf('static int p1536_write_claim(',a);
assert(a>=0&&z>a);
const pre='#include <stdint.h>\n#include <assert.h>\n#include <stdio.h>\nstatic unsigned p1536_ticket=13,p1536_stage=2,p1534_io_ready=1,p1534_io_op=1,p1536_payload_seen,p1534_io_pid=9,p1536_pid=9;\nstatic uint64_t p1536_payload_hash,p1534_io_tid=3,p1536_tid=3,p1534_io_task=2,p1536_task=2;\n';
const post='int main(void){uint8_t b[16384];uint32_t seed=0x15360000u^(13u*3u+2u);for(unsigned i=0;i<16384;i++){seed=seed*1664525u+1013904223u;b[i]=(uint8_t)(seed>>24);}hakios_p1536_write_payload(1,b,16384);assert(!p1536_payload_seen);hakios_p1536_write_payload(2,b,8192);assert(!p1536_payload_seen);p1534_io_tid=4;hakios_p1536_write_payload(2,b,16384);assert(!p1536_payload_seen);p1534_io_tid=3;b[101]^=1;hakios_p1536_write_payload(2,b,16384);assert(!p1536_payload_seen);b[101]^=1;hakios_p1536_write_payload(2,b,16384);assert(p1536_payload_seen&&p1536_payload_hash==p1536_expected_hash(13));puts("PASS P1536 exact fixed payload witness");return 0;}\n';
fs.writeFileSync(process.argv[2],pre+f.slice(a,z)+post);
