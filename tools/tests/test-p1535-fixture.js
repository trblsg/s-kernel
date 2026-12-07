const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const f=fs.readFileSync(path.resolve(__dirname,'../../drivers/power/exynos/hakios.p1533_floor.h'),'utf8').replace(/\r\n/g,'\n');
const a=f.indexOf('static bool p1535_same_rate_window('),z=f.indexOf('bool hakios_p1535_probe_end(',a);
assert(a>=0&&z>a);
fs.writeFileSync(process.argv[2],'#include <stdint.h>\n#include <stdbool.h>\n#include <assert.h>\n#include <stdio.h>\n'+f.slice(a,z)+
' int main(void){assert(p1535_same_rate_window(949000,949000,2,2,2));assert(!p1535_same_rate_window(949000,949000,2,4,2));assert(!p1535_same_rate_window(949000,949000,3,3,3));assert(!p1535_same_rate_window(949000,949000,4,4,2));assert(!p1535_same_rate_window(1053000,949000,2,2,2));assert(!p1535_same_rate_window(949000,1053000,2,2,2));puts("PASS P1535 exact acknowledged rate window");return 0;}\n');
