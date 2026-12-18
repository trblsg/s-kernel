// Build-time address metadata only, from the exact user-supplied IPSW extraction.
// No executable bytes, payloads or strings other than symbol/image names in output.
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import {fileURLToPath} from 'node:url';
const U32=(b,o)=>b.readUInt32LE(o);
const U64=(b,o)=>{const v=Number(b.readBigUInt64LE(o));if(!Number.isSafeInteger(v))throw Error('unsafe address');return v;};
const MAX_READ=64*1024*1024;
const hex=n=>n.toString(16);
const selected=/^(?:libsystem_.*|libdispatch|libxpc|libobjc|libc\+\+|libnetwork|libdyld|CoreLocation|CoreMotion|CoreFoundation|Foundation|CFNetwork|Network|CoreServices|CoreGraphics|CoreAnimation|QuartzCore|IOKit|Metal|MetalPerformanceShaders.*|SpringBoard.*|BackBoard.*|RunningBoard.*|FrontBoard.*|Poster.*|PaperBoard.*|UIKit.*|CoreDuet.*|CoreMedia|CoreVideo|ImageIO|Photos.*|CoreImage|AppSupport|MobileCoreServices|PlugInKit|ExtensionFoundation|AssertionServices|BaseBoard|Security|Accounts|Preferences|CoreUtils|libsqlite3)(?:\.dylib)?$/i;
const mainNames=new Set(['locationd','SpringBoard','backboardd','runningboardd','PosterBoard','CollectionsPoster','PridePosterExtension','EmojiPosterExtension','GradientPosterExtension','WeatherPoster','UnityPosterExtension','ExtragalacticPoster','cfprefsd','aggregated','mediaserverd','launchd']);
function openFile(p){
 const fd=fs.openSync(p,'r'),size=fs.fstatSync(fd).size;
 return {p,fd,size,read(off,n){
  if(!Number.isSafeInteger(off)||!Number.isSafeInteger(n)||off<0||n<0||n>MAX_READ||off+n>size)throw Error('file range');
  const b=Buffer.alloc(n);let got=0;
  while(got<n){const k=fs.readSync(fd,b,got,n-got,off+got);if(!k)throw Error('short read');got+=k;}
  return b;
 },close(){fs.closeSync(fd);}};
}
// P1590 records only call instruction class and target (if direct), not
// machine-code bytes. An ARM64 return address points after BL/BLR.
export function callsiteWitness(read,base,offset,size){
 if(offset<4||offset>=size||offset%4)return {offset:hex(offset),kind:'OUT_OF_RANGE'};
 try{
  const word=U32(read(base+offset-4,4),0);
  if((word>>>26)===0x25){const delta=((word&0x03ffffff)<<6>>6)*4;return {offset:hex(offset),kind:'BL',target:hex(base+offset-4+delta)};}
  if(((word&0xfffffc1f)>>>0)===0xd63f0000)return {offset:hex(offset),kind:'BLR'};
  return {offset:hex(offset),kind:'NOT_CALL'};
 }catch(e){return {offset:hex(offset),kind:'UNREADABLE'};}
}
/* Bounded direct-call graph from exact LC_FUNCTION_STARTS. No code bytes,
 * guessed indirect target, data values or full disassembly in the artifact. */
