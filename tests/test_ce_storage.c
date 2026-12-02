/* Compile the actual CE save backend against an in-memory AppVar filesystem.
 * Crash at each mutation boundary and verify one complete generation survives.
 * This verifies storage semantics, not CE OS latency or hardware RAM usage. */
#include "cdz/platform.h"
#include "ce_mock/fileioc.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

typedef struct { char name[9]; uint8_t bytes[4096]; uint16_t size; bool archived; } Var;
typedef struct { int var; uint16_t pos; } Handle;
static Var vars[20], baseline[20];
static Handle handles[16];
static CdzGame old_game, new_game, loaded;
static jmp_buf power_loss;
static unsigned operation, fail_at, peak_ram, refreshes;
static void checkpoint(void) { if (++operation == fail_at) longjmp(power_loss, 1); }
static void measure(void)
{
    unsigned ram = 0;
    for (unsigned i=0;i<20;i++) if(vars[i].name[0]&&!vars[i].archived) ram += vars[i].size;
    if(ram>peak_ram)peak_ram=ram;
    assert(ram<=4096);
}
void cdz_ce_refresh_assets(void) { ++refreshes; }
uint8_t ti_Open(const char *name, const char *mode)
{
    int v=-1,h=-1;
    for(int i=0;i<20;i++)if(!strcmp(vars[i].name,name)){v=i;break;}
    if(mode[0]=='w'){
        checkpoint();
        if(v<0)for(int i=0;i<20;i++)if(!vars[i].name[0]){v=i;break;}
        assert(v>=0);memset(&vars[v],0,sizeof(vars[v]));strcpy(vars[v].name,name);
        checkpoint();
    }
    if(v<0)return 0;
    for(int i=1;i<16;i++)if(!handles[i].var){h=i;break;}
    assert(h>0);handles[h].var=v+1;handles[h].pos=0;return(uint8_t)h;
}
void ti_Close(uint8_t h) { assert(h&&handles[h].var);handles[h].var=0; }
void ti_Delete(const char *name)
{
    checkpoint();for(int i=0;i<20;i++)if(!strcmp(vars[i].name,name))memset(&vars[i],0,sizeof(vars[i]));checkpoint();
}
uint16_t ti_GetSize(uint8_t h) { assert(h&&handles[h].var);return vars[handles[h].var-1].size; }
void *ti_GetDataPtr(uint8_t h) { assert(h&&handles[h].var);return vars[handles[h].var-1].bytes; }
size_t ti_Read(void *data,size_t size,size_t count,uint8_t h)
{
    Handle*f=&handles[h];Var*v=&vars[f->var-1];size_t n=size*count;
    assert(h&&f->var&&size);if(n>(size_t)(v->size-f->pos))n=(size_t)(v->size-f->pos);
    memcpy(data,v->bytes+f->pos,n);f->pos+=(uint16_t)n;return n/size;
}
size_t ti_Write(const void *data,size_t size,size_t count,uint8_t h)
{
    Handle*f=&handles[h];Var*v=&vars[f->var-1];size_t n=size*count;
    assert(h&&f->var&&size&&f->pos+n<=4096);checkpoint();
    memcpy(v->bytes+f->pos,data,n);f->pos+=(uint16_t)n;if(f->pos>v->size)v->size=f->pos;measure();
    checkpoint();return count;
}
uint8_t ti_SetArchiveStatus(bool archive,uint8_t h)
{
    assert(h&&handles[h].var);checkpoint();vars[handles[h].var-1].archived=archive;checkpoint();return 1;
}
static void reset_handles(void) { memset(handles,0,sizeof(handles));operation=0;fail_at=0; }
static void check_generation(void)
{
    memset(&loaded,0,sizeof(loaded));assert(cdz_platform_load(&loaded)==CDZ_OK);
    assert(cdz_state_hash(&loaded)==cdz_state_hash(&old_game)||cdz_state_hash(&loaded)==cdz_state_hash(&new_game));
    assert(cdz_validate(&loaded));
}
int main(void)
{
    cdz_init(&old_game,141,CDZ_NOVICE);new_game=old_game;
    new_game.player.food=321;new_game.player.water=432;
    assert(cdz_platform_save(&old_game)==CDZ_OK);
    memcpy(baseline,vars,sizeof(vars));reset_handles();
    assert(cdz_platform_save(&new_game)==CDZ_OK);unsigned boundaries=operation;
    check_generation();assert(cdz_state_hash(&loaded)==cdz_state_hash(&new_game));
    for(unsigned crash=1;crash<=boundaries;crash++){
        memcpy(vars,baseline,sizeof(vars));reset_handles();fail_at=crash;
        if(!setjmp(power_loss))cdz_platform_save(&new_game);
        reset_handles();check_generation();
    }
    memcpy(vars,baseline,sizeof(vars));reset_handles();assert(cdz_platform_save(&new_game)==CDZ_OK);
    /* Newest generation is bank A after B's first save. Corrupt its data. */
    for(unsigned i=0;i<20;i++)if(!strcmp(vars[i].name,"CDZSA00"))vars[i].bytes[24]^=1;
    assert(cdz_platform_load(&loaded)==CDZ_OK);assert(cdz_state_hash(&loaded)==cdz_state_hash(&old_game));
    printf("CE storage: %u crash boundaries, corruption fallback, max %u B temporary AppVar PASS\n",boundaries,peak_ram);
    return 0;
}
