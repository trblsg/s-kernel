#ifndef HAKIOS_P1572_BATCH_H
#define HAKIOS_P1572_BATCH_H
#include <stdint.h>
#include <stdbool.h>
#define P1572_PAGE 4096u
#define P1572_MAX_PAGES 16u
/* The descriptor supplies the contiguous physical extent. Round DOWN,
 * never assume that the following physical page belongs to this BO. */
static inline unsigned p1572_segment_pages(uint64_t phys,uint64_t length,uint64_t remaining){
    if(!phys || (phys&(P1572_PAGE-1u)) || remaining<P1572_PAGE || (remaining&(P1572_PAGE-1u)))return 0;
    uint64_t bytes=length<remaining?length:remaining;
    uint64_t pages=bytes/P1572_PAGE;
    if(pages>P1572_MAX_PAGES)pages=P1572_MAX_PAGES;
    if(!pages || phys>UINT64_MAX-(pages*P1572_PAGE-1u))return 0;
    return (unsigned)pages;
}
static inline bool p1572_batch_range(uint64_t gpu,uint64_t phys,unsigned pages,uint64_t va_limit){
    if(!pages || pages>P1572_MAX_PAGES || !phys || (gpu&4095u) || (phys&4095u))return false;
    uint64_t bytes=(uint64_t)pages*P1572_PAGE;
    return gpu<va_limit && bytes<=va_limit-gpu && phys<=UINT64_MAX-(bytes-1u);
}
#endif
