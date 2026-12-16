#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../userland/src/metalvk/p1564_init.h"
#include "../../userland/src/metalvk/s9_bootarg_flag.h"
#include "../../userland/src/p1564_upload.h"
#include "../../drivers/power/hakios.p1563_window.h"
#include "../../drivers/power/max77705/hakios.p1553_lifecycle.h"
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
 assert(p1565_poster_rank("WeatherPoster")==6 && p1565_poster_rank("UnityPosterExtension")==7 && p1565_poster_rank("ExtragalacticPoster")==8);
 assert(!p1565_poster_rank("WeatherPoster2")&&!p1565_poster_rank("backboardd"));
 assert(p1565_open_phase(true,"CollectionsPoster",35984000)==1);
 assert(p1565_open_phase(true,"WeatherPoster",337897000)==2);
 assert(!p1565_open_phase(true,"PosterBoard",19999999)&&!p1565_open_phase(true,"PosterBoard",90000000));
 assert(!p1565_open_phase(true,"PosterBoard",314999999)&&!p1565_open_phase(true,"PosterBoard",380000000));
 assert(p1565_wait(1,36000000,36079999)&&!p1565_wait(1,36000000,36080000));
 assert(p1565_wait(2,338000000,338399999)&&!p1565_wait(2,338000000,338400000));
 assert(!p1565_wait(2,379900000,380000000)&&!p1565_wait(2,338000000,337999999));
 assert(!p1565_stagger_us(1,"WeatherPoster")&&!p1565_stagger_us(2,"PosterBoard"));
 assert(p1565_stagger_us(2,"ExtragalacticPoster")==70000);
 assert(p1569_stagger_us(true,2,"CollectionsPoster",337000000)==90000);
 assert(p1569_stagger_us(true,2,"ExtragalacticPoster",337000000)==630000);
 assert(!p1569_stagger_us(true,2,"PosterBoard",337000000));
 assert(!p1569_stagger_us(true,1,"WeatherPoster",35000000));
 assert(!p1569_stagger_us(false,2,"WeatherPoster",337000000));
 assert(!p1569_stagger_us(true,2,"ExtragalacticPoster",379900000));
 assert(!p1569_stagger_us(true,2,"backboardd",337000000));
 assert(p1576_registration_us(true,"CollectionsPoster",337000000)==45000);
 assert(p1576_registration_us(true,"ExtragalacticPoster",337000000)==315000);
 assert(!p1576_registration_us(true,"PosterBoard",337000000));
 assert(!p1576_registration_us(true,"SpringBoard",337000000));
 assert(!p1576_registration_us(false,"CollectionsPoster",337000000));
 assert(!p1576_registration_us(true,"CollectionsPoster",314999999));
 assert(!p1576_registration_us(true,"CollectionsPoster",380000000));
 assert(p1576_remaining_us(90000,45000,2)==45000);
 assert(!p1576_remaining_us(90000,100000,2));
 assert(p1576_remaining_us(90000,45000,3)==90000);
 assert(p1571_open_phase(true,true,"WeatherPoster",90000000)==3);
 assert(p1571_open_phase(true,true,"WeatherPoster",337000000)==2);
 assert(p1571_open_phase(true,true,"WeatherPoster",380000000)==3);
 assert(!p1571_open_phase(true,false,"WeatherPoster",380000000));
 assert(!p1571_open_phase(true,true,"PosterBoard",380000000));
 assert(!p1571_open_phase(true,true,"backboardd",380000000));
 assert(!p1571_open_phase(true,true,"WeatherPoster",450000000));
 assert(p1565_wait(3,380000000,380159999)&&!p1565_wait(3,380000000,380160000));
 assert(!p1565_wait(3,449900000,450000000));
 assert(p1571_stagger_us(3,"WeatherPoster",380000000)==100000);
 assert(!p1571_stagger_us(3,"PosterBoard",380000000)&&!p1571_stagger_us(3,"WeatherPoster",449999999));
 assert(p1571_early_cap(1066000,1,1,15000)==962000);
 assert(p1571_early_cap(650000,1,1,30000)==650000);
 assert(p1571_early_cap(1066000,0,1,30000)==1066000);
 assert(p1571_early_cap(1066000,1,0,30000)==1066000);
 assert(p1571_early_cap(1066000,1,1,14999)==1066000);
 assert(p1571_early_cap(1066000,1,1,65000)==1066000);
 assert(p1571_bg_target(80,10,962000,858000,650000,true)==53);
 assert(p1571_bg_target(80,10,962000,858000,962000,true)==80);
 assert(p1571_bg_target(80,10,962000,858000,650000,false)==80);
 assert(p1571_bg_target(25,10,962000,858000,650000,true)==25);
 assert(p1571_bg_target(80,21,962000,858000,650000,true)==80);
 assert(p1571_bg_target(80,10,650000,650000,650000,true)==80);
 assert(p1570_early_cap(1794000,1,1,20000)==1261000);
 assert(p1570_early_cap(1794000,1,1,19999)==1794000);
 assert(p1570_early_cap(1794000,1,1,60000)==1794000);
 assert(p1570_early_cap(962000,1,1,30000)==962000);
 assert(p1570_early_cap(1794000,0,1,30000)==1794000);
 assert(p1570_early_cap(1794000,1,0,30000)==1794000);
 assert(p1565_dual_window(1248000,0,1,314999)==1248000);
 assert(p1565_dual_window(1248000,0,1,315000)==1053000);
 assert(p1565_dual_window(1170000,1,1,337897)==962000);
 assert(p1565_dual_window(949000,0,1,337897)==949000);
 assert(p1565_dual_window(650000,1,1,337897)==650000);
 assert(p1565_dual_window(0,0,1,380000)==0 && p1565_dual_window(0,0,0,337897)==0);
 assert(!p1573_native_phase(true,"PosterBoard",376000000));
 assert(!p1573_native_phase(true,"backboardd",376000000));
 assert(!p1573_native_phase(false,"CollectionsPoster",376000000));
 assert(!p1573_native_phase(true,"CollectionsPoster",299999999));
 assert(p1573_native_phase(true,"CollectionsPoster",300000000)==4);
 assert(p1573_native_phase(true,"ExtragalacticPoster",449999999)==4);
 assert(!p1573_native_phase(true,"CollectionsPoster",450000000));
 assert(p1565_wait(4,376000000,376599999)&&!p1565_wait(4,376000000,376600000));
 assert(!p1565_wait(4,449999999,450000000));
 assert(p1572_late_cap(1066000,1,1,379999)==1066000);
 assert(p1572_late_cap(1066000,1,1,380000)==962000);
 assert(p1572_late_cap(1248000,0,1,390894)==1053000);
 assert(p1572_late_cap(650000,1,1,449999)==650000);
 assert(p1572_late_cap(949000,0,1,390894)==949000);
 assert(p1572_late_cap(1066000,1,1,450000)==1066000);
 assert(p1572_late_cap(1066000,1,0,390894)==1066000);
 assert(p1577_reactivation_cap(962000,1,1,324999)==962000);
 assert(p1577_reactivation_cap(962000,1,1,325000)==858000);
 assert(p1577_reactivation_cap(0,1,1,339888)==858000);
 assert(p1577_reactivation_cap(741000,1,1,339888)==741000);
 assert(p1577_reactivation_cap(1053000,0,1,339888)==1053000);
 assert(p1577_reactivation_cap(962000,1,0,339888)==962000);
 assert(p1577_reactivation_cap(962000,1,1,399999)==858000);
 assert(p1577_reactivation_cap(962000,1,1,400000)==962000);
 assert(p1587_poster_cap(962000,1,1,324999)==962000);
 assert(p1587_poster_cap(858000,1,1,325000)==741000);
 assert(p1587_poster_cap(0,1,1,375897)==741000);
 assert(p1587_poster_cap(650000,1,1,375897)==650000);
 assert(p1587_poster_cap(1053000,0,1,375897)==1053000);
 assert(p1587_poster_cap(858000,1,0,375897)==858000);
 assert(p1587_poster_cap(858000,1,1,399999)==741000);
 assert(p1587_poster_cap(858000,1,1,400000)==741000);
 assert(p1587_poster_cap(962000,1,1,469999)==741000);
 assert(p1587_poster_cap(962000,1,1,470000)==962000);
 assert(p1587_late_stagger_us(true,3,"CollectionsPoster",380000000)==90000);
 assert(p1587_late_stagger_us(true,3,"ExtragalacticPoster",449000000)==630000);
 assert(!p1587_late_stagger_us(true,3,"ExtragalacticPoster",449500000));
 assert(!p1587_late_stagger_us(true,3,"PosterBoard",380000000));
 assert(!p1587_late_stagger_us(true,3,"SpringBoard",380000000));
 assert(!p1587_late_stagger_us(true,2,"CollectionsPoster",375000000));
 assert(!p1587_late_stagger_us(false,3,"CollectionsPoster",380000000));
 for(unsigned cc=0;cc<256;cc++){unsigned state=cc&7;assert(p1565_cc_class(true,(uint8_t)cc)==(state<=2?state:3));assert(p1565_cc_class(false,(uint8_t)cc)==4);}
 size_t room=0;unsigned allocations=0;
 for(size_t n=0;n<506;n++){size_t next=p1564_forward_room(n,room);assert(next>n);if(next!=room)allocations++;room=next;}
 assert(room==512&&allocations==3&&p1564_forward_room(SIZE_MAX/sizeof(void*),SIZE_MAX/sizeof(void*))==0);
 struct p1592_selectors selectors={0};
 assert(!p1592_seen(&selectors,0)&&!p1592_seen(&selectors,1));
 p1592_record(&selectors,1);assert(p1592_seen(&selectors,1)&&selectors.inserted==1&&selectors.skipped==1);
 /* Force collision saturation, then prove no false duplicate. */
 uintptr_t colliding[17];unsigned found=0;
 for(uintptr_t i=2;found<17;i++)if(p1592_slot(i)==p1592_slot(1))colliding[found++]=i;
 for(unsigned i=0;i<15;i++){assert(!p1592_seen(&selectors,colliding[i]));p1592_record(&selectors,colliding[i]);assert(p1592_seen(&selectors,colliding[i]));}
 assert(selectors.inserted==16&&!p1592_seen(&selectors,colliding[15]));p1592_record(&selectors,colliding[15]);assert(selectors.overflow==1&&!p1592_seen(&selectors,colliding[15]));
 assert(!p1592_seen(&selectors,colliding[16]));
 assert(p1592_routine_log("p1580-poster-dispatch: pid=1")&&p1592_routine_log("p1592-registration: pid=1"));
 assert(!p1592_routine_log("the device could not be opened")&&!p1592_routine_log("p1562-poster-fault:"));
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
 puts("PASS P1565 dual cap, exact eight-process scope, early/late coordination bounds and vendor CCStat; P1564 row equivalence retained");
 return 0;
}
