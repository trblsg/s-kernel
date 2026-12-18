// Read-only witnesses at existing VFS copies/results. Exact cb31ff14801b source.
import fs from 'node:fs';
import crypto from 'node:crypto';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const sha=s=>crypto.createHash('sha256').update(s).digest('hex');
const read=f=>fs.readFileSync(f,'utf8').replace(/\r\n/g,'\n');
function one(s,a,b){if(s.split(a).length!==2)throw Error('P1594 anchor '+a.slice(0,100));return s.replace(a,b);}
function fun(s,name,edit){
 const start=s.indexOf('\n'+name+'('),end=s.indexOf('\n}\n',start);
 if(start<0||end<0)throw Error('P1594 function '+name);
 const before=s.slice(start,end+3),after=edit(before);
 if(before===after)throw Error('P1594 no edit '+name);
 return s.slice(0,start)+after+s.slice(end+3);
}
const decl='extern unsigned hakios_p1594_phase(void);\nextern void hakios_p1594_record(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,int);\n';
const attrDecl=decl+'static void p1594_attr(unsigned phase,unsigned kind,const struct attrlist *a,int error){\n\tif(phase)hakios_p1594_record(phase,kind,a->commonattr,a->volattr,a->dirattr,a->fileattr,a->forkattr,a->bitmapcount,error);\n}\n';
const locals='struct attrlist al;\n\tstruct attrlist p1594_al={0};\n\tunsigned p1594_phase=0;';
const capture='\tp1594_phase=hakios_p1594_phase();\n\tif(p1594_phase)p1594_al=al;\n';
const copyGet='\terror = copyin(uap->alist, &al, sizeof(al));\n\tif (error) {\n\t\treturn error;\n\t}\n';
function finalReturn(s,kind){
 const at=s.lastIndexOf('\treturn error;');
 if(at<0)throw Error('P1594 final return');
 return s.slice(0,at)+'\tp1594_attr(p1594_phase,'+kind+',&p1594_al,error);\n'+s.slice(at);
}
function attrs(s){
 s=one(s,'\nint\nfgetattrlist(', '\n'+attrDecl+'\nint\nfgetattrlist(');
 for(const name of ['getattrlist','getattrlistat']){
  s=fun(s,name,t=>{
   t=one(t,'struct attrlist al;',locals);
   t=one(t,copyGet,copyGet+capture);
   t=one(t,'\treturn getattrlistat_internal(','\terror = getattrlistat_internal(');
   return t.slice(0,-2)+'\tp1594_attr(p1594_phase,3,&p1594_al,error);\n\treturn error;\n}\n'.trimEnd();
  });
 }
 s=fun(s,'fgetattrlist',t=>{
  t=one(t,'struct attrlist al;',locals);
  const cp='\terror = copyin(uap->alist, &al, sizeof(al));\n\tif (error) {\n\t\tgoto out_vnode_put;\n\t}\n';
  return finalReturn(one(t,cp,cp+capture),7);
 });
 s=fun(s,'getattrlistbulk',t=>{
  t=one(t,'struct attrlist al;',locals);
  const cp='\tif ((error = copyin(CAST_USER_ADDR_T(uap->alist), &al,\n\t    sizeof(struct attrlist)))) {\n\t\tgoto out;\n\t}\n';
  return finalReturn(one(t,cp,cp+capture),5);
 });
 s=fun(s,'setattrlist_internal',t=>{
  t=one(t,'struct attrlist al;',locals+'\n\tunsigned p1594_class=0,p1594_class_seen=0;');
  const cp='\tif ((error = copyin(uap->alist, (caddr_t) &al, sizeof(al)))) {\n\t\tgoto out;\n\t}\n';
  t=one(t,cp,cp+capture);
  t=one(t,'\t\tVATTR_SET_ACTIVE(&va, va_dataprotect_class);','\t\tVATTR_SET_ACTIVE(&va, va_dataprotect_class);\n\t\tif(p1594_phase){p1594_class=va.va_dataprotect_class<=6?va.va_dataprotect_class:7;p1594_class_seen=1;}');
  t=finalReturn(t,4);
  return one(t,'\tp1594_attr(p1594_phase,4,&p1594_al,error);','\tp1594_attr(p1594_phase,4,&p1594_al,error);\n\tif(p1594_class_seen)hakios_p1594_record(p1594_phase,10,p1594_class,221,0,0,0,0,error);');
 });
 // Actual EINVAL branch after the VFS attempted its fallback. Record the
 // unsatisfied vnode-attribute mask, not just the public request.
 const fail='\t\t\t} else {\n\t\t\t\terror = EINVAL;\n\t\t\t}\n\t\t}\n\n\t\tif (error) {\n\t\t\tgoto out;\n\t\t}\n\t}\n\n\t//if a path is requested';
 const witness='\t\t\t} else {\n\t\t\t\terror = EINVAL;\n\t\t\t\tunsigned p1594_phase=hakios_p1594_phase();\n\t\t\t\tif(p1594_phase){\n\t\t\t\t\tuint64_t missing=vap->va_active & ~vap->va_supported;\n\t\t\t\t\thakios_p1594_record(p1594_phase,9,(unsigned)missing,(unsigned)(missing>>32),alp->commonattr,alp->fileattr,alp->dirattr,alp->forkattr,error);\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\n\t\tif (error) {\n\t\t\tgoto out;\n\t\t}\n\t}\n\n\t//if a path is requested';
 // Declarations must precede getattrlist_internal (which is earlier
 // than the syscall wrappers), not just precede fgetattrlist.
 s=one(s,'\n'+attrDecl+'\nint\nfgetattrlist(','\nint\nfgetattrlist(');
 s=one(s,'\nstatic int\ngetattrlist_parsetab(', '\n'+attrDecl+'\nstatic int\ngetattrlist_parsetab(');
 return one(s,fail,witness);
}
const xaDecl=decl+'static unsigned p1594_xattr_class(const char *name){\n\tif(!strcmp(name,"com.apple.FinderInfo"))return 1;\n\tif(!strcmp(name,"com.apple.ResourceFork"))return 2;\n\tif(!strcmp(name,"com.apple.quarantine"))return 3;\n\tif(!strcmp(name,"com.apple.decmpfs"))return 4;\n\tif(!strcmp(name,"com.apple.system.cprotect"))return 5;\n\tif(!strncmp(name,"com.apple.metadata:",19))return 6;\n\tif(!strncmp(name,"com.apple.",10))return 7;\n\treturn 8;\n}\n';
function xattrs(s){
 s=one(s,'\nint\ngetxattr(', '\n'+xaDecl+'\nint\ngetxattr(');
 for(const [name,kind,ctx] of [['getxattr',6,'ctx'],['fgetxattr',8,'vfs_context_current()']]){
  s=fun(s,name,t=>{
   const a='\terror = vn_getxattr(vp, attrname, auio, &attrsize, uap->options, '+ctx+');';
   t=one(t,'\tint error;','\tint error;\n\tunsigned p1594_phase=0;');
   return one(t,a,'\tp1594_phase=hakios_p1594_phase();\n'+a+'\n\tif(p1594_phase)hakios_p1594_record(p1594_phase,'+kind+',p1594_xattr_class(attrname),0,0,0,0,0,error);');
  });
 }
 return s;
}
// P1604 reopens only getxattr's existing result point, never the retired attrlist or fgetxattr hooks.
function p1604Xattr(s){
 const witness=xaDecl+'extern void hakios_p1604_xattr(unsigned,uintptr_t,unsigned,unsigned,const char *,int);\n';
 s=one(s,'\nint\ngetxattr(', '\n'+witness+'\nint\ngetxattr(');
 return fun(s,'getxattr',t=>{
  const a='\terror = vn_getxattr(vp, attrname, auio, &attrsize, uap->options, ctx);';
  return one(t,a,'\tunsigned p1604_phase=hakios_p1594_phase();\n'+a+'\n\tif(p1604_phase==1||p1604_phase==5||p1604_phase==6)hakios_p1604_xattr(p1604_phase,(uintptr_t)vp,vnode_vid(vp),p1594_xattr_class(attrname),attrname,error);');
 });
}
export function apply(root,retireXattr=false,retireAll=false,p1604=false){
 const specs=[
 ['bsd/vfs/vfs_attrlist.c','206dfc157ad7d64f21242354dfbbab7aa9216e2fc4f67580ad529191805634f4',attrs],
 ['bsd/vfs/vfs_syscalls.c','a12d289cd073fd84e5ba5a979cad529a4f747e9e7c28725b88c478a6ecf28231',xattrs]
 ];
 const files=specs.map(([rel,pin,fn])=>{
  const f=path.join(root,rel),s=read(f);
  // The fork builds a fresh pinned tree. Reapplication is refused;
  // no patching of an unverified vendor source or partial output.
  if(sha(s)!==pin)throw Error('P1594 source mismatch '+rel+' '+sha(s));
  return [f,p1604&&fn===xattrs?p1604Xattr(s):retireAll||(retireXattr&&fn===xattrs)?s:fn(s)];
 });
 for(const [f,s] of files){fs.writeFileSync(f,s);console.log('P1594 installed '+f);}
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url))apply(process.argv[2],process.argv[3]==='--retire-xattr',process.argv.includes('--retire-vfs'),process.argv.includes('--p1604-xattr'));
