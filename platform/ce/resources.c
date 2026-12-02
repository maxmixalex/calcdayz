#include "resources.h"
#include "cdz/external_items.h"
#include <fileioc.h>
#include <string.h>

#define CHUNK_BYTES 60000UL
#define CHUNK_COUNT 44u
static const uint8_t *chunks[CHUNK_COUNT];
static uint16_t chunk_size[CHUNK_COUNT];

static bool load_catalog(void)
{
    uint8_t h=ti_Open("CDZDATA","r");
    bool ok=h&&ti_IsArchived(h)&&cdz_external_items_decode(ti_GetDataPtr(h),ti_GetSize(h));
    if(h)ti_Close(h);
    return ok;
}
static bool scan_chunks(void)
{
    for (unsigned i = 0; i < CHUNK_COUNT; ++i) {
        char name[] = "CDZA0000";
        name[6] = (char)('0' + i / 10u); name[7] = (char)('0' + i % 10u);
        uint8_t h = ti_Open(name, "r");
        chunks[i] = h && ti_IsArchived(h) ? ti_GetDataPtr(h) : NULL;
        chunk_size[i] = h ? ti_GetSize(h) : 0;
        if (h) ti_Close(h);
    }
    return chunks[0] != NULL;
}
static bool asset_read(void *ctx, uint32_t offset, void *data, uint16_t count)
{
    (void)ctx;
    uint8_t *out = data;
    while (count) {
        unsigned chunk = (unsigned)(offset / CHUNK_BYTES);
        unsigned pos = (unsigned)(offset % CHUNK_BYTES);
        if (chunk >= CHUNK_COUNT || !chunks[chunk] || pos >= chunk_size[chunk]) return false;
        unsigned n = chunk_size[chunk] - pos;
        if (n > count) n = count;
        memcpy(out, chunks[chunk] + pos, n);
        out += n; offset += n; count -= n;
    }
    return true;
}
bool cdz_ce_resources_init(CdzAssets *assets)
{
    if(!load_catalog()||!scan_chunks()||!cdz_assets_init(assets,asset_read,NULL))return false;
    uint32_t remaining=assets->size;
    for(unsigned i=0;remaining;i++){
        unsigned n=remaining>CHUNK_BYTES?CHUNK_BYTES:(unsigned)remaining;
        if(i>=CHUNK_COUNT||!chunks[i]||chunk_size[i]!=n)return false;
        remaining-=n;
    }
    return true;
}
void cdz_ce_refresh_assets(void)
{
    /* Save commits can collect/repack archive flash. No renderer or item-name
     * access occurs inside the save codec; rebuild every cached flash pointer
     * before the next frame, on both success and failure paths. */
    load_catalog();scan_chunks();
}
