#include "internal.h"

uint8_t cdz_light(const CdzGame *g) {
    unsigned light=220;
    unsigned t;
    if(!g)return 0;
    t=g->time_of_day;
    if(t<CDZ_DAY_TICKS/4||t>CDZ_DAY_TICKS*3/4)light=45;
    if(g->weather==CDZ_WEATHER_RAIN||g->weather==CDZ_WEATHER_SNOW)light=light*3/4;
    if(CDZ_HAS_PERK(g,CDZ_PERK_NIGHTCRAWLER))light+=35;
    if(g->bunker)light=30;
    if(g->player.equipment[CDZ_EQUIP_HEAD].loaded&&(g->player.equipment[CDZ_EQUIP_HEAD].attachment&1)) {
        if(g->player.equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_NVG)light=230;
        if(g->player.equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_HEADLAMP&&light<130)light=130;
    }
    if(cdz_near_fire(g)&&light<150)light=150;
    return(uint8_t)(light>255?255:light);
}
static void encounter(CdzGame *g) {
    unsigned i;
    int x,y;
    uint8_t type;
    if(g->entity_count>=CDZ_ENTITY_CAP-1)return;
    x=(g->player.x>>CDZ_TILE_SHIFT)+(cdz_random(g,2)?12:-12);
    y=(g->player.y>>CDZ_TILE_SHIFT)+(int)cdz_random(g,17)-8;
    if(x<48||x>460||y<56||y>448||!cdz_walkable(g,x,y))return;
    type=cdz_random(g,3)?CDZ_ENTITY_INFECTED:CDZ_ENTITY_WOLF;
    if(g->scenario==CDZ_SCENARIO_WILDLIFE)type=cdz_wildlife(g);
    if(g->scenario==CDZ_SCENARIO_PUBLIC_ENEMY&&g->ticks>=6000)type=CDZ_ENTITY_BANDIT;
    for(i=0;i<(g->scenario==CDZ_SCENARIO_INVASION?6u:3u);i++) {
        uint8_t idx=cdz_spawn(g,type,CDZ_CENTER(x),CDZ_CENTER(y+(int)i%2));
        if(idx!=CDZ_NO_ENTITY){g->entities[idx].flags|=CDZ_EF_ALERT;
    g->entities[idx].timer=400;
    }
    }
    if(cdz_random(g,4)==0)cdz_loot_spawn(g,cdz_make_item(cdz_pick_loot(g,1),1,100),CDZ_CENTER(x),CDZ_CENTER(y),0);
}
void cdz_environment(CdzGame *g) {
    CdzPlayer *p=&g->player;unsigned i,insulation=0;
    int heat,shelter=0;uint8_t t=cdz_tile(g,p->x>>CDZ_TILE_SHIFT,p->y>>CDZ_TILE_SHIFT);
    unsigned half=(g->ticks/100u)&1u;
    if(p->energy_ticks)p->energy_ticks=p->energy_ticks>20?(uint16_t)(p->energy_ticks-20):0;
    if(p->vitamin_ticks)p->vitamin_ticks=p->vitamin_ticks>20?(uint16_t)(p->vitamin_ticks-20):0;
    if(p->pain)p->pain=p->pain>20?(uint16_t)(p->pain-20):0;
    else p->status&=(uint16_t)~CDZ_STATUS_FRACTURE;
    if(t==CDZ_TILE_FLOOR||t==CDZ_TILE_MILITARY||t==CDZ_TILE_HOSPITAL||t==CDZ_TILE_FARM||g->vehicle!=CDZ_NO_ENTITY||g->bunker)shelter=1;
    for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(g->structures[i].type==CDZ_STRUCT_TENT&&
        cdz_distance(p->x,p->y,CDZ_CENTER(g->structures[i].x),CDZ_CENTER(g->structures[i].y))<CDZ_SOURCE_PX(70))shelter=1;
    if(shelter)p->status|=CDZ_STATUS_SHELTERED;
    else p->status&=(uint16_t)~CDZ_STATUS_SHELTERED;
    for(i=0;i<5;i++) {
        const CdzItemDef *d=cdz_item_def(p->equipment[i].id);
        if(d)insulation+=(unsigned)d->warmth*p->equipment[i].condition/100;
    }
    heat=(int)insulation-6-g->difficulty;
    if(CDZ_HAS_PERK(g,CDZ_PERK_SNOWBORN))heat+=2;
    if(g->time_of_day<CDZ_DAY_TICKS/4||g->time_of_day>CDZ_DAY_TICKS*3/4)heat-=1+g->difficulty;
    if((g->weather==CDZ_WEATHER_RAIN||g->weather==CDZ_WEATHER_SNOW)&&!shelter) {
        heat-=1+g->difficulty;p->status|=CDZ_STATUS_WET;
    } else if(g->weather==CDZ_WEATHER_CLEAR)p->status&=(uint16_t)~CDZ_STATUS_WET;
    if(shelter)heat+=CDZ_HAS_PERK(g,CDZ_PERK_SWEET_HOME)?6:4;
    if(g->bunker)++heat;
    if(cdz_near_fire(g))heat+=15;
    /* The source applies survival changes every five seconds. Half permille
       values alternate deterministically, retaining the exact long-term rate. */
    if(g->ticks%100u==0) {
        unsigned loss=g->difficulty==CDZ_NOVICE?7u+half:g->difficulty==CDZ_REGULAR?11u:14u;
        unsigned food_loss=loss-(CDZ_HAS_PERK(g,CDZ_PERK_HAMSTER)?3u:0u);
        unsigned water_loss=loss-(CDZ_HAS_PERK(g,CDZ_PERK_CAMEL)?3u:0u);
        int warmth=(int)p->warmth+heat*5;
        p->warmth=(uint16_t)(warmth<0?0:warmth>1000?1000:warmth);
        if(p->illness){food_loss+=10;water_loss+=10;}
        if(g->scenario!=CDZ_SCENARIO_BREACH) {
            p->food=(uint16_t)(p->food>food_loss?p->food-food_loss:0);
            p->water=(uint16_t)(p->water>water_loss?p->water-water_loss:0);
        }
        if(!p->food)cdz_player_damage(g,10,CDZ_DEATH_HUNGER,0);
        if(!p->water)cdz_player_damage(g,10,CDZ_DEATH_THIRST,0);
        if(!p->warmth)cdz_player_damage(g,(uint16_t)(2+half),CDZ_DEATH_COLD,0);
    }
    if(!p->warmth&&!p->illness){p->illness=600;p->status|=CDZ_STATUS_SICK;}
    p->status&=(uint16_t)~CDZ_STATUS_REGENERATING;
    if(p->bleeding)cdz_player_damage(g,(uint16_t)(CDZ_HAS_PERK(g,CDZ_PERK_RED_PLUS)?2u+((g->ticks/20u)&1u):5u),CDZ_DEATH_BLEEDING,0);
    if(p->illness&&p->food>750&&p->water>750&&p->warmth>750) {
        if(p->illness>10)p->illness-=10;
        else{p->illness=0;p->status&=(uint16_t)~CDZ_STATUS_SICK;}
    }
    if(!p->bleeding&&!p->illness&&p->food>500&&p->water>500&&p->warmth>500&&p->blood<1000&&g->mode==CDZ_ALIVE) {
        p->status|=CDZ_STATUS_REGENERATING;
        if(g->ticks%100u==0) {
            unsigned base=g->difficulty==CDZ_NOVICE?20u:g->difficulty==CDZ_REGULAR?17u+half:15u;
            unsigned regen=base;
            if(CDZ_HAS_PERK(g,CDZ_PERK_SURVIVALIST)&&p->blood<500)regen+=base;
            if(p->vitamin_ticks)regen+=base;
            p->blood=(uint16_t)(p->blood+regen>1000?1000:p->blood+regen);
        }
    }
    if(g->weather_timer)--g->weather_timer;
    else {g->weather=(uint8_t)cdz_random(g,g->island>1?4:3);
    g->weather_timer=(uint16_t)(180+cdz_random(g,240));
    }
    if(g->ticks%100==0&&p->equipment[CDZ_EQUIP_HEAD].loaded&&(p->equipment[CDZ_EQUIP_HEAD].attachment&1))--p->equipment[CDZ_EQUIP_HEAD].loaded;
    if(g->vehicle!=CDZ_NO_ENTITY&&g->ticks%100==0) {
        CdzEntity *v=&g->entities[g->vehicle];
    if(v->aux)--v->aux;
    else g->vehicle=CDZ_NO_ENTITY;
        if(g->island>=3){if(v->type==CDZ_ENTITY_CAR)g->run_flags|=2;
    else g->run_flags|=4;
    }
    }
    if(g->scenario!=CDZ_SCENARIO_BREACH) {
        if(g->encounter_timer)--g->encounter_timer;
        else{encounter(g);g->encounter_timer=(uint16_t)(60+cdz_random(g,180));}
    }
    cdz_scenario_second(g);
    for(i=0;i<CDZ_ENTITY_CAP;i++)if(g->entities[i].type==CDZ_ENTITY_CORPSE) {
        if(g->entities[i].timer)--g->entities[i].timer;
        else {memset(&g->entities[i],0,sizeof(CdzEntity));
    --g->entity_count;
    }
    }
    for(i=0;i<CDZ_LOOT_CAP;i++)if(g->loot[i].item.id&&!(g->loot[i].flags&2)) {
        if(g->loot[i].age<1800)++g->loot[i].age;
        else if(cdz_distance(p->x,p->y,g->loot[i].x,g->loot[i].y)>4096){memset(&g->loot[i],0,sizeof(CdzLoot));
    --g->loot_count;
    }
    }
    cdz_add_xp(g,1);
    cdz_check_unlocks(g);
}
void cdz_structure_tick(CdzGame *g) {
    unsigned i,j;
    for(i=0;i<CDZ_STRUCTURE_CAP;i++) {
        CdzStructure *s=&g->structures[i];
    if(!s->type)continue;
        if(s->type==CDZ_STRUCT_CAMPFIRE&&s->flags) {if(s->timer)--s->timer;
    else s->flags=0;
    }
        if(s->type==CDZ_STRUCT_FLARE) {if(s->timer)--s->timer;
    else{memset(s,0,sizeof(*s));
    --g->structure_count;
    continue;
    }}
        if(s->type==CDZ_STRUCT_FARM) {
            if(s->timer)--s->timer;
            else if(!CDZ_HAS_PERK(g,CDZ_PERK_AGRONOMIST)){if(s->flags<255)++s->flags;
    else{memset(s,0,sizeof(*s));
    --g->structure_count;
    continue;
    }}
        }
        if(s->type==CDZ_STRUCT_LANDMINE&&s->timer){--s->timer;
    continue;
    }
        if((s->type==CDZ_STRUCT_BEAR_TRAP||s->type==CDZ_STRUCT_LANDMINE||s->type==CDZ_STRUCT_WIRE||s->type==CDZ_STRUCT_FENCE)&&s->health) {
            for(j=0;j<CDZ_ENTITY_CAP;j++) {
                CdzEntity *e=&g->entities[j];
                if(!e->type||e->type==CDZ_ENTITY_CORPSE||e->type>=CDZ_ENTITY_CAR)continue;
                if(cdz_distance(e->x,e->y,CDZ_CENTER(s->x),CDZ_CENTER(s->y))<CDZ_SOURCE_PX(24)) {
                    if(s->type==CDZ_STRUCT_LANDMINE){unsigned k;
    for(k=0;k<CDZ_ENTITY_CAP;k++)if(g->entities[k].type&&cdz_distance(e->x,e->y,g->entities[k].x,g->entities[k].y)<700)cdz_entity_damage(g,(uint8_t)k,1500,1);
    s->health=0;
    }
                    else if(s->type==CDZ_STRUCT_BEAR_TRAP){cdz_entity_damage(g,(uint8_t)j,600,1);
    e->cooldown=100;
    s->health=0;
    }
                    else {cdz_entity_damage(g,(uint8_t)j,s->type==CDZ_STRUCT_WIRE?50:0,1);
    e->cooldown=30;
    s->health=(uint8_t)(s->health>5?s->health-5:0);
    }
                }
            }
        }
    }
}
