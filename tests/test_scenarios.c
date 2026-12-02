#include "../src/core/internal.h"
#include <assert.h>
#include <stdio.h>

static CdzGame g,restored;
static uint8_t save_bytes[CDZ_SAVE_MAX];
static size_t save_pos,save_length;
static size_t write_save(void*ctx,const void*data,size_t n)
{(void)ctx;assert(save_pos+n<=sizeof(save_bytes));memcpy(save_bytes+save_pos,data,n);save_pos+=n;save_length=save_pos;return n;}
static size_t read_save(void*ctx,void*data,size_t n)
{(void)ctx;if(n>save_length-save_pos)n=save_length-save_pos;memcpy(data,save_bytes+save_pos,n);save_pos+=n;return n;}
static int seek_save(void*ctx,uint32_t p)
{(void)ctx;if(p>save_length)return-1;save_pos=p;return 0;}
static void roundtrip(void)
{
    save_pos=save_length=0;assert(cdz_validate(&g));assert(cdz_save(&g,write_save,NULL)==CDZ_OK);
    memset(&restored,0,sizeof(restored));assert(cdz_load(&restored,read_save,seek_save,NULL)==CDZ_OK);
    assert(cdz_state_hash(&g)==cdz_state_hash(&restored));
}
static void start(CdzScenario mode)
{cdz_init(&g,141,CDZ_NOVICE);assert(cdz_start(&g,141,CDZ_NOVICE,mode,CDZ_CHARACTER_SURVIVOR1)==CDZ_OK);}
static void scenario_ticks(unsigned ticks)
{while(ticks--){++g.ticks;cdz_scenario_tick(&g);}}
static void clear_actors(void)
{memset(g.entities,0,sizeof(g.entities));g.entity_count=0;}
static unsigned count_type(unsigned type)
{unsigned n=0;for(unsigned i=0;i<CDZ_ENTITY_CAP;i++)n+=g.entities[i].type==type;return n;}
static unsigned loot_quantity(unsigned id)
{unsigned n=0;for(unsigned i=0;i<CDZ_LOOT_CAP;i++)if(g.loot[i].item.id==id)n+=g.loot[i].item.quantity;return n;}
static void test_radiation_and_wildlife(void)
{
    start(CDZ_SCENARIO_RADIATION);clear_actors();
    memset(g.player.equipment,0,sizeof(g.player.equipment));
    g.player.x=CDZ_CENTER(g.radiation_x);g.player.y=CDZ_CENTER(g.radiation_y);
    g.ticks=20;cdz_scenario_second(&g);assert(g.radiation>0);
    /* A gas mask contributes its insulation, without granting immunity. */
    g.radiation=0;g.player.equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_GASMASK,1,50);
    cdz_scenario_second(&g);assert(g.radiation>0);
    for(unsigned i=0;i<5;i++)g.player.equipment[i]=cdz_make_item(CDZ_ITEM_GORKA_JACKET,1,100);
    g.radiation=0;cdz_scenario_second(&g);assert(!g.radiation);
    memset(g.player.equipment,0,sizeof(g.player.equipment));
    g.radiation=199;roundtrip();
    g.player.x=g.player.y=32;g.player.blood=1000;g.radiation=100;
    g.ticks=100;cdz_scenario_second(&g);assert(g.radiation==99&&g.player.blood==980);
    g.ticks=120;cdz_scenario_second(&g);assert(g.radiation==99&&g.player.blood==980);
    start(CDZ_SCENARIO_WILDLIFE);unsigned counts[3]={0};
    for(unsigned i=0;i<6000;i++){
        unsigned type=cdz_wildlife(&g);
        assert(type==CDZ_ENTITY_WOLF||type==CDZ_ENTITY_DEER||type==CDZ_ENTITY_RABBIT);
        ++counts[type==CDZ_ENTITY_WOLF?0:type==CDZ_ENTITY_DEER?1:2];
    }
    assert(counts[0]>3600&&counts[0]<4400&&counts[1]>800&&counts[1]<1200&&counts[2]>800&&counts[2]<1200);
}
static void test_battle_royale(void)
{
    static const unsigned waits[]={2000,1400,800,400},shrinks[]={1800,1200,600,300};
    static const uint16_t radii[]={12000,6000,3000,1500};
    start(CDZ_SCENARIO_BATTLE_ROYALE);assert(!g.zone.phase&&g.zone.timer==3600);
    scenario_ticks(3599);assert(!g.zone.phase);scenario_ticks(1);
    assert(g.zone.phase==1&&g.zone.radius==17000&&g.zone.stage==0);
    for(unsigned stage=0;stage<4;stage++){
        assert(g.zone.stage==stage&&g.zone.phase==1&&g.zone.target_radius==radii[stage]);
        uint16_t old_radius=g.zone.radius,target_x=g.zone.target_x,target_y=g.zone.target_y;
        roundtrip();scenario_ticks(waits[stage]);assert(g.zone.phase==2);
        scenario_ticks(shrinks[stage]/2);assert(g.zone.radius<old_radius&&g.zone.radius>radii[stage]);
        roundtrip();
        for(unsigned i=0;i<40;i++){++g.ticks;++restored.ticks;cdz_scenario_tick(&g);cdz_scenario_tick(&restored);}
        assert(cdz_state_hash(&g)==cdz_state_hash(&restored));
        scenario_ticks(shrinks[stage]-shrinks[stage]/2-40);
        assert(g.zone.x==target_x&&g.zone.y==target_y);
        if(stage<3)assert(g.zone.radius==radii[stage]&&g.zone.phase==1);
    }
    assert(g.zone.phase==3&&g.zone.timer==12000&&g.zone.radius==0);
    scenario_ticks(12000);assert(g.zone.phase==1&&g.zone.stage==0);
    /* Circle containment must not degrade into an axis-aligned square. */
    g.zone.x=g.zone.y=16000;g.zone.radius=1000;g.zone.stage=2;
    g.player.x=16750;g.player.y=16750;g.player.blood=1000;
    cdz_scenario_second(&g);assert(g.player.blood==970);
    g.player.x=16500;g.player.y=16500;cdz_scenario_second(&g);assert(g.player.blood==970);
}
static void test_breach(void)
{
    static const unsigned counts[]={8,32,40,40,60,32};
    start(CDZ_SCENARIO_BREACH);assert(g.wave_ready&&!g.wave&&!g.entity_count&&!g.loot_count);
    g.player.food=400;g.player.water=450;
    for(unsigned i=0;i<120;i++){CdzInput input={0};cdz_step(&g,&input);}
    assert(g.player.food==400&&g.player.water==450&&g.wave_ready&&!g.wave);
    for(unsigned wave=1;wave<=12;wave++){
        unsigned stage=(wave-1)%6,cycle=(wave-1)/6+1,total=counts[stage]*cycle;
        assert(cdz_start_wave(&g)==CDZ_OK);assert(g.wave==wave&&!g.wave_ready);
        assert(g.player.food==1000&&g.player.water==1000&&g.player.warmth==1000);
        assert(g.entity_count+g.wave_pending==total);
        assert(cdz_start_wave(&g)==CDZ_ERR_BLOCKED);
        if(wave==3)assert(count_type(CDZ_ENTITY_INFECTED)==24&&count_type(CDZ_ENTITY_FAST_INFECTED)==16);
        if(wave==6)for(unsigned i=0;i<CDZ_ENTITY_CAP;i++)if(g.entities[i].type)assert(g.entities[i].weapon==CDZ_ITEM_PM);
        roundtrip();unsigned removed=0;
        while(g.wave_pending){
            assert(g.entity_count==CDZ_ENTITY_CAP);
            cdz_entity_damage(&g,0,10000,1);assert(g.entities[0].type==CDZ_ENTITY_CORPSE);++removed;
            scenario_ticks(1);
        }
        assert(removed+g.entity_count==total);
        clear_actors();scenario_ticks(1);assert(g.wave_ready);
        if(wave==1){
            unsigned guns=0;
            for(unsigned i=0;i<CDZ_LOOT_CAP;i++)if(g.loot[i].item.id){
                const CdzItemDef*d=cdz_item_def(g.loot[i].item.id);
                if(d&&(d->flags&CDZ_IF_GUN)){assert(g.loot[i].item.loaded==d->capacity);++guns;}
            }
            assert(guns==1);
        }
        if(wave==2)assert(loot_quantity(CDZ_ITEM_BLOOD_BAG)==1&&loot_quantity(CDZ_ITEM_SALINE)==1&&
                         loot_quantity(CDZ_ITEM_ENERGY_DRINK)==1&&loot_quantity(CDZ_ITEM_BANDAGE)==3);
        if(wave==3)assert(loot_quantity(CDZ_ITEM_BARBED_WIRE)==2&&loot_quantity(CDZ_ITEM_LANDMINE)==2&&loot_quantity(CDZ_ITEM_CLAYMORE)==2);
        memset(g.loot,0,sizeof(g.loot));g.loot_count=0;
        scenario_ticks(400);assert(g.wave==wave&&g.wave_ready);
    }
}
static void test_public_enemy_and_casual(void)
{
    start(CDZ_SCENARIO_PUBLIC_ENEMY);clear_actors();
    unsigned a=cdz_spawn(&g,CDZ_ENTITY_NEUTRAL,g.player.x+200,g.player.y);
    unsigned b=cdz_spawn(&g,CDZ_ENTITY_FRIENDLY,g.player.x+300,g.player.y);
    unsigned z=cdz_spawn(&g,CDZ_ENTITY_INFECTED,g.player.x+2000,g.player.y);
    g.ticks=5980;cdz_scenario_second(&g);assert(g.entities[a].type==CDZ_ENTITY_NEUTRAL);
    g.ticks=6000;cdz_scenario_second(&g);assert(g.player.karma==-100);
    assert(g.entities[a].type==CDZ_ENTITY_BANDIT&&g.entities[b].type==CDZ_ENTITY_BANDIT);
    assert((g.entities[a].flags&CDZ_EF_ALERT)&&(g.entities[z].flags&CDZ_EF_ALERT));roundtrip();
    start(CDZ_SCENARIO_CASUAL);clear_actors();
    g.island=2;g.player.perks=1u<<CDZ_PERK_HAMSTER;g.player.x=8000;g.player.y=9000;
    cdz_player_damage(&g,1001,CDZ_DEATH_INFECTED,0);
    assert(g.mode==CDZ_ALIVE&&g.deaths==1&&g.island==2&&g.player.blood==1000);
    assert(g.player.food==500&&g.player.water==500&&g.player.warmth==500);
    assert(g.player.perks&(1u<<CDZ_PERK_HAMSTER));assert(g.loot_count>=2);roundtrip();
}
int main(void)
{
    for(unsigned mode=0;mode<CDZ_SCENARIO_COUNT;mode++){start((CdzScenario)mode);roundtrip();}
    test_battle_royale();test_breach();test_public_enemy_and_casual();test_radiation_and_wildlife();
    puts("scenarios: nine-mode persistence, timed circular zones, 12 exact waves/overflow, source supplies, radiation/insulation, wildlife, delayed hunt, Casual respawn PASS");return 0;
}
