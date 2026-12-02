/* Offline README capture driver, using the real shared core, UI and renderer.
 *
 * Compile this file with all shared core and renderer C files and -Iinclude.
 * build/readme-captures/record_demo build/readme-captures [assets/calcdayz.cdza]
 *
 * Fixtures only establish a reproducible initial scene: seed, position, nearby
 * actors, carried equipment and ingredients. Every recorded transition then
 * comes from cdz_ui_input(), which advances the actual 20 Hz model, followed
 * by cdz_render(). No frames are interpolated and no hardware FPS is measured.
 */
#include "cdz/render.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define make_dir(path) _mkdir(path)
#else
#define make_dir(path) mkdir(path, 0755)
#endif

#define DEMO_SEED 141u
#define CAPTURE_HZ 20u
#define CENTER(tile) ((uint16_t)((tile)*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2u))

typedef struct { uint16_t *pixels; int width,height; } Surface;
typedef struct {
    const char *name,*description;
    unsigned width,height,frames;
} Clip;
static CdzGame game;
static CdzUi ui;
static const Clip clips[]={
    {"combat","Generated city courtyard; prepared equipment and three infected; movement, live projectile combat, reload and exploration through keyboard inputs.",320,240,200},
    {"craft","Generated hunting camp; prepared burlap and rope; real inventory navigation, five-second bag crafting and equipping the result.",320,240,240},
    {"portrait","Same city fixture at the portrait layout; movement, firing and inventory navigation use the actual touch-to-input mapping.",320,528,200}
};
static void die(const char *message) { perror(message); exit(EXIT_FAILURE); }
static void mkdirs(const char *path) {
    char buffer[1024]; size_t i,n=strlen(path);
    if(n>=sizeof(buffer)){fprintf(stderr,"Output path is too long\n");exit(EXIT_FAILURE);}
    memcpy(buffer,path,n+1);
    for(i=1;i<=n;i++)if(buffer[i]=='/'||buffer[i]=='\0') {
        char saved=buffer[i];buffer[i]='\0';
        if(make_dir(buffer)&&errno!=EEXIST)die(buffer);
        buffer[i]=saved;
    }
}
static void fill(void *context,int16_t x,int16_t y,int16_t w,int16_t h,uint16_t color) {
    Surface *s=context;int xx,yy;
    assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=s->width&&y+h<=s->height);
    for(yy=y;yy<y+h;yy++)for(xx=x;xx<x+w;xx++)s->pixels[yy*s->width+xx]=color;
}
static void span(void *context,int16_t x,int16_t y,const uint8_t *indices,uint16_t count,const uint16_t *palette) {
    Surface *s=context;unsigned i;
    assert(x>=0&&y>=0&&y<s->height&&count&&x+count<=s->width);
    for(i=0;i<count;i++)s->pixels[y*s->width+x+(int)i]=palette[indices[i]];
}
static bool asset_read(void *context,uint32_t offset,void *data,uint16_t bytes) {
    FILE *file=context;
    return !fseek(file,(long)offset,SEEK_SET)&&fread(data,1,bytes,file)==bytes;
}
static uint32_t pixel_hash(const Surface *s) {
    uint32_t hash=2166136261UL;size_t i,n=(size_t)s->width*s->height;
    for(i=0;i<n;i++){hash^=s->pixels[i];hash*=16777619UL;}
    return hash;
}
static void write_ppm(const char *directory,unsigned index,const Surface *s) {
    char path[1200];uint8_t row[320*3];int x,y;FILE *file;
    assert(s->width<=320);
    if(snprintf(path,sizeof(path),"%s/frame-%04u.ppm",directory,index)<0)die("frame filename");
    file=fopen(path,"wb");if(!file)die(path);
    if(fprintf(file,"P6\n%d %d\n255\n",s->width,s->height)<0)die(path);
    for(y=0;y<s->height;y++) {
        for(x=0;x<s->width;x++) {
            uint16_t color=s->pixels[y*s->width+x];
            row[x*3]=(uint8_t)(((color>>11)*255u)/31u);
            row[x*3+1]=(uint8_t)((((color>>5)&63u)*255u)/63u);
            row[x*3+2]=(uint8_t)(((color&31u)*255u)/31u);
        }
        if(fwrite(row,3,(size_t)s->width,file)!=(size_t)s->width)die(path);
    }
    if(fclose(file))die(path);
}
static CdzItem item(uint16_t id,uint8_t quantity,uint8_t loaded) {
    return (CdzItem){id,quantity,100,loaded,0};
}
static void give(uint16_t id,uint8_t quantity) {
    assert(cdz_give(&game,item(id,quantity,0))==CDZ_OK);
}
static void clear_courtyard(unsigned x0,unsigned y0,unsigned x1,unsigned y1) {
    unsigned x,y;
    /* This fixture clears vegetation only. Original generated building
       metadata remains in place and supplies actual doors/walls/collision. */
    for(y=y0/4;y<=y1/4;y++)for(x=x0/4;x<=x1/4;x++)
        game.tiles[y*CDZ_COARSE_W+x]=CDZ_TILE_GRASS;
}
static void infected(unsigned slot,unsigned x,unsigned y,uint8_t type) {
    CdzEntity *e=&game.entities[slot];
    assert(slot<CDZ_ENTITY_CAP&&cdz_walkable(&game,(int)x,(int)y));
    *e=(CdzEntity){.x=CENTER(x),.y=CENTER(y),.home_x=CENTER(x),.home_y=CENTER(y),
        .health=1000,.timer=200,.type=type,.direction=6,.target=CDZ_NO_ENTITY};
    ++game.entity_count;
}
static void fixture(unsigned scene) {
    unsigned i;
    cdz_init(&game,DEMO_SEED,CDZ_NOVICE);cdz_ui_init(&ui,DEMO_SEED,false);
    ui.has_game=1;ui.screen=CDZ_SCREEN_PLAY;ui.show_help=1;
    memset(game.entities,0,sizeof(game.entities));game.entity_count=0;
    memset(game.projectiles,0,sizeof(game.projectiles));
    memset(game.loot,0,sizeof(game.loot));game.loot_count=0;
    memset(game.structures,0,sizeof(game.structures));game.structure_count=0;
    memset(game.player.inventory,0,sizeof(game.player.inventory));
    memset(game.player.equipment,0,sizeof(game.player.equipment));
    /* Prevent an unrelated first-visit spawn from changing the recording's
       fixed starting cast. Actor AI, survival and combat remain unmodified. */
    for(i=0;i<CDZ_LOCATION_CAP;i++)game.locations[i].flags|=1;
    game.weather=CDZ_WEATHER_CLEAR;game.weather_timer=600;
    game.time_of_day=CDZ_DAY_TICKS/2;game.encounter_timer=600;
    game.player.facing=2;game.player.active_weapon=CDZ_EQUIP_GUN;
    if(scene==1) {
        game.player.x=CENTER(105);game.player.y=CENTER(301);
        clear_courtyard(100,299,115,306);
        game.player.equipment[CDZ_EQUIP_SHIRT]=item(CDZ_ITEM_HOODIE,1,0);
        game.player.equipment[CDZ_EQUIP_PANTS]=item(CDZ_ITEM_JEANS,1,0);
        game.player.equipment[CDZ_EQUIP_HEAD]=item(CDZ_ITEM_CAP,1,0);
        give(CDZ_ITEM_BURLAP,1);give(CDZ_ITEM_ROPE,1);give(CDZ_ITEM_BEANS,1);give(CDZ_ITEM_BANDAGE,1);
        game.structures[0]=(CdzStructure){.timer=300,.x=108,.y=302,.type=CDZ_STRUCT_CAMPFIRE,.health=100,.flags=1,.quantity=1};
        game.structure_count=1;
    } else {
        game.player.x=CENTER(138);game.player.y=CENTER(140);
        clear_courtyard(137,136,157,144);
        game.player.equipment[CDZ_EQUIP_SHIRT]=item(CDZ_ITEM_GORKA_JACKET,1,0);
        game.player.equipment[CDZ_EQUIP_PANTS]=item(CDZ_ITEM_GORKA_PANTS,1,0);
        game.player.equipment[CDZ_EQUIP_HEAD]=item(CDZ_ITEM_ARMY_HELMET,1,0);
        game.player.equipment[CDZ_EQUIP_PACK]=item(CDZ_ITEM_TALOON,1,0);
        game.player.equipment[CDZ_EQUIP_GUN]=item(CDZ_ITEM_M4,1,15);
        give(CDZ_ITEM_AMMO556,40);give(CDZ_ITEM_BANDAGE,1);give(CDZ_ITEM_BEANS,1);
        infected(0,149,140,CDZ_ENTITY_INFECTED);
        infected(1,152,138,CDZ_ENTITY_FAST_INFECTED);
        infected(2,155,141,CDZ_ENTITY_INFECTED);
    }
    assert(cdz_walkable(&game,game.player.x>>CDZ_TILE_SHIFT,game.player.y>>CDZ_TILE_SHIFT));
    assert(cdz_validate(&game));
}
static uint32_t keyboard_input(unsigned scene,unsigned frame) {
    if(scene==0) {
        if(frame<20)return CDZ_KEY_RIGHT;
        if(frame>=32&&frame<52)return CDZ_KEY_FIRE;
        if(frame>=52&&frame<70)return CDZ_KEY_RIGHT;
        if(frame==70)return CDZ_KEY_RELOAD;
        if(frame>=124&&frame<144)return CDZ_KEY_FIRE;
        if(frame>=144&&frame<172)return CDZ_KEY_UP;
        return 0;
    }
    switch(frame) {
    case 20:return CDZ_KEY_INVENTORY;
    case 30:return CDZ_KEY_RIGHT;
    case 40:return CDZ_KEY_CRAFT;
    case 60:return CDZ_KEY_CONFIRM;
    case 160:return CDZ_KEY_INVENTORY;
    case 170:case 174:return CDZ_KEY_RIGHT;
    case 180:return CDZ_KEY_CONFIRM;
    case 190:return CDZ_KEY_DOWN;
    case 194:return CDZ_KEY_CONFIRM;
    case 204:return CDZ_KEY_BACK;
    default:return frame>=206&&frame<221?CDZ_KEY_RIGHT:0;
    }
}
static uint32_t touch_input(unsigned frame,int *x,int *y) {
    *x=*y=-1;
    if(frame>=20&&frame<60){*x=80;*y=470;}
    else if(frame>=60&&frame<96){*x=295;*y=465;}
    else if(frame==100){*x=96;*y=31;}
    else if(frame==130){*x=304;*y=10;}
    else if(frame>=140&&frame<180){*x=45;*y=450;}
    return *x>=0?cdz_ui_touch(&ui,*x,*y,320,528):0;
}
static unsigned live_projectiles(void) {
    unsigned i,n=0;for(i=0;i<CDZ_PROJECTILE_CAP;i++)if(game.projectiles[i].life)++n;return n;
}
static void record(unsigned scene,const char *root,CdzAssets *assets,FILE *metadata) {
    const Clip *clip=&clips[scene];char directory[1100],path[1200];FILE *trace;
    Surface surface={NULL,(int)clip->width,(int)clip->height};CdDraw draw;
    uint32_t initial_hash,first_frame_hash=0,last_frame_hash=0;unsigned i,changed=0,projectile_frames=0,action_frames=0;
    if(snprintf(directory,sizeof(directory),"%s/%s",root,clip->name)<0)die("clip directory");
    mkdirs(directory);snprintf(path,sizeof(path),"%s/frames.csv",directory);
    trace=fopen(path,"w");if(!trace)die(path);
    fprintf(trace,"frame,simulation_tick,keys,touch_x,touch_y,screen,action_ticks,projectiles,blood,loaded,kills,state_hash,pixel_hash\n");
    surface.pixels=malloc((size_t)clip->width*clip->height*sizeof(uint16_t));if(!surface.pixels)die("framebuffer");
    draw=(CdDraw){&surface,(int16_t)clip->width,(int16_t)clip->height,fill,span};
    fixture(scene);initial_hash=cdz_state_hash(&game);
    for(i=0;i<clip->frames;i++) {
        int touch_x=-1,touch_y=-1;
        uint32_t keys=scene==2?touch_input(i,&touch_x,&touch_y):keyboard_input(scene,i);
        cdz_ui_input(&ui,&game,keys);
        assert(!ui.requests&&game.mode==CDZ_ALIVE);
        cdz_render(&game,&ui,&draw,assets);
        uint32_t hash=pixel_hash(&surface);unsigned flying=live_projectiles();
        if(i&&hash!=last_frame_hash)++changed;
        if(!i)first_frame_hash=hash;
        last_frame_hash=hash;
        if(flying)++projectile_frames;
        if(game.player.action_ticks)++action_frames;
        write_ppm(directory,i,&surface);
        fprintf(trace,"%u,%lu,%lu,%d,%d,%u,%u,%u,%u,%u,%u,%08lx,%08lx\n",i,
            (unsigned long)game.ticks,(unsigned long)keys,touch_x,touch_y,ui.screen,game.player.action_ticks,
            flying,game.player.blood,cdz_active_weapon(&game)->loaded,game.player.kills,
            (unsigned long)cdz_state_hash(&game),(unsigned long)hash);
        if(i%20u==0)assert(cdz_validate(&game));
    }
    if(scene==1)assert(game.player.equipment[CDZ_EQUIP_PACK].id==CDZ_ITEM_IMPROVISED_BAG&&action_frames>=99);
    else assert(game.player.kills>0&&projectile_frames>0);
    assert(changed>clip->frames/3u&&cdz_validate(&game));
    fprintf(metadata,"%s    {\"name\":\"%s\",\"width\":%u,\"height\":%u,\"frames\":%u,\"duration_seconds\":%u,\"seed\":%u,\"fixture\":true,\"description\":\"%s\",\"initial_state_hash\":\"%08lx\",\"final_state_hash\":\"%08lx\",\"first_frame_hash\":\"%08lx\",\"last_frame_hash\":\"%08lx\",\"changed_frames\":%u,\"projectile_frames\":%u,\"action_frames\":%u,\"final_kills\":%u}",
        scene?",\n":"",clip->name,clip->width,clip->height,clip->frames,clip->frames/CAPTURE_HZ,DEMO_SEED,
        clip->description,(unsigned long)initial_hash,(unsigned long)cdz_state_hash(&game),
        (unsigned long)first_frame_hash,(unsigned long)last_frame_hash,changed,projectile_frames,action_frames,game.player.kills);
    if(fclose(trace))die(path);
    free(surface.pixels);
    printf("%s: %u actual frames, %ux%u, %us; %u changed frames, %u projectile frames, %u timed-action frames, %u kills\n",
        clip->name,clip->frames,clip->width,clip->height,clip->frames/CAPTURE_HZ,changed,projectile_frames,action_frames,game.player.kills);
    fflush(stdout);
}
int main(int argc,char **argv) {
    const char *root=argc>1?argv[1]:"build/readme-captures";
    const char *pack=argc>2?argv[2]:"assets/calcdayz.cdza";
    char path[1200];FILE *file,*metadata;CdzAssets assets;unsigned i;
    mkdirs(root);file=fopen(pack,"rb");if(!file)die(pack);
    if(!cdz_assets_init(&assets,asset_read,file)){fprintf(stderr,"Invalid CDZA pack: %s\n",pack);return EXIT_FAILURE;}
    snprintf(path,sizeof(path),"%s/metadata.json",root);metadata=fopen(path,"w");if(!metadata)die(path);
    fprintf(metadata,"{\n  \"schema\":1,\n  \"simulation_hz\":%u,\n  \"capture_hz\":%u,\n  \"source\":\"shared native C core + UI + renderer\",\n  \"hardware_capture\":false,\n  \"interpolated_frames\":false,\n  \"clips\":[\n",CDZ_TICK_HZ,CAPTURE_HZ);
    for(i=0;i<sizeof(clips)/sizeof(clips[0]);i++)record(i,root,&assets,metadata);
    fprintf(metadata,"\n  ]\n}\n");
    if(fclose(metadata)||fclose(file))die("closing capture files");
    return EXIT_SUCCESS;
}
