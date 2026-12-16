import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {buildIndex,exportRows,callsiteWitness,functionWitness,moduleArgumentWitness,backendBranches} from '../p1588-symbol-index.mjs';
const word=v=>{const b=Buffer.alloc(4);b.writeUInt32LE(v);return b;};
assert.deepEqual(callsiteWitness(()=>word(0x94000001),0x1000,4,64),{offset:'4',kind:'BL',target:'1004'});
assert.deepEqual(callsiteWitness(()=>word(0xd63f0200),0x1000,4,64),{offset:'4',kind:'BLR'});
assert.equal(callsiteWitness(()=>word(0xd503201f),0x1000,4,64).kind,'NOT_CALL');
const code=Buffer.concat([word(0x94000002),word(0xd63f0200),word(0x54000000),word(0xd65f03c0),word(0x94000000)]);
assert.deepEqual(functionWitness((va,n)=>code.subarray(va-0x1000,va-0x1000+n),0x1000,20,[0,16],0),
 {offset:'0',status:'BOUNDED_LINEAR_SCAN',span:16,indirect:1,conditional:1,returns:1,calls:[{at:'0',target:'1008'}]});
assert.equal(functionWitness(()=>word(0),0x1000,20,[0,16],4).status,'NO_EXACT_START');
const backend=Buffer.alloc(512);backend.write('file\0',128);
backend.writeUInt32LE(0x90000000,0); // adrp x0, current page
backend.writeUInt32LE(0x91020000,4); // add x0,x0,#128
backend.writeUInt32LE(0x94000006,8); // bl 0x1020
const bread=(va,n)=>backend.subarray(va-0x1000,va-0x1000+n);
assert.deepEqual(moduleArgumentWitness(bread,0x1000,512,8,0x1020,0),{call:'8',status:'FIXED_LITERAL',module:'file'});
assert.equal(moduleArgumentWitness(bread,0x1000,512,8,0x1024,0).status,'TARGET_REFUSED');
backend.write('private\0',128);assert.equal(moduleArgumentWitness(bread,0x1000,512,8,0x1020,0).status,'NON_WHITELIST_LITERAL');
backend.writeUInt32LE(0x7107d41f,32); // cmp w0,#501
backend.writeUInt32LE(0x54000040,36);
assert.deepEqual(backendBranches(bread,0x1000,512,32,40).rows,[{at:'20',kind:'CMP_IMM',width:32,reg:0,imm:501},{at:'24',kind:'B_COND',cond:0,target:'2c'}]);
assert.deepEqual(exportRows(Buffer.from([0,1,95,102,0,6,2,0,32,0]),4096),[[32,'_f']]);
assert.throws(()=>exportRows(Buffer.from([0,1,95,102,0,0]),4096),/cycle/);
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'p1588-index-'));
try{
 const cache=path.join(dir,'cache'),root=path.join(dir,'root');fs.mkdirSync(cache);fs.mkdirSync(root);
 const b=Buffer.alloc(512);b.writeUInt32LE(0xfeedfacf,0);b.writeUInt32LE(0x0100000c,4);b.writeUInt32LE(4,16);b.writeUInt32LE(72+24+24+16,20);
 let o=32;b.writeUInt32LE(0x19,o);b.writeUInt32LE(72,o+4);b.write('__TEXT',o+8);b.writeBigUInt64LE(0x1000n,o+24);b.writeBigUInt64LE(0x1000n,o+32);b.writeBigUInt64LE(512n,o+48);
 o+=72;b.writeUInt32LE(0x1b,o);b.writeUInt32LE(24,o+4);b.fill(0x12,o+8,o+24);
 o+=24;b.writeUInt32LE(2,o);b.writeUInt32LE(24,o+4);b.writeUInt32LE(256,o+8);b.writeUInt32LE(1,o+12);b.writeUInt32LE(272,o+16);b.writeUInt32LE(16,o+20);
 o+=24;b.writeUInt32LE(0x26,o);b.writeUInt32LE(16,o+4);b.writeUInt32LE(288,o+8);b.writeUInt32LE(2,o+12);
 b.writeUInt32LE(1,256);b[260]=0x0f;b.writeBigUInt64LE(0x1020n,264);b.write('_fixture',273);b[288]=32;
 fs.writeFileSync(path.join(root,'locationd'),b);
 fs.writeFileSync(path.join(root,'libtest.dylib'),b);
 const r=buildIndex(cache,root);assert.equal(r.cache.status,'UNAVAILABLE');assert.equal(r.mains.length,1);assert.equal(r.modules.length,1);assert.equal(r.modules[0].uuid,'12'.repeat(16));assert.equal(r.mains[0].uuid,'12'.repeat(16));assert.deepEqual(r.mains[0].starts,[32]);assert.deepEqual(r.mains[0].symbols,[[32,'_fixture']]);
 console.log('PASS P1588 Mach-O symbol/function-start metadata and absent cache fallback');
}finally{fs.rmSync(dir,{recursive:true,force:true});}
