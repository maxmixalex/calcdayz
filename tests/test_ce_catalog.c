/* The same external data decoder runs on CE. Compare every reviewed record to
 * the regular C catalog, reject corruption, and refresh relocated names. */
#include "cdz/external_items.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const CdzItemDef expected[]={
#include "../src/core/items.inc"
};
static uint8_t data[16384],relocated[16384];
static CdzItemDef before[CDZ_EXTERNAL_ITEM_COUNT];
static void checksum(uint8_t*p,size_t size)
{
    uint32_t h=2166136261u;for(size_t i=16;i<size;i++){h^=p[i];h*=16777619u;}
    for(unsigned i=0;i<4;i++){p[12+i]=(uint8_t)h;h>>=8;}
}
int main(void)
{
    FILE*f=fopen("build/tests/catalog/CDZDATA.bin","rb");assert(f);
    size_t size=fread(data,1,sizeof(data),f);assert(!ferror(f)&&feof(f));fclose(f);
    assert(cdz_external_items_decode(data,size));
    for(unsigned i=0;i<CDZ_EXTERNAL_ITEM_COUNT;i++){
        const CdzItemDef*a=&expected[i],*b=cdz_item_def(a->id);assert(b);
        assert(!strcmp(a->name,b->name));
        assert(a->id==b->id&&a->flags==b->flags&&a->ammo==b->ammo&&a->equip==b->equip&&
            a->stack==b->stack&&a->damage==b->damage&&a->range==b->range&&a->capacity==b->capacity&&
            a->warmth==b->warmth&&a->armor==b->armor&&a->delay==b->delay&&a->food==b->food&&a->water==b->water);
    }
    memcpy(before,cdz_external_items,sizeof(before));
    data[18]^=0x80;assert(!cdz_external_items_decode(data,size));data[18]^=0x80;
    assert(!memcmp(before,cdz_external_items,sizeof(before)));
    memcpy(relocated,data,size);relocated[16]=relocated[17]=0;checksum(relocated,size);
    assert(!cdz_external_items_decode(relocated,size));assert(!memcmp(before,cdz_external_items,sizeof(before)));
    memcpy(relocated,data,size);relocated[18]=relocated[19]=0;checksum(relocated,size);
    assert(!cdz_external_items_decode(relocated,size));assert(!memcmp(before,cdz_external_items,sizeof(before)));
    assert(!cdz_external_items_decode(data,size-1));
    /* A different, otherwise valid catalog has its own correct checksum.
       The compiled expected signature must still reject that stale data. */
    memcpy(relocated,data,size);size_t name=(size_t)(before[0].name-(const char*)data);
    relocated[name]='X';checksum(relocated,size);
    assert(!cdz_external_items_decode(relocated,size));assert(!memcmp(before,cdz_external_items,sizeof(before)));
    memcpy(relocated,data,size);assert(cdz_external_items_decode(relocated,size));
    for(unsigned i=0;i<CDZ_EXTERNAL_ITEM_COUNT;i++){
        assert(cdz_external_items[i].name==(const char*)relocated+(before[i].name-(const char*)data));
        assert(!strcmp(cdz_external_items[i].name,expected[i].name));
    }
    puts("CE catalog: all199 definitions/names match, malformed data rejected, archive pointer refresh PASS");
    return 0;
}
