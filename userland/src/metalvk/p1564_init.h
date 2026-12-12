#ifndef S9_P1564_INIT_H
#define S9_P1564_INIT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
static inline bool p1564_poster_name(const char *name){
    static const char *const names[]={"PosterBoard","CollectionsPoster","PridePosterExtension","EmojiPosterExtension","GradientPosterExtension"};
    if(!name)return false;
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(!strcmp(name,names[i]))return true;
    return false;
}
static inline bool p1564_open_window(bool enabled,const char *name,uint64_t us){
    return enabled && p1564_poster_name(name) && us>=325000000ull && us<365000000ull;
}
static inline bool p1564_lock_wait(uint64_t began,uint64_t now){
    return now>=began && now-began<400000ull && now<365000000ull;
}
static inline size_t p1564_forward_room(size_t count,size_t room){
    if(count<room)return room;
    if(count>=SIZE_MAX/sizeof(void *))return 0;
    size_t max=SIZE_MAX/sizeof(void *);
    if(!room)return max>=128?128:count+1;
    return room<=max/2 && room*2>count?room*2:count+1;
}
/* Only routine success/registration rows use one sink. All other rows,
 * including exception, missing selector and MPS evidence, keep old sinks. */
static inline bool p1564_routine_log(const char *s){
    static const char *const prefixes[]={
      "p1542-poster-backend:","P1275 typed layout shim ABI=1",
      "the class HakiosMetalDevice is registered","a device for the accelerator port ",
      "P12751 layout early_nil=","P12751 deferred_layout=","the device is opened, at -",
      "p1564-registration:","p1564-open-coord:","p1564-open-stage:"};
    if(!s)return false;
    if(!strncmp(s,"P12751 layout source=",21))return strstr(s," ABI=1 reason=installed")!=NULL;
    for(unsigned i=0;i<sizeof(prefixes)/sizeof(prefixes[0]);i++)if(!strncmp(s,prefixes[i],strlen(prefixes[i])))return true;
    return false;
}
#endif
