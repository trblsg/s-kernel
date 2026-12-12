#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../userland/src/metalvk/p1564_init.h"
#include "../../userland/src/metalvk/s9_bootarg_flag.h"
#include "../../userland/src/p1564_upload.h"
static void old_row(uint8_t *to,const uint8_t *from,size_t row,size_t used,bool alpha,bool bgra){
 memset(to,0,row);
 if(!alpha)memcpy(to,from,used<row?used:row);
 else for(size_t at=0;at+4<=used&&at+4<=row;at+=4){
  to[at]=from[at+(bgra?1:3)];to[at+1]=from[at+2];to[at+2]=from[at+(bgra?3:1)];to[at+3]=from[at];
 }
}
int main(void){
 assert(s9_has_boot_flag("hi=2 c64=1","c64=1")&&!s9_has_boot_flag("c64=10","c64=1"));
 assert(p1564_poster_name("PosterBoard")&&p1564_poster_name("PridePosterExtension"));
 assert(!p1564_poster_name("backboardd")&&!p1564_poster_name("PosterBoard2")&&!p1564_poster_name(NULL));
 assert(!p1564_open_window(true,"PosterBoard",324999999));
 assert(p1564_open_window(true,"PosterBoard",325000000));
 assert(p1564_open_window(true,"CollectionsPoster",364999999));
 assert(!p1564_open_window(true,"PosterBoard",365000000));
 assert(!p1564_open_window(false,"PosterBoard",340000000));
 assert(!p1564_open_window(true,"backboardd",340000000));
 assert(p1564_lock_wait(340000000,340399999));
 assert(!p1564_lock_wait(340000000,340400000)&&!p1564_lock_wait(340000000,339999999));
 assert(!p1564_lock_wait(364900000,365000000));
 size_t room=0;unsigned allocations=0;
 for(size_t n=0;n<506;n++){size_t next=p1564_forward_room(n,room);assert(next>n);if(next!=room)allocations++;room=next;}
 assert(room==512&&allocations==3&&p1564_forward_room(SIZE_MAX/sizeof(void*),SIZE_MAX/sizeof(void*))==0);
 assert(p1564_routine_log("P12751 layout source=SPI ABI=1 reason=installed"));
 assert(!p1564_routine_log("P12751 layout source=SPI ABI=0 reason=failed"));
 assert(p1564_routine_log("the class HakiosMetalDevice is registered"));
 assert(!p1564_routine_log("the device could not be opened"));
 assert(!p1564_routine_log("p1562-poster-fault:")&&!p1564_routine_log("asked and not implemented:"));
 assert(p1564_upload_span(4608,2313,1125,4));
 assert(!p1564_upload_span(SIZE_MAX,2,1,4)&&!p1564_upload_span(4,1,SIZE_MAX,4));
 for(size_t row=1;row<=129;row++)for(size_t used=0;used<=row+7;used++)for(unsigned m=0;m<4;m++){
  uint8_t from[129],actual[145],expected[145];for(size_t i=0;i<sizeof(from);i++)from[i]=(uint8_t)(17*i+row+m);
  memset(actual,0xe7,sizeof(actual));memset(expected,0xe7,sizeof(expected));
  old_row(expected+8,from,row,used,m&1,m&2);
  p1564_upload_row(actual+8,from,row,used,m&1,m&2);
  assert(!memcmp(actual,expected,sizeof(actual)));
 }
 puts("PASS P1564 exact scope, bounded wait, geometric selector table and byte-for-byte row conversion with canaries");
 return 0;
}
