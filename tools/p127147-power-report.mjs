// Report battery-side power during a completed Rev14.7 shallow OFF interval.
// USB input watts require independent synchronized measurement; never infer them.
import fs from 'node:fs';
import assert from 'node:assert/strict';
export function report(text){
 const cycles=[];let active=null;
 for(const line of text.split(/\r?\n/)){
  const off=line.match(/p127147-off: selector=([12]) guard=([01]) at=(\d+) frame=(\d+)/);
  if(off){active={selector:+off[1],guard:+off[2],samples:[]};continue;}
  const wake=line.match(/p127147-wake: selector=([12]) guard=([01]) off_ms=(\d+) at=(\d+)/);
  if(wake){
   if(active&&active.selector===+wake[1]&&active.guard===+wake[2]){
    const durationMs=+wake[3], raw=active.samples;
    // Trim two samples at each boundary to avoid wake/off transitions.
    const steady=raw.slice(2,-2);
    const consistent=steady.length>0 && steady.every(s=>s.external===steady[0].external&&s.charger===steady[0].charger);
    const monotonic=steady.every((s,i)=>i===0||s.t>steady[i-1].t);
    const span=steady.length>1?steady.at(-1).t-steady[0].t:0;
    const qualified=durationMs>=90000&&steady.length>=5&&span>=40&&consistent&&monotonic;
    const mean=qualified?steady.reduce((a,s)=>a+s.current*s.uv/1e9,0)/steady.length:null;
    cycles.push({selector:active.selector,guard:active.guard,durationMs,rawSamples:raw.length,steadySamples:steady.length,spanSeconds:span,external:consistent?steady[0].external:null,chargerState:consistent?steady[0].charger:null,batteryMeanSignedW:mean,qualified,usbInputW:null,scope:'battery_only; external USB watts and visual/thermal qualification separate'});
   }
   active=null;continue;
  }
  const fg=line.match(/max77705: fg: t (\d+) s, .*?current (-?\d+) mA, avg (-?\d+) mA, .*?voltage_uv (\d+), external (\d+), charger_state (\d+)/);
  if(active&&fg)active.samples.push({t:+fg[1],current:+fg[2],uv:+fg[4],external:+fg[5],charger:+fg[6]});
 }
 return cycles;
}
if(process.argv[2]==='--self-test'){
 const lines=['p127147-off: selector=2 guard=1 at=1000 frame=10'];
 for(let i=0;i<11;i++)lines.push('max77705: fg: t '+(100+i*10)+' s, 80.00%, 1500 mAh, current -100 mA, avg -100 mA, QH 1, voltage_uv 4000000, external 1, charger_state 11');
 const complete=[...lines,'p127147-wake: selector=2 guard=1 off_ms=110000 at=2000'].join('\n');
 const [r]=report(complete);assert.equal(r.qualified,true);assert.equal(r.steadySamples,7);assert(Math.abs(r.batteryMeanSignedW+0.4)<1e-9);assert.equal(r.usbInputW,null);
 assert.equal(report(complete.replace('off_ms=110000','off_ms=5000'))[0].qualified,false);
 assert.equal(report(lines.join('\n')).length,0);
 assert.equal(report(complete.replace('t 150 s, 80.00%','t 150 s, 80.00%').replace('voltage_uv 4000000, external 1, charger_state 11\nmax77705: fg: t 160','voltage_uv 4000000, external 0, charger_state 11\nmax77705: fg: t 160'))[0].qualified,false);
 console.log('Rev14.7 FG report self-test PASS (synthetic samples; not USB power)');
}else{
 const files=process.argv.slice(2);
 if(!files.length){console.error('Usage: node tools/p127147-power-report.mjs LOG [LOG ...]');process.exitCode=1;}
 else for(const file of files)console.log(JSON.stringify({file,cycles:report(fs.readFileSync(file,'utf8'))},null,2));
}
