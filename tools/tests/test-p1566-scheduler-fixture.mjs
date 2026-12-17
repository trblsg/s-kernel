/* Replay the real build-order composition and fail closed on source drift.
 * CI independently supplies post-P125 bytes from the actual Python patch(). */
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const rawPin='6685d224d75d3920e854c4ae4b6ae9cd36da6eccf895c5f5edb554367e228cb8';
const postPin='2d55a7b9b35a8f995ac05785f1572a1ae326fe422349aa450d78f6ce949057e1';
const hash=s=>crypto.createHash('sha256').update(s).digest('hex');
const read=p=>fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const raw=read(process.argv[2]);
assert.equal(hash(raw),rawPin,'pristine pinned XNU scheduler');
const py=read(path.join(root,'xnu/p125-timer-observer.py'));
const spec=py.match(/EDITS=json\.loads\(r'''([\s\S]*?)'''\)/);
assert(spec,'actual P125 edit table');
const edits=JSON.parse(spec[1])['osfmk/kern/sched_prim.c'];
assert.equal(edits.length,2);
let post=raw;
for(const [old,next] of edits){assert.equal(post.split(old).length,2);post=post.replace(old,()=>next);}
assert.equal(hash(post),postPin,'exact post-P125 scheduler with P1599 wait hook');
const waitHook='\thakios_p1599_wait_note(thread,thread->wait_timer_armed?1u:2u,0,0);\n';
assert.equal(post.split(waitHook).length,2,'one exact P1599 wait hook');
const pre1599=post.replace(waitHook,'');
assert.equal(hash(pre1599),'a1f3e5cd2720bd6ef2906cef40380517a4074839ce4a271583059169dd6d0f8c','prior scheduler differs only by P1599 wait hook');
if(process.argv[3])assert.equal(read(process.argv[3]),post,'actual Python patch and portable replay must agree byte-for-byte');
const fork=read(path.join(root,'xnu/fork.sh'));
assert(fork.indexOf('p125-timer-observer.py')>=0 && fork.indexOf('p125-timer-observer.py')<fork.indexOf('p1566-scheduler.mjs'),'production order');
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'p1566-scheduler-'));
const file=path.join(tmp,'sched_prim.c');
const overlay=path.join(root,'xnu/p1566-scheduler.mjs');
function run(input,ok){
 fs.writeFileSync(file,input);
 const result=spawnSync(process.execPath,[overlay,file],{encoding:'utf8'});
 assert.equal(result.error,undefined);
 if(ok)assert.equal(result.status,0,result.stderr);
 else {
  assert.notEqual(result.status,0,'must reject unqualified source');
  assert.equal(read(file),input,'refusal must not modify file');
 }
 return read(file);
}
try{
 run(raw,false);
 run(pre1599,false); // reject the obsolete post-P125 base

 run(raw.replace(edits[0][0],()=>edits[0][1]),false);
 run(post+'\n/* unexpected modification */\n',false);
 const patched=run(post,true);
 for(const [,next] of edits)assert.equal(patched.split(next).length,2,'retain prior timer instrumentation');
 assert.equal(patched.split('hakios_p1566_placement_shadow(').length,4);
 assert.equal(patched.split('hakios_p1566_remote_priority(').length,3);
 assert.equal(run(patched,true),patched,'idempotence');
 run(patched+'\n/* unexpected modification */\n',false);
 run(patched.replace('hakios_p1566_remote_priority(processor);','/* missing hook */'),false);
 run(patched.replace(edits[0][1],()=>edits[0][0]),false);
 run(patched.replace(waitHook,''),false); // reject damaged composed overlay
 console.log('PASS P1566 exact P125 -> scheduler composition; repeat, raw/partial/drift refusal, prior timer hooks preserved');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
