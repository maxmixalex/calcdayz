/* Invalid records carry a correct CRC: rejection must come from semantic
 * validation, and must leave every byte of the active game unchanged. */
#include "cdz/game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint8_t data[CDZ_SAVE_MAX]; size_t size,pos; } File;
static CdzGame original, probe, active, before;
static File baseline, alternate, damaged;
static unsigned checked;
static size_t write_file(void *context,const void *data,size_t n)
{File*f=context;assert(f->pos+n<=sizeof(f->data));memcpy(f->data+f->pos,data,n);f->pos+=n;f->size=f->pos;return n;}
static size_t read_file(void *context,void *data,size_t n)
{File*f=context;if(n>f->size-f->pos)n=f->size-f->pos;memcpy(data,f->data+f->pos,n);f->pos+=n;return n;}
static int seek_file(void *context,uint32_t offset)
{File*f=context;if(offset>f->size)return-1;f->pos=offset;return 0;}
static void encode(const CdzGame*g,File*f)
{memset(f,0,sizeof(*f));assert(cdz_save(g,write_file,f)==CDZ_OK);assert(f->size==cdz_save_size());}
static size_t changed_field(void)
{
    encode(&probe,&alternate);assert(alternate.size==baseline.size);
    for(size_t i=16;i<baseline.size;i++)if(baseline.data[i]!=alternate.data[i])return i;
    assert(!"probe did not change a serialized field");return 0;
}
static void checksum(File*f)
{
    uint32_t crc=0xffffffffu;
    for(size_t i=16;i<f->size;i++){crc^=f->data[i];for(unsigned b=0;b<8;b++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}
    crc^=0xffffffffu;for(unsigned i=0;i<4;i++){f->data[12+i]=(uint8_t)crc;crc>>=8;}
}
static void reject(size_t offset,unsigned value,unsigned bytes,CdzResult expected)
{
    damaged=baseline;assert(offset+bytes<=damaged.size);
    for(unsigned i=0;i<bytes;i++){damaged.data[offset+i]=(uint8_t)value;value>>=8;}
    checksum(&damaged);damaged.pos=0;active=before;
    CdzResult result=cdz_load(&active,read_file,seek_file,&damaged);
    if(result!=expected){fprintf(stderr,"semantic offset %zu: expected %d, got %d\n",offset,expected,result);assert(result==expected);}
    assert(!memcmp(&active,&before,sizeof(active)));++checked;
}
int main(void)
{
    cdz_init(&original,141,CDZ_NOVICE);cdz_init(&before,999,CDZ_REGULAR);
    original.player.inventory[0]=(CdzItem){CDZ_ITEM_BANDAGE,1,100,0,0};encode(&original,&baseline);
    probe=original;probe.player.x^=1;reject(changed_field(),0xffff,2,CDZ_ERR_FORMAT);
    probe=original;--probe.player.food;reject(changed_field(),1001,2,CDZ_ERR_FORMAT);
    probe=original;probe.player.inventory[0].id=CDZ_ITEM_BLOOD_BAG;
    size_t item=changed_field();reject(item,0xffff,2,CDZ_ERR_FORMAT);reject(item+2,0,1,CDZ_ERR_FORMAT);reject(item+3,101,1,CDZ_ERR_FORMAT);
    probe=original;probe.player.level=2;reject(changed_field(),0,1,CDZ_ERR_FORMAT);
    probe=original;probe.entities[0].x^=1;reject(changed_field(),0xffff,2,CDZ_ERR_FORMAT);
    probe=original;
    for(unsigned i=0;i<CDZ_ENTITY_CAP;i++)if(probe.entities[i].type){memset(&probe.entities[i],0,sizeof(probe.entities[i]));--probe.entity_count;break;}
    reject(changed_field(),original.entity_count+1u,1,CDZ_ERR_FORMAT);
    probe=original;probe.tiles[0]=(uint8_t)((probe.tiles[0]+1)%CDZ_TILE_COUNT);reject(changed_field(),255,1,CDZ_ERR_FORMAT);
    probe=original;probe.locations[0].flags^=1;reject(changed_field()-3,255,1,CDZ_ERR_FORMAT);
    probe=original;probe.buildings[0].x^=1;reject(changed_field(),512,2,CDZ_ERR_FORMAT);
    reject(4,2,1,CDZ_ERR_VERSION);reject(8,1,4,CDZ_ERR_FORMAT);
    probe=original;probe.zone.phase=1;reject(changed_field(),4,1,CDZ_ERR_FORMAT);
    probe=original;probe.zone.radius=1;reject(changed_field(),17001,2,CDZ_ERR_FORMAT);
    probe=original;probe.wave_ready=1;reject(changed_field(),2,1,CDZ_ERR_FORMAT);
    probe=original;probe.radiation=1;reject(changed_field(),201,1,CDZ_ERR_FORMAT);
    probe=original;probe.projectiles[0].x=1;reject(changed_field(),0xffff,2,CDZ_ERR_FORMAT);
    probe=original;probe.projectiles[0].dx=1;reject(changed_field(),513,2,CDZ_ERR_FORMAT);
    probe=original;probe.projectiles[0].owner=1;reject(changed_field(),CDZ_ENTITY_CAP,1,CDZ_ERR_FORMAT);
    /* The high nibble stores aimed state and the three-bit headshot bonus
     * index. A stored active projectile cannot carry transient impact flags
     * or a scope bonus without an aimed shot. */
    original.projectiles[0].life=2;
    original.projectiles[0].weapon=CDZ_ITEM_FNX;
    original.projectiles[0].owner=CDZ_NO_ENTITY;
    original.projectiles[0].flags=CDZ_PF_AIMED|CDZ_PF_BONUS_MASK;
    encode(&original,&baseline);active=before;baseline.pos=0;
    assert(cdz_load(&active,read_file,seek_file,&baseline)==CDZ_OK);
    assert(active.projectiles[0].flags==original.projectiles[0].flags);
    probe=original;probe.projectiles[0].flags^=CDZ_PF_ARROW;
    size_t flags=changed_field();
    reject(flags,CDZ_PF_HEADSHOT,1,CDZ_ERR_FORMAT);
    reject(flags,16,1,CDZ_ERR_FORMAT);
    /* A legitimate timed craft must survive a save, while an out-of-range
     * tagged recipe must fail before the second, mutating decode pass. */
    assert(cdz_craft(&original,CDZ_RECIPE_RAGS)==CDZ_OK);assert(original.player.action_ticks);
    encode(&original,&baseline);active=before;baseline.pos=0;
    assert(cdz_load(&active,read_file,seek_file,&baseline)==CDZ_OK);
    assert(active.player.action_id==original.player.action_id&&active.player.action_ticks==original.player.action_ticks);
    probe=original;probe.player.action_id=(uint16_t)(0x8000u|CDZ_RECIPE_BAG);reject(changed_field(),0xffff,2,CDZ_ERR_FORMAT);
    printf("save semantics: %u valid-CRC invalid-record cases preserve active state; pending craft roundtrip PASS\n",checked);
    return 0;
}
