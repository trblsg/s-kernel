#include <cassert>
#include <cstdio>
#include "../../userland/src/metalvk/P1547FunctionKey.h"
int main(){
    std::string a,b,c;
    unsigned char x[]={1,2,0,4},y[]={1,2,1,4};
    assert(p1547::begin(a,"frag",4,true,1));
    assert(p1547::constant(a,3,7,nullptr,0,x,sizeof x));
    assert(p1547::begin(b,"frag",4,true,1));
    assert(p1547::constant(b,3,7,nullptr,0,x,sizeof x));
    assert(a==b);
    assert(p1547::begin(b,"frag",4,true,1));
    assert(p1547::constant(b,3,7,nullptr,0,y,sizeof y));
    assert(a!=b);
    assert(p1547::begin(b,"frag",4,true,1));
    assert(p1547::constant(b,4,7,nullptr,0,x,sizeof x));
    assert(a!=b);
    assert(p1547::begin(b,"frag",4,true,1));
    assert(p1547::constant(b,3,8,nullptr,0,x,sizeof x));
    assert(a!=b);
    assert(p1547::begin(b,"frag",4,true,1));
    assert(p1547::constant(b,3,0,"#7",2,x,sizeof x));
    assert(a!=b);
    assert(p1547::begin(b,"frag",4,true,1));
    assert(p1547::constant(b,3,0,"a:b c",5,x,sizeof x));
    assert(p1547::begin(c,"frag",4,true,1));
    assert(p1547::constant(c,3,0,"a:b",3,x,sizeof x));
    assert(b!=c);
    assert(p1547::begin(a,"frag",4,false,0));
    assert(p1547::begin(b,"frag",4,true,0));assert(a!=b);
    assert(!p1547::begin(a,"a\0b",3,true,0));
    assert(!p1547::begin(a,nullptr,0,true,0));
    assert(p1547::begin(a,"frag",4,true,1));
    assert(!p1547::constant(a,3,7,nullptr,0,nullptr,4));
    assert(p1547::begin(a,"frag",4,true,1));
    std::string huge(4096,'x');
    assert(!p1547::constant(a,3,7,nullptr,0,huge.data(),huge.size()));
    std::puts("PASS P1547 exact ordered binary keys and bounded malformed bypass");
}
