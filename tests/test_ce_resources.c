#include "../platform/ce/resources.h"
#include "cdz/external_items.h"
#include "ce_mock/fileioc.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *pack[2],*catalog[2],open_handle[48];
static size_t pack_size,catalog_size;
static unsigned bank,opens,closes;
static int missing_catalog,missing_chunk=-1,unarchived;
uint8_t ti_Open(const char*name,const char*mode)
{
    unsigned h=0;assert(mode[0]=='r');
    if(!strcmp(name,"CDZDATA")){if(missing_catalog)return 0;h=1;}
    else if(!memcmp(name,"CDZA",4)){
        unsigned chunk=(unsigned)atoi(name+4);
        if((int)chunk==missing_chunk||chunk*60000u>=pack_size)return 0;
        h=chunk+2;
    }
    assert(h&&h<48&&!open_handle[h]);open_handle[h]=1;++opens;return(uint8_t)h;
}
void ti_Close(uint8_t h){assert(open_handle[h]);open_handle[h]=0;++closes;}
int ti_IsArchived(uint8_t h){assert(open_handle[h]);return !unarchived;}
uint16_t ti_GetSize(uint8_t h)
{
    assert(open_handle[h]);if(h==1)return(uint16_t)catalog_size;
    size_t n=pack_size-(h-2u)*60000u;return(uint16_t)(n>60000?60000:n);
}
void*ti_GetDataPtr(uint8_t h)
{assert(open_handle[h]);return h==1?catalog[bank]:pack[bank]+(h-2u)*60000u;}
static uint8_t*read_file(const char*name,size_t*size)
{
    FILE*f=fopen(name,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);
    rewind(f);uint8_t*p=malloc((size_t)n);assert(p);assert(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;
}
int main(void)
{
    pack[0]=read_file("assets/calcdayz.cdza",&pack_size);catalog[0]=read_file("build/tests/catalog/CDZDATA.bin",&catalog_size);
    pack[1]=malloc(pack_size);catalog[1]=malloc(catalog_size);assert(pack[1]&&catalog[1]);
    CdzAssets assets;
    missing_catalog=1;assert(!cdz_ce_resources_init(&assets));missing_catalog=0;
    missing_chunk=1;assert(!cdz_ce_resources_init(&assets));missing_chunk=-1;
    unarchived=1;assert(!cdz_ce_resources_init(&assets));unarchived=0;
    --catalog_size;assert(!cdz_ce_resources_init(&assets));++catalog_size;
    catalog[0][0]^=1;assert(!cdz_ce_resources_init(&assets));catalog[0][0]^=1;
    assert(cdz_ce_resources_init(&assets));assert(opens==closes);
    for(unsigned round=0;round<4;round++){
        unsigned old=bank;bank^=1;
        memcpy(pack[bank],pack[old],pack_size);memcpy(catalog[bank],catalog[old],catalog_size);
        memset(pack[old],0xa5,pack_size);memset(catalog[old],0xa5,catalog_size);
        cdz_ce_refresh_assets();assert(opens==closes);
        assert(!strcmp(cdz_item_def(CDZ_ITEM_BANDAGE)->name,"Bandage"));
        for(unsigned i=0;i<CDZ_EXTERNAL_ITEM_COUNT;i++){
            const uint8_t*p=(const uint8_t*)cdz_external_items[i].name;
            assert(p>=catalog[bank]&&p<catalog[bank]+catalog_size);
        }
        for(size_t offset=0;offset<pack_size;offset+=59999){
            uint8_t bytes[80];size_t n=pack_size-offset;if(n>sizeof(bytes))n=sizeof(bytes);
            assert(assets.read(assets.ctx,(uint32_t)offset,bytes,(uint16_t)n));
            assert(!memcmp(bytes,pack[bank]+offset,n));
        }
    }
    free(pack[0]);free(pack[1]);free(catalog[0]);free(catalog[1]);
    puts("CE resources: missing/unarchived/truncated data refused, four poisoned archive relocations reopened/refreshed PASS");return 0;
}
