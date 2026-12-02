#include "cdz/external_items.h"
#include "cdz/catalog_signature.h"
#include <string.h>

CdzItemDef cdz_external_items[CDZ_EXTERNAL_ITEM_COUNT];
static uint16_t little16(const uint8_t *p)
{return(uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t little32(const uint8_t *p)
{return(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int cdz_external_items_decode(const uint8_t *data,size_t size)
{
    const size_t names=16u+18u*CDZ_EXTERNAL_ITEM_COUNT;
    if(!data||size!=CDZ_CATALOG_DATA_BYTES||size<names||memcmp(data,"CDZD",4)||little16(data+4)!=1||
       little16(data+6)!=CDZ_EXTERNAL_ITEM_COUNT||little32(data+8)!=size||
       little32(data+12)!=CDZ_CATALOG_DATA_HASH)return 0;
    uint32_t hash=2166136261u;
    for(size_t i=16;i<size;i++){hash^=data[i];hash*=16777619u;}
    if(hash!=little32(data+12))return 0;
    unsigned previous=0;
    for(unsigned i=0;i<CDZ_EXTERNAL_ITEM_COUNT;i++){
        const uint8_t *p=data+16u+i*18u;
        unsigned offset=little16(p),id=little16(p+2);
        if(id<=previous||id==97||offset<names||offset>=size||
           !memchr(data+offset,0,size-offset)||!p[9])return 0;
        previous=id;
    }
    for(unsigned i=0;i<CDZ_EXTERNAL_ITEM_COUNT;i++){
        const uint8_t *p=data+16u+i*18u;
        CdzItemDef*d=&cdz_external_items[i];
        d->name=(const char *)(data+little16(p));
        d->id=little16(p+2);d->flags=little16(p+4);d->ammo=little16(p+6);
        d->equip=p[8];d->stack=p[9];d->damage=p[10];d->range=p[11];
        d->capacity=p[12];d->warmth=p[13];d->armor=p[14];d->delay=p[15];
        d->food=(int8_t)p[16];d->water=(int8_t)p[17];
    }
    return 1;
}
