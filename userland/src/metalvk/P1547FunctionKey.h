// Exact ordered function specialization identity. Never use the journal text
// as a cache key: a named constant can contain delimiters.
#ifndef P1547_FUNCTION_KEY_H
#define P1547_FUNCTION_KEY_H
#include <cstdint>
#include <cstddef>
#include <string>
#include <cstring>
namespace p1547 {
static constexpr size_t key_limit=4096;
static inline bool append(std::string &s,const void *p,size_t n){
    if(n>key_limit || s.size()>key_limit-n || (n && !p))return false;
    if(n)s.append(static_cast<const char *>(p),n);
    return true;
}
static inline bool word(std::string &s,uint64_t v){
    unsigned char a[8];for(unsigned i=0;i<8;i++)a[i]=(unsigned char)(v>>(8*i));
    return append(s,a,sizeof(a));
}
static inline bool blob(std::string &s,const void *p,size_t n){
    return word(s,n)&&append(s,p,n);
}
static inline bool begin(std::string &s,const char *name,size_t n,bool specialized,size_t count){
    s.clear();return name && n && n<=key_limit && !memchr(name,0,n) &&
        word(s,specialized?1:0) && blob(s,name,n) && word(s,count);
}
static inline bool constant(std::string &s,uint64_t type,uint64_t index,const char *name,size_t nameLen,const void *p,size_t n){
    if(!p || !n || (name && (!nameLen || nameLen>key_limit || memchr(name,0,nameLen))))return false;
    return word(s,type)&&word(s,name?1:0)&&word(s,index)&&blob(s,name,name?nameLen:0)&&blob(s,p,n);
}
}
#endif
