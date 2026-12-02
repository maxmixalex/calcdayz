#include "cdz/game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x);exit(1);} } while(0)
static CdzGame g,flight_saved;
static uint8_t save_bytes[CDZ_SAVE_MAX];
static size_t save_pos,save_length;
static size_t write_save(void *user,const void *data,size_t n) {
    (void)user;if(n>sizeof(save_bytes)-save_pos)return 0;
    memcpy(save_bytes+save_pos,data,n);save_pos+=n;save_length=save_pos;return n;
}
static size_t read_save(void *user,void *data,size_t n) {
    (void)user;if(n>save_length-save_pos)n=save_length-save_pos;
    memcpy(data,save_bytes+save_pos,n);save_pos+=n;return n;
}
static int seek_save(void *user,uint32_t at) {
    (void)user;if(at>save_length)return -1;save_pos=at;return 0;
}
static CdzItem item(uint16_t id,uint8_t qty) {
    CdzItem i;memset(&i,0,sizeof(i));i.id=id;i.quantity=qty;i.condition=100;return i;
}
static void fixture(void) {
    cdz_init(&g,42,CDZ_REGULAR);
    memset(g.tiles,CDZ_TILE_GRASS,sizeof(g.tiles));
    memset(g.locations,0,sizeof(g.locations));memset(g.buildings,0,sizeof(g.buildings));g.building_count=0;
    memset(g.entities,0,sizeof(g.entities));memset(g.loot,0,sizeof(g.loot));
    memset(g.structures,0,sizeof(g.structures));g.entity_count=g.loot_count=g.structure_count=0;
    g.player.x=64*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2;g.player.y=64*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2;g.encounter_timer=60000;
    for(unsigned i=0;i<CDZ_LOCATION_CAP;i++)g.locations[i].flags=1;
}
static void ticks(unsigned n){CdzInput in={0};while(n--)cdz_step(&g,&in);}
static uint8_t slot(uint16_t id){unsigned i;for(i=0;i<CDZ_INVENTORY_CAP;i++)if(g.player.inventory[i].id==id)return(uint8_t)i;return 255;}
static void give(uint16_t id,uint8_t qty){CHECK(cdz_give(&g,item(id,qty))==CDZ_OK);}
static void equip(uint16_t id){give(id,1);CHECK(cdz_equip(&g,slot(id))==CDZ_OK);}
static void spacious(void) {
    g.player.equipment[CDZ_EQUIP_SHIRT]=item(CDZ_ITEM_GORKA_JACKET,1);
    g.player.equipment[CDZ_EQUIP_PANTS]=item(CDZ_ITEM_GORKA_PANTS,1);
    g.player.equipment[CDZ_EQUIP_PACK]=item(CDZ_ITEM_MOUNTAIN_PACK,1);
    g.player.equipment[CDZ_EQUIP_VEST]=item(CDZ_ITEM_HIGHCAP_VEST,1);
}
static void test_timed_survival(void) {
    CdzInput in={1,0,0,0,CDZ_BTN_FIRE|CDZ_BTN_RUN};uint16_t x;
    fixture();g.player.food=400;give(CDZ_ITEM_BEANS,1);x=g.player.x;
    CHECK(cdz_use(&g,slot(CDZ_ITEM_BEANS))==CDZ_OK);
    CHECK(g.player.action_ticks==40&&g.player.food==400);
    for(unsigned i=0;i<39;i++)cdz_step(&g,&in);
    CHECK(g.player.x==x&&g.player.food==400&&cdz_inventory_count(&g,CDZ_ITEM_BEANS)==1);
    cdz_step(&g,&in);CHECK(g.player.food>=690&&g.player.food<=700);
    CHECK(!cdz_inventory_count(&g,CDZ_ITEM_BEANS)&&!g.player.action_ticks);
    give(CDZ_ITEM_BANDAGE,1);g.player.bleeding=2;g.player.status|=CDZ_STATUS_BLEEDING;
    CHECK(cdz_use(&g,slot(CDZ_ITEM_BANDAGE))==CDZ_OK);ticks(59);CHECK(g.player.bleeding==2);
    ticks(1);CHECK(!g.player.bleeding&&g.bandages_used==1);
    g.player.illness=300;g.player.status|=CDZ_STATUS_SICK;give(CDZ_ITEM_TETRACYCLINE,1);
    CHECK(cdz_use(&g,slot(CDZ_ITEM_TETRACYCLINE))==CDZ_OK);ticks(60);CHECK(!g.player.illness);
    CHECK(cdz_validate(&g));
}
static void test_weapons_and_stacks(void) {
    fixture();spacious();give(CDZ_ITEM_AMMO22,200);give(CDZ_ITEM_AMMO22,100);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_AMMO22)==300);
    equip(CDZ_ITEM_M4);equip(CDZ_ITEM_COLT);
    CHECK(g.player.equipment[CDZ_EQUIP_GUN].id==CDZ_ITEM_M4);
    CHECK(g.player.equipment[CDZ_EQUIP_SIDEARM].id==CDZ_ITEM_COLT);
    CHECK(cdz_active_weapon(&g)->id==CDZ_ITEM_COLT);CHECK(cdz_switch_weapon(&g)==CDZ_OK);
    give(CDZ_ITEM_AMMO556,10);give(CDZ_ITEM_AMMO45,7);
    CHECK(cdz_reload(&g)==CDZ_OK);ticks(50);CHECK(cdz_active_weapon(&g)->loaded==10);
    CHECK(!cdz_inventory_count(&g,CDZ_ITEM_AMMO556));CHECK(g.player.equipment[CDZ_EQUIP_SIDEARM].loaded==0);
    CHECK(cdz_switch_weapon(&g)==CDZ_OK);CHECK(cdz_reload(&g)==CDZ_OK);ticks(40);
    CHECK(cdz_active_weapon(&g)->loaded==7&&g.player.equipment[CDZ_EQUIP_GUN].loaded==10);
    fixture();g.player.equipment[CDZ_EQUIP_GUN]=item(CDZ_ITEM_IZH,1);
    g.player.equipment[CDZ_EQUIP_GUN].loaded=2;g.player.aim=100;
    g.entities[0].type=CDZ_ENTITY_INFECTED;g.entities[0].health=1000;
    g.entities[0].x=g.player.x+192;g.entities[0].y=g.player.y;g.entities[0].target=CDZ_NO_ENTITY;g.entity_count=1;
    {CdzInput fire={0,0,1,0,CDZ_BTN_FIRE};cdz_step(&g,&fire);}
    CHECK(g.player.equipment[CDZ_EQUIP_GUN].loaded==1);
    ticks(4);
    CHECK(g.entities[0].health<=400); /* Five finite-flight pellets from one shell. */
    CHECK(cdz_validate(&g));
}
static void test_crafting_farming(void) {
    fixture();spacious();give(CDZ_ITEM_BURLAP,1);give(CDZ_ITEM_ROPE,1);
    CHECK(cdz_craft(&g,CDZ_RECIPE_BAG)==CDZ_OK);ticks(100);CHECK(cdz_inventory_count(&g,CDZ_ITEM_IMPROVISED_BAG)==1);
    give(CDZ_ITEM_STICKS,3);give(CDZ_ITEM_RAGS,1);
    {const CdzRecipeDef *r=cdz_recipe_def(CDZ_RECIPE_FIREPLACE);
     if(!cdz_inventory_count(&g,r->a))give(r->a,r->a_count);
     if(r->b_count&&!cdz_inventory_count(&g,r->b))give(r->b,r->b_count);}
    CHECK(cdz_craft(&g,CDZ_RECIPE_FIREPLACE)==CDZ_OK);ticks(60);
    CHECK(cdz_use(&g,slot(CDZ_ITEM_CAMPFIRE_KIT))==CDZ_OK);
    give(CDZ_ITEM_MATCHES,1);CHECK(cdz_use(&g,slot(CDZ_ITEM_MATCHES))==CDZ_OK);ticks(60);
    CHECK(g.structures[0].type==CDZ_STRUCT_CAMPFIRE&&g.structures[0].flags);
    give(CDZ_ITEM_RAW_STEAK,1);CHECK(cdz_craft(&g,CDZ_RECIPE_COOK_STEAK)==CDZ_OK);ticks(60);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_COOKED_STEAK)==1);
    give(CDZ_ITEM_TOMATO_SEEDS,1);CHECK(cdz_use(&g,slot(CDZ_ITEM_TOMATO_SEEDS))==CDZ_ERR_MISSING);
    equip(CDZ_ITEM_SHOVEL);CHECK(cdz_use(&g,slot(CDZ_ITEM_TOMATO_SEEDS))==CDZ_OK);
    CHECK(g.structures[1].type==CDZ_STRUCT_FARM);g.structures[1].timer=1;
    ticks(20);g.structures[0].x=400;CHECK(cdz_interact(&g)==CDZ_OK);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_TOMATO)==3);
    CHECK(cdz_validate(&g));
}
static void test_world_actions(void) {
    fixture();spacious();g.player.x+=CDZ_TILE_UNIT;g.tiles[16*128+16]=CDZ_TILE_WELL;g.player.water=10;
    CHECK(cdz_interact(&g)==CDZ_OK&&g.player.water==1000);
    g.tiles[16*128+16]=CDZ_TILE_TREE;equip(CDZ_ITEM_HATCHET);
    CHECK(cdz_interact(&g)==CDZ_OK);CHECK(g.tiles[16*128+16]==CDZ_TILE_FOREST&&g.loot_count==2);
    CHECK(cdz_interact(&g)==CDZ_OK);CHECK(cdz_inventory_count(&g,CDZ_ITEM_WOOD)==1);
    memset(g.loot,0,sizeof(g.loot));g.loot_count=0;g.tiles[16*128+16]=CDZ_TILE_BUNKER;
    CHECK(cdz_interact(&g)==CDZ_OK&&g.bunker);CHECK((g.player.x>>CDZ_TILE_SHIFT)==142);
    g.tiles[6*128+35]=CDZ_TILE_BUNKER;g.player.y=25*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2;CHECK(cdz_interact(&g)==CDZ_OK&&!g.bunker);
    memset(g.entities,0,sizeof(g.entities));g.entity_count=1;g.entities[0].type=CDZ_ENTITY_CAR;
    g.entities[0].health=1500;g.entities[0].x=g.player.x;g.entities[0].y=g.player.y;
    g.entities[0].target=CDZ_NO_ENTITY;give(CDZ_ITEM_GASOLINE,1);
    CHECK(cdz_interact(&g)==CDZ_OK&&g.vehicle==0);CHECK(cdz_interact(&g)==CDZ_OK&&g.vehicle==CDZ_NO_ENTITY);
    g.boat_x=(uint16_t)(g.player.x>>CDZ_TILE_SHIFT);g.boat_y=(uint16_t)(g.player.y>>CDZ_TILE_SHIFT);
    CHECK(cdz_travel(&g)==CDZ_OK&&g.island==1);CHECK(cdz_validate(&g));
}
static void test_death_unlocks_and_modes(void) {
    fixture();g.player.perk_points=1;CHECK(cdz_learn_perk(&g,CDZ_PERK_CAMEL)==CDZ_OK);
    CHECK(cdz_learn_perk(&g,CDZ_PERK_CAMEL)==CDZ_ERR_MISSING);
    CHECK(cdz_learn_perk(&g,(CdzPerk)-1)==CDZ_ERR_ARGUMENT);
    g.shotgun_kills=5;ticks(20);CHECK(g.unlocks&(1u<<CDZ_CHARACTER_BILLY));
    CHECK(cdz_start(&g,3,CDZ_REGULAR,CDZ_SCENARIO_SURVIVAL,CDZ_CHARACTER_BILLY)==CDZ_OK);
    CHECK(g.player.perks&(1u<<CDZ_PERK_SHARPSHOOTER));
    CHECK(cdz_start(&g,3,CDZ_REGULAR,CDZ_SCENARIO_CASUAL,CDZ_CHARACTER_SURVIVOR1)==CDZ_OK);
    memset(g.entities,0,sizeof(g.entities));g.entity_count=0;g.player.blood=1;g.player.food=0;ticks(100);
    CHECK(g.mode==CDZ_ALIVE&&g.deaths==1&&g.player.blood>900);CHECK(cdz_validate(&g));
    CHECK(cdz_start(&g,3,CDZ_REGULAR,CDZ_SCENARIO_BREACH,CDZ_CHARACTER_SURVIVOR1)==CDZ_OK);
    CHECK(cdz_start_wave(&g)==CDZ_OK);ticks(20);CHECK(g.wave>=1&&g.entity_count>=6);CHECK(cdz_validate(&g));
}
static void test_source_consumables(void) {
    CdzInput move={1,0,0,0,0};uint16_t x;
    fixture();spacious();g.player.water=10;g.player.food=400;give(CDZ_ITEM_NUKO,1);
    CHECK(cdz_use(&g,slot(CDZ_ITEM_NUKO))==CDZ_OK);ticks(40);
    CHECK(g.player.water==1000&&g.player.food==400&&g.player.vitamin_ticks>=1180);
    CHECK(g.player.xp>=50);
    give(CDZ_ITEM_ENERGY_DRINK,1);CHECK(cdz_use(&g,slot(CDZ_ITEM_ENERGY_DRINK))==CDZ_OK);ticks(40);
    CHECK(g.player.energy_ticks>=180);x=g.player.x;cdz_step(&g,&move);cdz_step(&g,&move);
    CHECK(g.player.x-x==25);
    fixture();g.player.equipment[CDZ_EQUIP_HEAD]=(CdzItem){CDZ_ITEM_NVG,1,100,100,1};
    g.time_of_day=0;CHECK(cdz_light(&g)==230);ticks(100);CHECK(g.player.equipment[CDZ_EQUIP_HEAD].loaded==99);
    CHECK(cdz_toggle_device(&g)==CDZ_OK);ticks(100);CHECK(g.player.equipment[CDZ_EQUIP_HEAD].loaded==99);
    g.player.equipment[CDZ_EQUIP_HEAD].loaded=0;give(CDZ_ITEM_BATTERY,1);
    CHECK(cdz_use(&g,slot(CDZ_ITEM_BATTERY))==CDZ_OK&&g.player.equipment[CDZ_EQUIP_HEAD].loaded==100);
    give(CDZ_ITEM_BATTERY,1);CHECK(cdz_use(&g,slot(CDZ_ITEM_BATTERY))==CDZ_ERR_MISSING);
    fixture();give(CDZ_ITEM_RADIO,1);g.player.inventory[slot(CDZ_ITEM_RADIO)].loaded=20;
    memset(g.explored,0,sizeof(g.explored));g.tiles[20*128+20]=CDZ_TILE_WRECK;g.tiles[100*128+100]=CDZ_TILE_WRECK;
    CHECK(cdz_use(&g,slot(CDZ_ITEM_RADIO))==CDZ_OK);
    CHECK(g.player.inventory[slot(CDZ_ITEM_RADIO)].loaded==10);
    CHECK(cdz_explored(&g,80,80)&&!cdz_explored(&g,400,400));
    CHECK(cdz_item_def(97)==NULL&&cdz_give(&g,item(97,1))==CDZ_ERR_ARGUMENT);
    CHECK(cdz_validate(&g));
}
static void test_source_crafting(void) {
    fixture();spacious();give(CDZ_ITEM_STICKS,2);give(CDZ_ITEM_ARMY_KNIFE,1);
    CHECK(cdz_craft(&g,CDZ_RECIPE_ARROWS)==CDZ_OK);CHECK(cdz_validate(&g));ticks(99);
    CHECK(!cdz_inventory_count(&g,CDZ_ITEM_ARROWS));ticks(1);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_ARROWS)==1&&cdz_inventory_count(&g,CDZ_ITEM_STICKS)==1);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_ARMY_KNIFE)==1);
    give(CDZ_ITEM_WOOD,1);CHECK(cdz_craft(&g,CDZ_RECIPE_FIREPLACE)==CDZ_OK);ticks(60);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_CAMPFIRE_KIT)==1&&!cdz_inventory_count(&g,CDZ_ITEM_STICKS));
    give(CDZ_ITEM_SALMON,1);CHECK(cdz_use(&g,slot(CDZ_ITEM_ARMY_KNIFE))==CDZ_OK);ticks(59);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_SALMON)==1);ticks(1);
    CHECK(!cdz_inventory_count(&g,CDZ_ITEM_SALMON)&&cdz_inventory_count(&g,CDZ_ITEM_BIG_FILLET)==1);
    CHECK(cdz_inventory_count(&g,CDZ_ITEM_ARMY_KNIFE)==1&&cdz_validate(&g));
    CHECK(cdz_equip(&g,slot(CDZ_ITEM_ARMY_KNIFE))==CDZ_OK);
    CHECK(g.player.equipment[CDZ_EQUIP_MELEE].id==CDZ_ITEM_ARMY_KNIFE&&cdz_validate(&g));
    give(CDZ_ITEM_HERRING,1);CHECK(cdz_use_equipped(&g,CDZ_EQUIP_MELEE)==CDZ_OK);
    CHECK(g.player.action_ticks==60&&cdz_validate(&g));
    save_pos=save_length=0;CHECK(cdz_save(&g,write_save,NULL)==CDZ_OK);
    save_pos=0;CHECK(cdz_load(&g,read_save,seek_save,NULL)==CDZ_OK);ticks(60);
    CHECK(!cdz_inventory_count(&g,CDZ_ITEM_HERRING)&&cdz_inventory_count(&g,CDZ_ITEM_SMALL_FILLET)==1);
    g.entities[0]=(CdzEntity){.x=g.player.x,.y=g.player.y,.timer=600,.type=CDZ_ENTITY_CORPSE,.target=CDZ_NO_ENTITY,.aux=CDZ_ENTITY_DEER};g.entity_count=1;
    CHECK(cdz_interact(&g)==CDZ_OK&&g.player.action_ticks==60);ticks(59);
    CHECK(!(g.entities[0].flags&CDZ_EF_LOOTED));ticks(1);
    CHECK((g.entities[0].flags&CDZ_EF_LOOTED)&&g.loot_count==2&&cdz_validate(&g));
}
static unsigned bullets(void) {
    unsigned n=0;for(unsigned i=0;i<CDZ_PROJECTILE_CAP;i++)if(g.projectiles[i].life)++n;return n;
}
static void test_projectile_continuation(void) {
    CdzInput fire={0,0,1,0,CDZ_BTN_FIRE};uint32_t expected;
    fixture();g.player.equipment[CDZ_EQUIP_GUN]=(CdzItem){CDZ_ITEM_MOSIN,1,100,5,0};
    g.entities[0]=(CdzEntity){.x=(uint16_t)(g.player.x+640),.y=g.player.y,.health=1000,.type=CDZ_ENTITY_INFECTED,.target=CDZ_NO_ENTITY};g.entity_count=1;
    cdz_step(&g,&fire);CHECK(bullets()==1&&g.entities[0].health==1000);
    flight_saved=g;save_pos=save_length=0;CHECK(cdz_save(&g,write_save,NULL)==CDZ_OK);
    CHECK(save_length==cdz_save_size());ticks(18);expected=cdz_state_hash(&g);
    save_pos=0;CHECK(cdz_load(&g,read_save,seek_save,NULL)==CDZ_OK);
    CHECK(!memcmp(g.projectiles,flight_saved.projectiles,sizeof(g.projectiles)));
    ticks(18);CHECK(cdz_state_hash(&g)==expected&&!bullets());
    /* A wall crossed during a tick stops the flight before a covered actor. */
    fixture();g.player.equipment[CDZ_EQUIP_GUN]=(CdzItem){CDZ_ITEM_MOSIN,1,100,5,0};
    g.buildings[0]=(CdzBuilding){66,62,4,6,CDZ_BUILDING_CIVILIAN,0};g.building_count=1;
    g.locations[2*16+2]=(CdzLocation){CDZ_LOCATION_VILLAGE,0,1,1};
    g.entities[0]=(CdzEntity){.x=(uint16_t)(g.player.x+400),.y=g.player.y,.health=1000,.type=CDZ_ENTITY_INFECTED,.target=CDZ_NO_ENTITY};g.entity_count=1;
    cdz_step(&g,&fire);ticks(8);CHECK(g.entities[0].health==1000&&!bullets());
    /* Moving off the fired trajectory avoids a bullet already in flight. */
    fixture();g.player.equipment[CDZ_EQUIP_GUN]=(CdzItem){CDZ_ITEM_MOSIN,1,100,5,0};
    g.entities[0]=(CdzEntity){.x=(uint16_t)(g.player.x+640),.y=g.player.y,.health=1000,.type=CDZ_ENTITY_INFECTED,.target=CDZ_NO_ENTITY};g.entity_count=1;
    cdz_step(&g,&fire);g.entities[0].y+=800;ticks(10);CHECK(g.entities[0].health==1000&&!bullets());
    /* Negative velocities must remain signed on both 24- and 32-bit hosts. */
    fixture();g.player.equipment[CDZ_EQUIP_GUN]=(CdzItem){CDZ_ITEM_MOSIN,1,100,5,0};
    fire.aim_x=-1;fire.aim_y=-1;uint16_t x=g.player.x,y=g.player.y;cdz_step(&g,&fire);
    CHECK(bullets()==1&&g.projectiles[0].x<x&&g.projectiles[0].y<y);
    CHECK(g.projectiles[0].remaining<720&&cdz_validate(&g));ticks(10);CHECK(!bullets());
}
static void test_source_headshots(void) {
    static const uint16_t checks[][3]={{CDZ_ITEM_MOSIN,2,3},{CDZ_ITEM_MOSIN,5,6},
        {CDZ_ITEM_SKS,2,2},{CDZ_ITEM_SKS,5,4},{CDZ_ITEM_SVD,3,3},{CDZ_ITEM_SVD,5,6},
        {CDZ_ITEM_VSS,1,2},{CDZ_ITEM_VSS,3,5},{CDZ_ITEM_SV98,1,1},{CDZ_ITEM_SV98,3,5},
        {CDZ_ITEM_SV98,5,7},{CDZ_ITEM_M4,1,1},{CDZ_ITEM_M4,4,2},{CDZ_ITEM_BIZON,1,1},
        {CDZ_ITEM_AUG,0,1},{CDZ_ITEM_MADSEN,0,1}};
    CdzInput fire={0,0,1,0,CDZ_BTN_FIRE};unsigned near_damage=0,mid_damage=0;
    for(unsigned id=151;id<=187;id++) {
        const CdzItemDef *d=cdz_item_def((uint16_t)id);fixture();
        g.player.active_weapon=d->equip;g.player.equipment[d->equip]=(CdzItem){(uint16_t)id,1,100,1,0};
        cdz_step(&g,&fire);CHECK(bullets()==(d->ammo==CDZ_ITEM_AMMO12?5u:1u));
        CHECK(((g.projectiles[0].flags&CDZ_PF_AIMED)!=0)==(d->ammo!=CDZ_ITEM_AMMO12));
    }
    for(unsigned i=0;i<sizeof(checks)/sizeof(checks[0]);i++) {
        fixture();g.player.equipment[CDZ_EQUIP_GUN]=(CdzItem){checks[i][0],1,100,1,(uint8_t)checks[i][1]};
        cdz_step(&g,&fire);CHECK(bullets()==1);
        CHECK((g.projectiles[0].flags&CDZ_PF_AIMED)&&((g.projectiles[0].flags&CDZ_PF_BONUS_MASK)>>4)==checks[i][2]);
    }
    fixture();g.player.equipment[CDZ_EQUIP_GUN]=(CdzItem){CDZ_ITEM_M4,1,100,1,0};
    g.player.spread_q4=80;cdz_step(&g,&fire);CHECK(!(g.projectiles[0].flags&CDZ_PF_AIMED));
    /* Seed105 gives a source half-percent roll of25/200. It qualifies at
       near20% and with+10 Sharpshooter, but not mid10% or far5%. */
    for(unsigned i=0;i<4;i++) {
        fixture();g.entities[0]=(CdzEntity){.x=(uint16_t)(g.player.x+640),.y=g.player.y,.health=1000,
            .timer=500,.type=CDZ_ENTITY_INFECTED,.flags=CDZ_EF_ALERT,.cooldown=100,.target=CDZ_NO_ENTITY};g.entity_count=1;
        g.projectiles[0]=(CdzProjectile){(uint16_t)(g.entities[0].x-20),g.player.y,20,0,200,CDZ_ITEM_FNX,10,
            (uint16_t)(i==0?700:i==2?100:400),CDZ_NO_ENTITY,CDZ_PF_AIMED};
        if(i==3)g.player.perks=1UL<<CDZ_PERK_SHARPSHOOTER;
        g.rng=105;ticks(1);unsigned damage=1000u-(unsigned)g.entities[0].health;
        if(i==0){near_damage=damage;CHECK(damage>=450&&damage<=750);}
        if(i==1){mid_damage=damage;CHECK(damage>=150&&damage<=250&&near_damage==damage*3u);}
        if(i==2)CHECK(damage==mid_damage);
        if(i==3)CHECK(damage==near_damage);
    }
}
int main(void) {
    test_timed_survival();test_weapons_and_stacks();test_crafting_farming();test_world_actions();test_death_unlocks_and_modes();test_source_consumables();test_source_crafting();test_projectile_continuation();test_source_headshots();
    printf("core: source survival/devices, 300-round stacks, 8 equipment slots, five pellets, finite flight/cover/dodge, flying-save continuation, timed crafting/knives, farming, interactions, unlocks and modes PASS\n");return 0;
}
