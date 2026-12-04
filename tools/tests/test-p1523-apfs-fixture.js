const fs=require('fs'),path=require('path'),assert=require('assert');
const src=fs.readFileSync(path.join(process.argv[2],'bsd/miscfs/apfs/apfs_lib.c'),'utf8').replace(/\r\n/g,'\n');
const a=src.indexOf('int\napfs_readdir_resume('),b=src.indexOf('struct lookup_ctx {',a);
assert(a>=0&&b>a,'must use patched native source');
const pre=String.raw`
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#define APFS_TYPE_DIR_REC 9
#define APFS_J_DREC_LEN_MASK 0x3ff
#define APFS_DREC_TYPE_MASK 15
struct apfs_btree {unsigned dummy;};
struct apfs_vol {struct apfs_btree tree;bool hashed_names;};
struct apfs_cursor {struct apfs_btree *tree;unsigned pos;};
struct apfs_rec {const uint8_t *key,*val;uint16_t key_len,val_len;uint64_t obj_id;uint8_t type;};
typedef int (*apfs_dir_cb)(void *,const char *,size_t,uint64_t,uint8_t);
static unsigned seeks,steps,malformed;
static bool hashed;
static uint8_t key[20],val[18];
static uint16_t le16(const uint8_t*p){return (uint16_t)(p[0]|(p[1]<<8));}
static uint32_t le32(const uint8_t*p){return (uint32_t)le16(p)|((uint32_t)le16(p+2)<<16);}
static uint64_t le64(const uint8_t*p){return (uint64_t)le32(p)|((uint64_t)le32(p+4)<<32);}
static int apfs_seek(struct apfs_btree*t,uint64_t id,uint8_t ty,struct apfs_cursor*c){
    assert(id==42&&ty==APFS_TYPE_DIR_REC);seeks++;c->tree=t;c->pos=0;return 0;
}
static int apfs_cursor_next(struct apfs_cursor*c,struct apfs_rec*r){
    steps++;
    if(c->pos>=5)return ENOENT;
    unsigned p=c->pos++;
    memset(key,0,sizeof(key));memset(val,0,sizeof(val));
    key[8]=2;key[hashed?12:10]=(uint8_t)('a'+p);
    val[0]=(uint8_t)(100+p);val[16]=8;
    *r=(struct apfs_rec){.key=key,.val=val,.key_len=(uint16_t)(malformed==p+1?1:sizeof(key)),.val_len=sizeof(val),.obj_id=42,.type=APFS_TYPE_DIR_REC};
    return 0;
}
`;
const post=String.raw`
struct sink {unsigned next,budget,n;};
static int cb(void*ctx,const char*name,size_t n,uint64_t id,uint8_t type){
    struct sink*s=ctx;
    if(!s->budget)return EEXIST;
    assert(n==1&&name[0]==(char)('a'+s->next)&&id==100+s->next&&type==8);
    s->next++;s->budget--;s->n++;return 0;
}
int main(void){
    for(unsigned form=0;form<2;form++){
        struct apfs_vol v={.hashed_names=form!=0},other={.hashed_names=form!=0};
        struct apfs_cursor resume={0};
        struct sink s={.budget=2};
        hashed=v.hashed_names;seeks=steps=malformed=0;
        assert(apfs_readdir_resume(&v,42,cb,&s,&resume,false)==EEXIST);
        assert(s.n==2&&resume.tree==&v.tree&&resume.pos==2&&seeks==1);
        s.budget=2;
        assert(apfs_readdir_resume(&v,42,cb,&s,&resume,true)==EEXIST);
        assert(s.n==4&&resume.pos==4&&seeks==1);
        s.budget=5;
        assert(apfs_readdir_resume(&v,42,cb,&s,&resume,true)==0);
        assert(s.n==5&&resume.tree==NULL&&seeks==1&&steps==8);
        s=(struct sink){.budget=1};
        assert(apfs_readdir_resume(&v,42,cb,&s,&resume,false)==EEXIST);
        s=(struct sink){.budget=1};
        assert(apfs_readdir_resume(&other,42,cb,&s,&resume,true)==EEXIST);
        assert(resume.tree==&other.tree&&resume.pos==1&&seeks==3);
        malformed=2;s.budget=3;
        assert(apfs_readdir_resume(&other,42,cb,&s,&resume,true)==EIO&&resume.tree==NULL);
        malformed=0;s=(struct sink){.budget=5};
        assert(apfs_readdir(&v,42,cb,&s)==0&&s.n==5);
    }
    puts("PASS native APFS readdir resume: hashed/plain, unread record, stale tree, error and legacy wrapper");
    return 0;
}
`;
fs.writeFileSync(process.argv[3],pre+src.slice(a,b)+post);