export function functionWitness(read,base,size,starts,offset){
 const ix=starts.indexOf(offset);
 if(ix<0||offset%4||offset>=size)return {offset:hex(offset),status:'NO_EXACT_START'};
 const limit=Math.min(size,starts[ix+1]??size,offset+1024);
 const rows=[];let indirect=0,conditional=0,returns=0;
 try{
  for(let o=offset;o+4<=limit;o+=4){
   const w=U32(read(base+o,4),0);
   if((w>>>26)===0x25){
    const target=base+o+((w&0x03ffffff)<<6>>6)*4;
    if(rows.length<32)rows.push({at:hex(o),target:hex(target)});
   }else if(((w&0xfffffc1f)>>>0)===0xd63f0000)indirect++;
   else if(((w&0xff000010)>>>0)===0x54000000 || ((w&0x7e000000)>>>0)===0x34000000 || ((w&0x7e000000)>>>0)===0x36000000)conditional++;
   else if(((w&0xfffffc1f)>>>0)===0xd65f0000)returns++;
  }
  return {offset:hex(offset),status:'BOUNDED_LINEAR_SCAN',span:limit-offset,indirect,conditional,returns,calls:rows};
 }catch(e){return {offset:hex(offset),status:'UNREADABLE'};}
}
// Only fixed public module literals at a verified direct BL. Resolve
// adjacent ADR/ADRP+ADD, otherwise explicitly unresolved (no speculation
// about register values, rebased pointers or indirect branch targets).
const publicModules=['file','cache','cache_file','search','muser','ds','darwin_directory','directory','mdns','dns'];
const sign=(v,b)=>v>=2**(b-1)?v-2**b:v;
function addressInsn(w,pc){
 const tag=(w&0x9f000000)>>>0;
 if(tag!==0x10000000&&tag!==0x90000000)return null;
 const delta=sign(((w>>>5)&0x7ffff)*4+((w>>>29)&3),21);
 return {reg:w&31,address:tag===0x90000000?Math.floor(pc/4096)*4096+delta*4096:pc+delta,page:tag===0x90000000};
}
export function moduleArgumentWitness(read,base,size,call,target,begin){
 const out={call:hex(call),status:'UNRESOLVED',module:'unknown'};
 if(call<begin+4||call+4>size||call%4)return out;
 try{
  const proof=callsiteWitness(read,base,call+4,size);
  if(proof.kind!=='BL'||proof.target!==hex(target))return {...out,status:'TARGET_REFUSED'};
  const last=U32(read(base+call-4,4),0);
  let arg=addressInsn(last,base+call-4),start=call-4;
  if(!(arg&&arg.reg===0&&!arg.page)){
   arg=null;
   if(call>=begin+8&&((last&0xff800000)>>>0)===0x91000000&&(last&31)===0){
    const first=addressInsn(U32(read(base+call-8,4),0),base+call-8);
    if(first&&first.reg===((last>>>5)&31)&&first.reg!==31){
     arg={reg:0,address:first.address+((last>>>10)&4095)*((last&(1<<22))?4096:1)};start=call-8;
    }
   }
  }
  if(!arg||arg.address<base||arg.address+1>base+size)return out;
  // Refuse a branch that could enter the middle of the producer pair.
  for(let off=begin;off<call;off+=4){
   const w=U32(read(base+off,4),0);let dest=null;
   if((w>>>26)===5)dest=off+sign(w&0x3ffffff,26)*4;
   else if(((w&0xff000010)>>>0)===0x54000000||((w&0x7e000000)>>>0)===0x34000000)dest=off+sign((w>>>5)&0x7ffff,19)*4;
   else if(((w&0x7e000000)>>>0)===0x36000000)dest=off+sign((w>>>5)&0x3fff,14)*4;
   if(dest!==null&&dest>start&&dest<=call)return {...out,status:'BRANCH_INTO_SEQUENCE'};
  }
  for(const name of publicModules){
   if(arg.address+name.length+1<=base+size&&read(arg.address,name.length+1).equals(Buffer.from(name+'\0')))
    return {...out,status:'FIXED_LITERAL',module:name};
  }
  return {...out,status:'NON_WHITELIST_LITERAL'};
 }catch{return {...out,status:'UNREADABLE'};}
}
// Bounded control-flow witnesses, not a claim about which branch executed.
export function backendBranches(read,base,size,begin,end){
 const rows=[];
 try{
  for(let off=begin;off<Math.min(end,size);off+=4){
   const w=U32(read(base+off,4),0);
   if(((w&0x7f80001f)>>>0)===0x7100001f)
    rows.push({at:hex(off),kind:'CMP_IMM',width:w>>>31?64:32,reg:(w>>>5)&31,imm:((w>>>10)&4095)*((w&(1<<22))?4096:1)});
   else if(((w&0xff000010)>>>0)===0x54000000)rows.push({at:hex(off),kind:'B_COND',cond:w&15,target:hex(off+sign((w>>>5)&0x7ffff,19)*4)});
   else if(((w&0x7e000000)>>>0)===0x34000000)rows.push({at:hex(off),kind:w&(1<<24)?'CBNZ':'CBZ',reg:w&31,target:hex(off+sign((w>>>5)&0x7ffff,19)*4)});
   else if(((w&0x7e000000)>>>0)===0x36000000)rows.push({at:hex(off),kind:w&(1<<24)?'TBNZ':'TBZ',reg:w&31,bit:((w>>>31)*32)+((w>>>19)&31),target:hex(off+sign((w>>>5)&0x3fff,14)*4)});
  }
  return {status:'LINEAR_BRANCH_WITNESSES',rows};
 }catch{return {status:'UNREADABLE',rows:[]};}
}
function header(read,addr){
 const h=read(addr,32);
 if(U32(h,0)!==0xfeedfacf||U32(h,4)!==0x0100000c)throw Error('not arm64 Mach-O');
 const n=U32(h,16),size=U32(h,20);
 if(n>4096||size>2*1024*1024)throw Error('load commands bound');
 const cmds=read(addr+32,size);
 let o=0,text=null,link=null,uuid=null,sym=null,func=null,exp=null;
 for(let i=0;i<n;i++){
  if(o+8>size)throw Error('short command');
  const c=U32(cmds,o),s=U32(cmds,o+4);
  if(s<8||o+s>size)throw Error('bad command');
  if(c===0x19&&s>=72){
   const name=cmds.subarray(o+8,o+24).toString().split('\0')[0];
   const vm=U64(cmds,o+24),len=U64(cmds,o+32),fo=U64(cmds,o+40),fl=U64(cmds,o+48);
   if(name==='__TEXT')text={vm,len,fo,fl};
   if(name==='__LINKEDIT')link={vm,len,fo,fl};
  }else if(c===0x1b&&s>=24)uuid=cmds.subarray(o+8,o+24).toString('hex');
  else if(c===2&&s>=24)sym=[U32(cmds,o+8),U32(cmds,o+12),U32(cmds,o+16),U32(cmds,o+20)];
  else if(c===0x26&&s>=16)func=[U32(cmds,o+8),U32(cmds,o+12)];
  else if(c===0x80000033&&s>=16)exp=[U32(cmds,o+8),U32(cmds,o+12)];
  else if((c===0x80000022||c===0x22)&&s>=48&&!exp)exp=[U32(cmds,o+40),U32(cmds,o+44)];
  o+=s;
 }
 if(!text||!text.len||!uuid)throw Error('missing text/uuid');
 return {text,link,uuid,sym,func,exp};
}
function ulebStarts(b,len){
 let result=[],sum=0,v=0,shift=0;
 for(const x of b){
  if(shift>49)throw Error('uleb overflow');
  v+=(x&127)*2**shift;
  if(x&128){shift+=7;continue;}
  if(!v)break;
  sum+=v;if(sum>=len||!Number.isSafeInteger(sum))break;
  result.push(sum);if(result.length>500000)throw Error('function start bound');
  v=0;shift=0;
 }
 return result;
}
// Mach-O export trie: only regular exports in executable text. Do not
// infer function boundaries from exports or accept reexports/resolvers.
export function exportRows(b,len){
 const rows=[],todo=[[0,'',0]],seen=new Set();
 function leb(pos,end){
  let v=0,shift=0;
  for(;pos<end;pos++){
   const x=b[pos];if(shift>49)throw Error('export uleb');
   v+=(x&127)*2**shift;if(!Number.isSafeInteger(v))throw Error('export overflow');
   if(!(x&128))return [v,pos+1];shift+=7;
  }
  throw Error('export truncated');
 }
 while(todo.length){
  const [off,name,depth]=todo.pop();if(off>=b.length||depth>128||name.length>512)throw Error('export node bounds');
  if(seen.has(off))throw Error('export cycle or shared node');seen.add(off);
  if(seen.size>200000)throw Error('export limit');
  let [n,p]=leb(off,b.length),end=p+n;if(end>=b.length)throw Error('export terminal bounds');
  if(n){
   let [flags,q]=leb(p,end);
   if((flags&0x1b)===0){
    const [address]=leb(q,end);
    if(name&&address<len&&!/[\s\x00-\x1f\x7f]/.test(name))rows.push([address,name]);
   }
  }
  p=end;const children=b[p++];
  for(let i=0;i<children;i++){
   const z=b.indexOf(0,p);if(z<=p||z-p>512)throw Error('export edge');
   const suffix=b.subarray(p,z).toString('utf8');let child;[child,p]=leb(z+1,b.length);
   todo.push([child,name+suffix,depth+1]);
  }
 }
 return rows.sort((a,b)=>a[0]-b[0]||a[1].localeCompare(b[1]));
}
function detail(h,readLink){
 const result={symbols:[],starts:[],symbolStatus:'NO_SYMBOL_TABLE',functionStatus:'NO_FUNCTION_STARTS'};
 if(h.sym){
  try{
   const [off,n,stroff,strsize]=h.sym;
   if(n>500000||strsize>32*1024*1024)throw Error('symbol limit');
   const nl=readLink(off,n*16),str=readLink(stroff,strsize);
   for(let i=0;i<n;i++){
    const o=i*16,type=nl[o+4],sx=U32(nl,o);
    if((type&0xe0)||(type&0x0e)!==0x0e||sx>=str.length)continue;
    const raw=nl.readBigUInt64LE(o+8);if(raw>BigInt(Number.MAX_SAFE_INTEGER))continue;
    const va=Number(raw);if(va<h.text.vm||va>=h.text.vm+h.text.len)continue;
    const end=str.indexOf(0,sx);if(end<=sx||end-sx>512)continue;
    const name=str.subarray(sx,end).toString('utf8');if(/[\r\n\x00]/.test(name))continue;
    result.symbols.push([va-h.text.vm,name]);
   }
   result.symbols.sort((a,b)=>a[0]-b[0]||a[1].localeCompare(b[1]));
   result.symbolStatus=result.symbols.length?'LC_SYMTAB_TEXT':'NO_TEXT_SYMBOLS';
  }catch(e){result.symbolStatus='UNAVAILABLE:'+e.message;}
 }
 if(h.func){
  try{if(h.func[1]>8*1024*1024)throw Error('function data limit');result.starts=ulebStarts(readLink(...h.func),h.text.len);result.functionStatus=result.starts.length?'LC_FUNCTION_STARTS':'EMPTY';}
  catch(e){result.functionStatus='UNAVAILABLE:'+e.message;}
 }
 if(h.exp&&h.exp[1]){
  try{
   if(h.exp[1]>8*1024*1024)throw Error('export data limit');
   result.exports=exportRows(readLink(...h.exp),h.text.len);
   result.exportStatus=result.exports.length?'INDEXED':'EMPTY';
  }catch(e){result.exportStatus='UNAVAILABLE:'+e.message;}
 }
 return result;
}
export function buildIndex(cacheDir,rootDir,extraDir=null){
 const files=[],maps=[],errors=[],images=[],mains=[],modules=[];
 const mainName='dyld_shared_cache_arm64';
 let main=null,cacheUUID=null,cacheBase=0,cacheStatus='UNAVAILABLE';
 try{
  for(const name of fs.readdirSync(cacheDir).sort()){
   if(name!==mainName&&!new RegExp('^'+mainName+'\\.[0-9]+(?:\\.[a-zA-Z0-9_]+)?$').test(name))continue;
   const f=openFile(path.join(cacheDir,name));files.push(f);
   const h=f.read(0,Math.min(512,f.size));
   if(!h.subarray(0,16).toString().startsWith('dyld_v1')||!h.subarray(0,16).toString().includes('arm64'))throw Error('bad cache magic '+name);
   const off=U32(h,16),count=U32(h,20);if(!count||count>256||off<32)throw Error('mapping count');
   const list=f.read(off,count*32);
   for(let i=0;i<count;i++){
    const o=i*32,va=U64(list,o),size=U64(list,o+8),fo=U64(list,o+16);
    if(!size||fo+size>f.size)throw Error('cache mapping bounds');
    maps.push({f,va,size,fo});
   }
   if(name===mainName){main={f,h};cacheUUID=h.subarray(0x58,0x68).toString('hex');}
  }
  if(!main||!maps.length||!cacheUUID||/^0+$/.test(cacheUUID))throw Error('missing main cache identity');
  maps.sort((a,b)=>a.va-b.va);cacheBase=maps[0].va;
  function readVa(va,n){
   if(n>MAX_READ)throw Error('VA limit');
   const parts=[];let left=n;
   while(left){
    const m=maps.find(x=>va>=x.va&&va<x.va+x.size);if(!m)throw Error('unmapped cache VA');
    const k=Math.min(left,m.va+m.size-va);parts.push(m.f.read(m.fo+va-m.va,k));left-=k;va+=k;
   }
   return Buffer.concat(parts,n);
  }
  const h=main.h;let io=U32(h,0x18),ic=U32(h,0x1c);
  if(!io||!ic){if(U32(h,16)<0x1c8||h.length<0x1c8)throw Error('no modern image fields');io=U32(h,0x1c0);ic=U32(h,0x1c4);}
  if(!io||!ic||ic>15000)throw Error('image count');
  const table=main.f.read(io,ic*32);
  for(let i=0;i<ic;i++){
   const o=i*32,va=U64(table,o),po=U32(table,o+24);
   try{
    const p=main.f.read(po,Math.min(1024,main.f.size-po));const end=p.indexOf(0);
    if(end<=0)throw Error('path terminator');
    const imagePath=p.subarray(0,end).toString('utf8');
    const mh=header(readVa,va),entry={path:imagePath,uuid:mh.uuid,base:hex(mh.text.vm),size:hex(mh.text.len)};
    if(selected.test(path.posix.basename(imagePath))&&mh.link){
     Object.assign(entry,detail(mh,(off,n)=>{
      if(off<mh.link.fo||off+n>mh.link.fo+mh.link.fl)throw Error('linkedit offset');
      return readVa(mh.link.vm+off-mh.link.fo,n);
     }));
    }
    if(imagePath.endsWith('/CoreFoundation.framework/CoreFoundation')&&mh.uuid==='14b73572a1bc3c77a58aa64a28663d46')
     entry.p1590Callsites=[0xbb8e8,0x710a8,0x7e4cc,0x94084].map(o=>callsiteWitness(readVa,mh.text.vm,o,mh.text.len));
    if(imagePath.endsWith('/PosterBoard.framework/PosterBoard')&&mh.uuid==='9c2136c2e64031c98b01dee1a4e3926a'){
     entry.p1590Callsites=[0x3705c,0x37578,0x3c25c,0x3c288,0x36f24,0x63ff8,0x63e40,0x6398c,0x6393c,0x3c4dc,0x392b0,0x39028,0x64130,0x63f8c,0x65764,0x6172c,0x63dd4,0x638a0,0x63850].map(o=>callsiteWitness(readVa,mh.text.vm,o,mh.text.len));
     const offsets=[0x36f78,0x3c12c,0x36da0,0x38c30,0x63fac,0x63e2c,0x63974,0x638c0,0x640d0,0x63e90,0x65610,0x616f8,0x63dc0,0x63888,0x637d4];
     entry.p1592Functions=offsets.map(o=>functionWitness(readVa,mh.text.vm,mh.text.len,entry.starts||[],o));
    }
    if(imagePath.endsWith('/RunningBoardServices.framework/RunningBoardServices')&&mh.uuid==='4ebc9e886226357bb30f513fb25503a0'){
     entry.p1590Callsites=[0x1288,0x1e54,0x1fd4,0x1a40,0xeec4,0x1678,0x14c4].map(o=>callsiteWitness(readVa,mh.text.vm,o,mh.text.len));
     entry.p1592Functions=[0x121c,0x1dfc,0x1f6c,0x1a10,0xed58].map(o=>functionWitness(readVa,mh.text.vm,mh.text.len,entry.starts||[],o));
    }
    if(imagePath.endsWith('/libsystem_info.dylib')&&mh.uuid==='ec39affba7af3e14aa20dc0908df897e'){
     const exp=(entry.exports||[]).filter(r=>['_getpwuid','_si_user_byuid','_si_module_allows_caching','_si_item_is_valid'].includes(r[1]));
     entry.p1592Functions=[...new Set([0x2a34,0x2de0,...exp.map(r=>r[0])])].map(o=>functionWitness(readVa,mh.text.vm,mh.text.len,entry.starts||[],o));
     let cacheExport='UNAVAILABLE';
     if(mh.exp&&mh.link)try{
      const [off,n]=mh.exp;
      if(n<=8*1024*1024&&off>=mh.link.fo&&off+n<=mh.link.fo+mh.link.fl){
       const row=exportRows(readVa(mh.link.vm+off-mh.link.fo,n),Number.MAX_SAFE_INTEGER).find(r=>r[1]==='_gL1CacheEnabled');
       cacheExport=row?'PRESENT_'+hex(row[0]):'NOT_REGULAR_EXPORT';
      }
     }catch{}
     entry.p1592Libinfo={cacheExport,scope:'export_presence_not_runtime_value'};
     const moduleFn=(entry.exports||[]).find(r=>r[1]==='_si_module_with_name');
     const pw=(entry.exports||[]).find(r=>r[1]==='_getpwuid');
     if(moduleFn&&moduleFn[0]===0x26b0&&pw&&pw[0]===0x1538&&entry.starts?.includes(0x1538)){
      const end=entry.starts[entry.starts.indexOf(0x1538)+1];
      if(end===0x15c8)entry.p1593Backend={modules:[0x1564,0x1590].map(o=>moduleArgumentWitness(readVa,mh.text.vm,mh.text.len,o,mh.text.vm+moduleFn[0],0x1538)),branches:backendBranches(readVa,mh.text.vm,mh.text.len,0x1538,end),scope:'static_module_argument_not_executed_branch'};
      else entry.p1593Backend={status:'FUNCTION_RANGE_REFUSED'};
     }else entry.p1593Backend={status:'EXPORT_OR_START_REFUSED'};
    }
    images.push(entry);
   }catch(e){if(errors.length<100)errors.push('cache image '+i+': '+e.message);}
  }
  cacheStatus=images.length===ic?'INDEXED':images.length?'PARTIAL':'UNAVAILABLE';
 }catch(e){errors.push('cache: '+e.message);cacheStatus=images.length?'PARTIAL':'UNAVAILABLE';}
 finally{for(const f of files)f.close();}
 function walk(dir){
  if(!dir)return;
  let entries;try{entries=fs.readdirSync(dir,{withFileTypes:true});}catch{return;}
  for(const e of entries){
   const p=path.join(dir,e.name);
   if(e.isDirectory())walk(p);
   else if(e.isFile()&&(mainNames.has(e.name)||(modules.length<512&&e.name.endsWith('.dylib')))){
    let f;try{
     f=openFile(p);const mh=header((o,n)=>f.read(o,n),0);
     const row={path:path.relative(rootDir,p).split(path.sep).join('/'),uuid:mh.uuid,base:hex(mh.text.vm),size:hex(mh.text.len)};
     if(mainNames.has(e.name)){
      const main={...row,...detail(mh,(o,n)=>f.read(o,n))};
      if(e.name==='locationd'&&mh.uuid==='9d82fa3bf3c7355cb696e235718bea1c'){
       const readText=(a,n)=>f.read(mh.text.fo+a-mh.text.vm,n);
       main.p1590Callsites=[0x1fadf8,0x1c210c,0x1c02f4,0x1c028c,0x1bf45c,0x1bf650].map(o=>callsiteWitness(readText,mh.text.vm,o,mh.text.len));
      }
      if(e.name==='backboardd'&&mh.uuid==='e81fd7fd034f3195a4f53c692536e5aa'){
       const readText=(a,n)=>f.read(mh.text.fo+a-mh.text.vm,n);
       main.p1597Callsites=[0x606a4,0x60858].map(o=>callsiteWitness(readText,mh.text.vm,o,mh.text.len));
       main.p1597Functions=[0x605f8,0x6077c].map(o=>functionWitness(readText,mh.text.vm,mh.text.len,main.starts||[],o));
      }
      mains.push(main);
     }
     else modules.push({...row,...(e.name.startsWith('libhakios')||selected.test(e.name)?detail(mh,(o,n)=>f.read(o,n)):{})});
    }
    catch(err){if(errors.length<100)errors.push('main '+e.name+': '+err.message);}finally{if(f)f.close();}
   }
  }
 }
 walk(extraDir);walk(rootDir);
 images.sort((a,b)=>parseInt(a.base,16)-parseInt(b.base,16));
 return {version:1,scope:'exact_IPSW_address_metadata_no_binary_or_local_symbols',cache:{status:cacheStatus,uuid:cacheUUID,base:hex(cacheBase),images},mains,modules,errors};
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 const [cacheDir,rootDir,out,extraDir,kernelMap,kernelCommit]=process.argv.slice(2);
 if(!cacheDir||!rootDir||!out)throw Error('usage: p1588-symbol-index.mjs cacheDir rootfs output.json.gz');
 const result=buildIndex(cacheDir,rootDir,extraDir);
 if(kernelMap){
  const meta=JSON.parse(fs.readFileSync(kernelMap+'.json','utf8'));
  const symbols=fs.readFileSync(kernelMap,'utf8').split(/\r?\n/).filter(Boolean).map(l=>{
   const m=l.match(/^([0-9a-f]{16}) [Tt] (\S+)$/i);if(!m)throw Error('invalid verified kernel map');return [m[1],m[2]];
  });
  if(symbols.length!==meta.count)throw Error('kernel map count mismatch');
  if(!/^[0-9a-f]{40}$/.test(kernelCommit||''))throw Error('missing kernel commit');
  result.kernel={commit:kernelCommit,uuid:meta.uuid,sha256:meta.shipped_sha256,sections:meta.executable_sections,symbols};
 }
 fs.writeFileSync(out,zlib.gzipSync(JSON.stringify(result),{level:6}));
 for(const i of [...result.mains,...result.cache.images].filter(i=>i.p1590Callsites))
  console.log('p1590-build-callsite: image='+i.path+' uuid='+i.uuid+' rows='+JSON.stringify(i.p1590Callsites));
 for(const i of result.cache.images.filter(i=>i.p1592Functions)){
  for(const f of i.p1592Functions)console.log('p1592-build-function: image='+i.path+' uuid='+i.uuid+' row='+JSON.stringify(f));
  if(i.p1592Libinfo)console.log('p1592-build-libinfo: image='+i.path+' uuid='+i.uuid+' row='+JSON.stringify(i.p1592Libinfo));
  if(i.p1593Backend)console.log('p1593-build-backend: image='+i.path+' uuid='+i.uuid+' row='+JSON.stringify(i.p1593Backend));
 }
 console.log('P1588 symbol metadata: cache='+result.cache.status+' images='+result.cache.images.length+' main='+result.mains.length+' errors='+result.errors.length);
}
