/* Functional UI + actual renderer integration test. No SDL or target SDK. */
#include "cdz/render.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {uint16_t *pixels;int w,h;unsigned spans,fills;} Surface;
static unsigned asset_reads;
static void fill(void*ctx,int16_t x,int16_t y,int16_t w,int16_t h,uint16_t color){
    Surface*s=ctx;int xx,yy;
    assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=s->w&&y+h<=s->h);
    for(yy=y;yy<y+h;yy++)for(xx=x;xx<x+w;xx++)s->pixels[yy*s->w+xx]=color;
    ++s->fills;
}
static void span(void*ctx,int16_t x,int16_t y,const uint8_t*indices,uint16_t n,const uint16_t*palette){
    Surface*s=ctx;unsigned i;assert(x>=0&&y>=0&&y<s->h&&n&&x+n<=s->w);
    for(i=0;i<n;i++){assert(indices[i]!=0);s->pixels[y*s->w+x+i]=palette[indices[i]];}
    ++s->spans;
}
static bool read_asset(void*ctx,uint32_t off,void*data,uint16_t size){
    FILE*f=ctx;++asset_reads;return fseek(f,(long)off,SEEK_SET)==0&&fread(data,1,size,f)==size;
}
static bool read_header(void*ctx,uint32_t off,void*data,uint16_t size){
    if(off||size!=32)return false;
    memcpy(data,ctx,32);return true;
}
static void press(CdzUi*u,CdzGame*g,uint32_t key){cdz_ui_input(u,g,0);cdz_ui_input(u,g,key);}
static void press_n(CdzUi*u,CdzGame*g,uint32_t key,unsigned n){while(n--)press(u,g,key);}
static uint32_t surface_hash(const Surface*s){uint32_t h=2166136261u;int i;for(i=0;i<s->w*s->h;i++)h=(h^s->pixels[i])*16777619u;return h;}
static void finish_action(CdzUi*u,CdzGame*g){unsigned guard=1000;while(g->player.action_ticks&&guard--)cdz_ui_input(u,g,0);assert(guard);}
static void ground_item(CdzGame*g,uint16_t id,uint8_t quantity,uint8_t loaded){
    unsigned i;for(i=0;i<CDZ_LOOT_CAP;i++)if(!g->loot[i].item.id){
        g->loot[i].item=(CdzItem){id,quantity,100,loaded,0};g->loot[i].x=g->player.x;g->loot[i].y=g->player.y;++g->loot_count;return;}
    assert(0);
}
static void select_inventory(CdzUi*u,CdzGame*g,uint16_t id){
    unsigned i;if(u->screen!=CDZ_SCREEN_INVENTORY)press(u,g,CDZ_KEY_INVENTORY);
    if(u->focus)press(u,g,CDZ_KEY_SWITCH);
    for(i=0;i<CDZ_INVENTORY_CAP;i++)if(g->player.inventory[i].id==id)break;
    assert(i<CDZ_INVENTORY_CAP);
    while(u->selection!=i)press(u,g,CDZ_KEY_RIGHT);
}
static void primary_action(CdzUi*u,CdzGame*g,unsigned action){
    if(u->screen!=CDZ_SCREEN_INVENTORY)press(u,g,CDZ_KEY_INVENTORY);
    if(!u->focus)press(u,g,CDZ_KEY_SWITCH);
    while(u->selection!=CDZ_EQUIP_GUN)press(u,g,CDZ_KEY_DOWN);
    press(u,g,CDZ_KEY_INTERACT);assert(u->screen==CDZ_SCREEN_ITEM_ACTIONS);
    press_n(u,g,CDZ_KEY_DOWN,action);press(u,g,CDZ_KEY_CONFIRM);
}
static size_t write_save(void*ctx,const void*data,size_t n){return fwrite(data,1,n,ctx);}
static size_t read_save(void*ctx,void*data,size_t n){return fread(data,1,n,ctx);}
static int seek_save(void*ctx,uint32_t off){return fseek(ctx,(long)off,SEEK_SET);}
static void screenshot(const char*dir,const char*name,const Surface*s){
    char path[1024];FILE*f;int i;
    if(!dir)return;
    assert(snprintf(path,sizeof(path),"%s/%dx%d-%s.ppm",dir,s->w,s->h,name)>0);
    f=fopen(path,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",s->w,s->h);
    for(i=0;i<s->w*s->h;i++){uint16_t v=s->pixels[i];uint8_t rgb[3];
        rgb[0]=(uint8_t)(((v>>11)*255)/31);rgb[1]=(uint8_t)((((v>>5)&63)*255)/63);rgb[2]=(uint8_t)(((v&31)*255)/31);
        assert(fwrite(rgb,1,3,f)==3);}
    assert(fclose(f)==0);
}
static void ui_tests(CdzGame*g,CdzUi*u){
    uint32_t ticks,hash;unsigned guard;FILE*save;
    cdz_init(g,141,CDZ_NOVICE);cdz_ui_init(u,141,false);
    press(u,g,CDZ_KEY_CONFIRM);assert(u->screen==CDZ_SCREEN_CHARACTER);
    press(u,g,CDZ_KEY_CONFIRM);assert(u->screen==CDZ_SCREEN_PLAY&&u->has_game);
    ticks=g->ticks;press(u,g,CDZ_KEY_RIGHT);assert(g->ticks>ticks);
    press(u,g,CDZ_KEY_BACK);assert(u->screen==CDZ_SCREEN_PAUSE);
    ticks=g->ticks;cdz_ui_input(u,g,0);assert(g->ticks==ticks);
    press(u,g,CDZ_KEY_CONFIRM);assert(u->screen==CDZ_SCREEN_PLAY);
    /* Fixtures provide nearby loot, then real UI inputs perform every action. */
    memset(g->loot,0,sizeof(g->loot));g->loot_count=0;
    memset(g->entities,0,sizeof(g->entities));g->entity_count=0;
    ground_item(g,CDZ_ITEM_MOUNTAIN_PACK,1,0);press(u,g,CDZ_KEY_INTERACT);
    select_inventory(u,g,CDZ_ITEM_MOUNTAIN_PACK);press(u,g,CDZ_KEY_FIRE);
    assert(g->player.equipment[CDZ_EQUIP_PACK].id==CDZ_ITEM_MOUNTAIN_PACK);
    press(u,g,CDZ_KEY_BACK);ground_item(g,CDZ_ITEM_BEANS,1,0);press(u,g,CDZ_KEY_INTERACT);
    g->player.food=400;select_inventory(u,g,CDZ_ITEM_BEANS);press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);
    assert(u->screen==CDZ_SCREEN_ITEM_ACTIONS&&!g->player.action_ticks);
    press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);
    assert(u->screen==CDZ_SCREEN_PLAY&&g->player.action_ticks);finish_action(u,g);assert(g->player.food>400);
    ground_item(g,CDZ_ITEM_BURLAP,1,0);ground_item(g,CDZ_ITEM_ROPE,1,0);
    press(u,g,CDZ_KEY_INTERACT);press(u,g,CDZ_KEY_INTERACT);
    press(u,g,CDZ_KEY_CRAFT);press(u,g,CDZ_KEY_CONFIRM);finish_action(u,g);
    assert(cdz_inventory_count(g,CDZ_ITEM_IMPROVISED_BAG)==1);
    if(u->screen!=CDZ_SCREEN_PLAY)press(u,g,CDZ_KEY_BACK);
    ground_item(g,CDZ_ITEM_MOSIN,1,5);press(u,g,CDZ_KEY_INTERACT);
    select_inventory(u,g,CDZ_ITEM_MOSIN);press(u,g,CDZ_KEY_FIRE);
    assert(g->player.equipment[CDZ_EQUIP_GUN].id==CDZ_ITEM_MOSIN);
    press(u,g,CDZ_KEY_BACK);ground_item(g,CDZ_ITEM_COLT,1,7);press(u,g,CDZ_KEY_INTERACT);
    select_inventory(u,g,CDZ_ITEM_COLT);press(u,g,CDZ_KEY_FIRE);
    assert(g->player.equipment[CDZ_EQUIP_SIDEARM].id==CDZ_ITEM_COLT);
    primary_action(u,g,0);assert(g->player.active_weapon==CDZ_EQUIP_GUN);
    press(u,g,CDZ_KEY_BACK);ground_item(g,CDZ_ITEM_PU,1,0);press(u,g,CDZ_KEY_INTERACT);
    select_inventory(u,g,CDZ_ITEM_PU);press(u,g,CDZ_KEY_CONFIRM);press(u,g,CDZ_KEY_CONFIRM);
    assert(g->player.equipment[CDZ_EQUIP_GUN].attachment&7u);
    primary_action(u,g,5);assert(!(g->player.equipment[CDZ_EQUIP_GUN].attachment&7u));
    assert(cdz_inventory_count(g,CDZ_ITEM_PU)==1);
    primary_action(u,g,4);assert(g->player.equipment[CDZ_EQUIP_GUN].loaded==0);
    assert(cdz_inventory_count(g,CDZ_ITEM_AMMO762)==5);
    primary_action(u,g,3);guard=500;while(g->player.reload_ticks&&guard--)cdz_ui_input(u,g,0);
    assert(guard&&g->player.equipment[CDZ_EQUIP_GUN].loaded==5);
    press(u,g,CDZ_KEY_BACK);ground_item(g,CDZ_ITEM_HEADLAMP,1,50);press(u,g,CDZ_KEY_INTERACT);
    select_inventory(u,g,CDZ_ITEM_HEADLAMP);press(u,g,CDZ_KEY_FIRE);
    press(u,g,CDZ_KEY_SWITCH);press_n(u,g,CDZ_KEY_DOWN,CDZ_EQUIP_HEAD);
    press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);assert(u->screen==CDZ_SCREEN_ITEM_ACTIONS);
    press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);assert(g->player.equipment[CDZ_EQUIP_HEAD].attachment&1u);
    press(u,g,CDZ_KEY_BACK);ground_item(g,CDZ_ITEM_HUNTER_KNIFE,1,0);press(u,g,CDZ_KEY_INTERACT);
    select_inventory(u,g,CDZ_ITEM_HUNTER_KNIFE);press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);
    press(u,g,CDZ_KEY_DOWN);press(u,g,CDZ_KEY_CONFIRM);assert(g->player.equipment[CDZ_EQUIP_MELEE].id==CDZ_ITEM_HUNTER_KNIFE);
    press(u,g,CDZ_KEY_BACK);ground_item(g,CDZ_ITEM_HERRING,1,0);press(u,g,CDZ_KEY_INTERACT);
    press(u,g,CDZ_KEY_INVENTORY);press(u,g,CDZ_KEY_SWITCH);press_n(u,g,CDZ_KEY_DOWN,CDZ_EQUIP_MELEE);
    press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);press(u,g,CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT);
    assert(u->screen==CDZ_SCREEN_PLAY&&g->player.action_id==(0x4000u|CDZ_ITEM_HUNTER_KNIFE));finish_action(u,g);
    assert(!cdz_inventory_count(g,CDZ_ITEM_HERRING)&&cdz_inventory_count(g,CDZ_ITEM_SMALL_FILLET)==1);
    select_inventory(u,g,CDZ_ITEM_IMPROVISED_BAG);
    g->structures[0].type=CDZ_STRUCT_TENT;g->structures[0].x=g->player.x>>CDZ_TILE_SHIFT;
    g->structures[0].y=g->player.y>>CDZ_TILE_SHIFT;g->structures[0].health=100;g->structure_count=1;
    press(u,g,CDZ_KEY_DROP);assert(g->loot_count&&g->loot[0].flags&2u);
    press(u,g,CDZ_KEY_BACK);press(u,g,CDZ_KEY_INTERACT);assert(cdz_inventory_count(g,CDZ_ITEM_IMPROVISED_BAG)==1);
    press(u,g,CDZ_KEY_INVENTORY);assert(u->screen==CDZ_SCREEN_INVENTORY);
    ticks=g->ticks;cdz_ui_input(u,g,0);assert(g->ticks==ticks+1u);
    press(u,g,CDZ_KEY_SWITCH);assert(u->focus==1);
    press(u,g,CDZ_KEY_DOWN);assert(u->selection==1);
    press(u,g,CDZ_KEY_SWITCH);assert(u->focus==0);
    press(u,g,CDZ_KEY_BACK);assert(u->screen==CDZ_SCREEN_PLAY);
    press(u,g,CDZ_KEY_CRAFT);assert(u->screen==CDZ_SCREEN_CRAFT);
    press(u,g,CDZ_KEY_DOWN);assert(u->selection==1);
    press(u,g,CDZ_KEY_CRAFT);assert(u->screen==CDZ_SCREEN_PLAY);
    press(u,g,CDZ_KEY_MAP);assert(u->screen==CDZ_SCREEN_MAP);
    press(u,g,CDZ_KEY_BACK);assert(u->screen==CDZ_SCREEN_PLAY);
    g->player.perk_points=1;
    press(u,g,CDZ_KEY_PERKS);assert(u->screen==CDZ_SCREEN_PERKS);
    press(u,g,CDZ_KEY_CONFIRM);assert(g->player.perks&1u);
    press(u,g,CDZ_KEY_BACK);
    press(u,g,CDZ_KEY_BACK);assert(u->screen==CDZ_SCREEN_PAUSE);
    press(u,g,CDZ_KEY_DOWN);press(u,g,CDZ_KEY_CONFIRM);assert(u->requests&CDZ_UI_SAVE);
    save=tmpfile();assert(save);hash=cdz_state_hash(g);assert(cdz_save(g,write_save,save)==CDZ_OK);
    cdz_ui_io_result(u,g,CDZ_UI_SAVE,CDZ_OK);assert(u->has_save&&!(u->requests&CDZ_UI_SAVE));
    press(u,g,CDZ_KEY_BACK);assert(u->screen==CDZ_SCREEN_PLAY);g->player.blood=123;
    press(u,g,CDZ_KEY_LOAD);assert(u->requests&CDZ_UI_LOAD);
    assert(cdz_load(g,read_save,seek_save,save)==CDZ_OK);assert(cdz_state_hash(g)==hash);fclose(save);
    cdz_ui_io_result(u,g,CDZ_UI_LOAD,CDZ_OK);assert(u->screen==CDZ_SCREEN_PLAY);
    press(u,g,CDZ_KEY_EXIT);assert(u->requests&CDZ_UI_QUIT);u->requests=0;
    assert(cdz_validate(g));
}
int main(int argc,char**argv){
    static const int sizes[][2]={{320,240},{384,216},{320,528}};
    static const char*screen_names[]={"title","coast","pause","inventory","craft","perks","map","options","help","character","death","credits","records"};
    CdzGame*g=calloc(1,sizeof(*g));CdzUi ui;CdzAssets assets;FILE*f;
    const char*out=argc>1?argv[1]:NULL;unsigned si,screen,i;
    assert(g);f=fopen("assets/calcdayz.cdza","rb");assert(f);
    {uint8_t header[32],original[32];assert(fread(original,1,32,f)==32);
        memcpy(header,original,32);header[4]=1;assert(!cdz_assets_init(&assets,read_header,header));
        memcpy(header,original,32);header[20]=0xff;assert(!cdz_assets_init(&assets,read_header,header));
        memcpy(header,original,32);memset(header+28,0xff,4);assert(!cdz_assets_init(&assets,read_header,header));
    }
    assert(cdz_assets_init(&assets,read_asset,f));
    ui_tests(g,&ui);
    for(si=0;si<3;si++){
        Surface s;CdDraw d;uint16_t*memory;
        s.w=sizes[si][0];s.h=sizes[si][1];s.spans=s.fills=0;
        memory=malloc(((size_t)s.w*s.h+2u)*sizeof(uint16_t));assert(memory);memory[0]=0x1234;memory[(size_t)s.w*s.h+1u]=0xabcd;s.pixels=memory+1;
        d.ctx=&s;d.w=(int16_t)s.w;d.h=(int16_t)s.h;d.fill=fill;d.span=span;
        cdz_init(g,141,CDZ_NOVICE);cdz_ui_init(&ui,141,false);ui.has_game=1;ui.frame=20;
        for(screen=0;screen<=CDZ_SCREEN_ACHIEVEMENTS;screen++){
            if(screen==CDZ_SCREEN_INVENTORY){
                g->player.equipment[CDZ_EQUIP_PACK]=(CdzItem){CDZ_ITEM_MOUNTAIN_PACK,1,100,0,0};
                g->player.equipment[CDZ_EQUIP_GUN]=(CdzItem){CDZ_ITEM_MOSIN,1,80,5,0};
                g->player.equipment[CDZ_EQUIP_SIDEARM]=(CdzItem){CDZ_ITEM_COLT,1,90,7,0};
                g->player.equipment[CDZ_EQUIP_HEAD]=(CdzItem){CDZ_ITEM_CAP,1,90,0,0};
                {const uint16_t sample[]={1,18,24,41,37,39,13,77};unsigned j;for(j=0;j<8;j++)assert(cdz_give(g,(CdzItem){sample[j],1,90,0,0})==CDZ_OK);}
                g->player.perk_points=2;
            }
            ui.screen=(uint8_t)screen;ui.selection=0;ui.focus=0;ui.event_timer=0;
            cdz_render(g,&ui,&d,&assets);
            if(screen==CDZ_SCREEN_PERKS){
                /* The event rules grant +10 points, despite differing XML text.
                   Assert the visible prefix, not just a hidden model constant. */
                uint16_t label[18*7];int xx,yy,y=s.h-43;
                for(yy=0;yy<7;yy++)for(xx=0;xx<18;xx++)label[yy*18+xx]=s.pixels[(y+yy)*s.w+12+xx];
                fill(&s,12,(int16_t)y,18,7,cdz_palette[2]);cdz_text(&d,12,y,"+10",6);
                for(yy=0;yy<7;yy++)for(xx=0;xx<18;xx++)assert(label[yy*18+xx]==s.pixels[(y+yy)*s.w+12+xx]);
            }
            screenshot(out,screen_names[screen],&s);
            assert(memory[0]==0x1234&&memory[(size_t)s.w*s.h+1u]==0xabcd);
        }
        ui.screen=CDZ_SCREEN_INVENTORY;ui.focus=1;ui.selection=CDZ_EQUIP_GUN;
        cdz_render(g,&ui,&d,&assets);screenshot(out,"equipment",&s);
        ui.context_slot=CDZ_EQUIP_GUN;ui.context_gear=1;ui.screen=CDZ_SCREEN_ITEM_ACTIONS;ui.selection=4;
        cdz_render(g,&ui,&d,&assets);screenshot(out,"actions",&s);
        assert(g->building_count);
        {const CdzBuilding*b=&g->buildings[0];
            g->player.x=(uint16_t)((b->x+b->w/2)*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2);
            g->player.y=(uint16_t)((b->y+b->h+2)*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2);
            ui.screen=CDZ_SCREEN_PLAY;cdz_render(g,&ui,&d,&assets);screenshot(out,"town",&s);
            g->player.y=(uint16_t)((b->y+b->h/2)*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2);
            cdz_render(g,&ui,&d,&assets);screenshot(out,"interior",&s);
        }
        {unsigned before=asset_reads;cdz_render(g,&ui,&d,&assets);
            printf("warm world %dx%d: %u asset reads\n",s.w,s.h,asset_reads-before);}
        {uint32_t background;
            memset(g->entities,0,sizeof(g->entities));g->entity_count=0;
            cdz_render(g,&ui,&d,&assets);background=surface_hash(&s);
            g->entities[0].type=CDZ_ENTITY_INFECTED;g->entities[0].health=1000;
            g->entities[0].x=g->player.x-CDZ_TILE_UNIT;g->entities[0].y=g->player.y;g->entity_count=1;
            cdz_render(g,&ui,&d,&assets);assert(surface_hash(&s)!=background);screenshot(out,"entities",&s);
            background=surface_hash(&s);g->projectiles[0].life=5;g->projectiles[0].dx=20;
            g->projectiles[0].x=g->player.x+CDZ_TILE_UNIT/2;g->projectiles[0].y=g->player.y;
            cdz_render(g,&ui,&d,&assets);assert(surface_hash(&s)!=background);screenshot(out,"projectile",&s);
        }
        ui.screen=CDZ_SCREEN_INVENTORY;ui.focus=1;ui.selection=0;
        (void)cdz_ui_touch(&ui,100,48+7*15+2,s.w,s.h);assert(ui.selection==7);
        if(s.h>360){ui.screen=CDZ_SCREEN_PLAY;assert(cdz_ui_touch(&ui,44,s.h-76,s.w,s.h)==CDZ_KEY_UP);
            assert(cdz_ui_touch(&ui,110,s.h-76,s.w,s.h)==CDZ_KEY_SWITCH);
            assert(cdz_ui_touch(&ui,110,s.h-50,s.w,s.h)==CDZ_KEY_RELOAD);
            assert(cdz_ui_touch(&ui,100,30,s.w,s.h)==CDZ_KEY_INVENTORY);
            assert(cdz_ui_touch(&ui,160,30,s.w,s.h)==CDZ_KEY_CRAFT);}
        assert(cdz_start(g,141,CDZ_NOVICE,CDZ_SCENARIO_BREACH,CDZ_CHARACTER_SURVIVOR1)==CDZ_OK);
        cdz_ui_init(&ui,141,false);ui.has_game=1;ui.screen=CDZ_SCREEN_PLAY;cdz_ui_input(&ui,g,0);
        assert(ui.wave_ready);cdz_render(g,&ui,&d,&assets);screenshot(out,"breach-ready",&s);
        /* New Breach starts on matching floor colors: verify its visible player
           rather than trusting a downscaled contact sheet. Hide only the actor,
           then compare the central 15px crop where it must be drawn. */
        {uint16_t actor[225];unsigned changed=0;int xx,yy;
            int ax=s.w/2-7,ay=(s.h>360?s.h-96:s.h-31)/2+16-7;
            assert(g->vehicle==CDZ_NO_ENTITY);
            for(yy=0;yy<15;yy++)for(xx=0;xx<15;xx++)actor[yy*15+xx]=s.pixels[(ay+yy)*s.w+ax+xx];
            g->vehicle=0;cdz_render(g,&ui,&d,&assets);g->vehicle=CDZ_NO_ENTITY;
            for(yy=0;yy<15;yy++)for(xx=0;xx<15;xx++)changed+=actor[yy*15+xx]!=s.pixels[(ay+yy)*s.w+ax+xx];
            assert(changed>=16);printf("Breach %dx%d: %u visible player pixels\n",s.w,s.h,changed);
        }
        press(&ui,g,cdz_ui_touch(&ui,s.w/2,s.h>360?79:61,s.w,s.h));
        assert(!g->wave_ready&&g->wave==1&&g->entity_count);cdz_render(g,&ui,&d,&assets);screenshot(out,"breach-active",&s);
        assert(cdz_start(g,141,CDZ_NOVICE,CDZ_SCENARIO_BATTLE_ROYALE,CDZ_CHARACTER_SURVIVOR1)==CDZ_OK);
        g->zone.timer=1;cdz_ui_input(&ui,g,0);assert(g->zone.phase==1);
        cdz_render(g,&ui,&d,&assets);screenshot(out,"battle-royale",&s);
        press(&ui,g,CDZ_KEY_MAP);cdz_render(g,&ui,&d,&assets);screenshot(out,"battle-map",&s);
        ui.screen=CDZ_SCREEN_CHARACTER;ui.character=CDZ_CHARACTER_KATE;ui.selection=0;
        cdz_render(g,&ui,&d,&assets);screenshot(out,"locked-character",&s);
        for(i=0;i<assets.count;i+=97u)cdz_sprite(&assets,&d,(uint16_t)i,(int)(i%s.w)-150,(int)(i%s.h)-128);
        assert(memory[0]==0x1234&&memory[(size_t)s.w*s.h+1u]==0xabcd);
        printf("render %dx%d: %u spans, %u fills, all screens and clipping passed\n",s.w,s.h,s.spans,s.fills);
        free(memory);
    }
    fclose(f);free(g);puts("UI interaction, independent asset decode and viewport tests passed");return 0;
}
