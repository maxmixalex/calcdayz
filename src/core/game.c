#include "internal.h"

const char *cdz_scenario_name(CdzScenario s) {
    static const char *const names[]={"Survival","Casual","Radiation","Battle Royale","Public enemy","Shootout","Invasion","Wildlife","Breach"};
    return (unsigned)s<CDZ_SCENARIO_COUNT?names[s]:"Unknown";
}
const char *cdz_character_name(CdzCharacter c) {
    static const char *const names[]={"Survivor 1","Survivor 2","Survivor 3","Billy Red","Emilio Doc","Dave Boxer","Lee Maniac","John Biker","Sergey Slav","Ganzo Dragon","Tom Survivor","Garry Veteran","Kate Tourist","Jasmine Lumber","Aika Stringer"};
    return (unsigned)c<CDZ_CHARACTER_COUNT?names[c]:"Unknown";
}
static void initial_player(CdzGame *g,CdzCharacter character) {
    CdzPlayer *p=&g->player;
    p->blood=1000;p->food=p->water=p->warmth=750;
    p->level=1;
    p->active_weapon=CDZ_EQUIP_GUN;
    p->character=(uint8_t)character;
    p->facing=2;
    p->equipment[CDZ_EQUIP_SHIRT]=cdz_make_item(CDZ_ITEM_TSHIRT,1,100);
    p->equipment[CDZ_EQUIP_PANTS]=cdz_make_item(CDZ_ITEM_JEANS,1,100);
    switch(character) {
    case CDZ_CHARACTER_BILLY:p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_BANDANA,1,100);
    p->perks=1UL<<CDZ_PERK_SHARPSHOOTER;
    break;
    case CDZ_CHARACTER_EMILIO:p->equipment[CDZ_EQUIP_PANTS]=cdz_make_item(CDZ_ITEM_PARAMEDIC_PANTS,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_BANDAGE,1,100));
    p->perks=1UL<<CDZ_PERK_RED_PLUS;
    break;
    case CDZ_CHARACTER_DAVE:cdz_give(g,cdz_make_item(CDZ_ITEM_RAGS,1,100));
    p->perks=1UL<<CDZ_PERK_BLOCKER;
    break;
    case CDZ_CHARACTER_LEE:p->equipment[CDZ_EQUIP_SHIRT]=cdz_make_item(CDZ_ITEM_DRESS,1,100);
    p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_GASMASK,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_BUTCHER_KNIFE,1,100));
    p->perks=1UL<<CDZ_PERK_SWEET_HOME;
    break;
    case CDZ_CHARACTER_JOHN:p->equipment[CDZ_EQUIP_SHIRT]=cdz_make_item(CDZ_ITEM_JACKET,1,100);
    p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_MOTO_HELMET,1,100);
    p->equipment[CDZ_EQUIP_MELEE]=cdz_make_item(CDZ_ITEM_PIPEWRENCH,1,100);
    p->perks=1UL<<CDZ_PERK_SPRINTER;
    break;
    case CDZ_CHARACTER_SERGEY:p->equipment[CDZ_EQUIP_SHIRT]=cdz_make_item(CDZ_ITEM_TRACK_JACKET,1,100);
    p->equipment[CDZ_EQUIP_PANTS]=cdz_make_item(CDZ_ITEM_TRACK_PANTS,1,100);
    p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_BALACLAVA,1,100);
    p->equipment[CDZ_EQUIP_MELEE]=cdz_make_item(CDZ_ITEM_BAT,1,100);
    p->perks=1UL<<CDZ_PERK_PUNCHER;
    break;
    case CDZ_CHARACTER_GANZO:p->equipment[CDZ_EQUIP_PANTS]=cdz_make_item(CDZ_ITEM_HUNTER_PANTS,1,100);
    p->equipment[CDZ_EQUIP_GUN]=cdz_make_item(CDZ_ITEM_BOW,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_COMPOSITE_ARROW,5,100));
    p->perks=(1UL<<CDZ_PERK_SPRINTER)|(1UL<<CDZ_PERK_SNOWBORN);
    break;
    case CDZ_CHARACTER_TOM:p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_COWBOY_HAT,1,100);
    p->equipment[CDZ_EQUIP_PACK]=cdz_make_item(CDZ_ITEM_IMPROVISED_BAG,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_HUNTER_KNIFE,1,100));
    p->perks=(1UL<<CDZ_PERK_HUNTER)|(1UL<<CDZ_PERK_SURVIVALIST);
    break;
    case CDZ_CHARACTER_GARRY:p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_CAP,1,100);
    p->equipment[CDZ_EQUIP_VEST]=cdz_make_item(CDZ_ITEM_BULLETPROOF_VEST,1,100);
    p->equipment[CDZ_EQUIP_SIDEARM]=cdz_make_item(CDZ_ITEM_COLT,1,100);
    p->active_weapon=CDZ_EQUIP_SIDEARM;
    cdz_give(g,cdz_make_item(CDZ_ITEM_AMMO45,12,100));
    p->perks=(1UL<<CDZ_PERK_SHARPSHOOTER)|(1UL<<CDZ_PERK_SCOUT);
    break;
    case CDZ_CHARACTER_KATE:p->equipment[CDZ_EQUIP_SHIRT]=cdz_make_item(CDZ_ITEM_RAINCOAT,1,100);
    p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_HEADLAMP,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_TENT,1,100));
    p->perks=(1UL<<CDZ_PERK_HUNTER)|(1UL<<CDZ_PERK_NIGHTCRAWLER);
    break;
    case CDZ_CHARACTER_JASMINE:p->equipment[CDZ_EQUIP_PANTS]=cdz_make_item(CDZ_ITEM_HUNTER_PANTS,1,100);
    p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_BERET,1,100);
    p->equipment[CDZ_EQUIP_MELEE]=cdz_make_item(CDZ_ITEM_HATCHET,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_DUCT_TAPE,1,100));
    p->perks=(1UL<<CDZ_PERK_HAMSTER)|(1UL<<CDZ_PERK_CAMEL)|(1UL<<CDZ_PERK_SNOWBORN);
    break;
    case CDZ_CHARACTER_AIKA:p->equipment[CDZ_EQUIP_HEAD]=cdz_make_item(CDZ_ITEM_CAP,1,100);
    p->equipment[CDZ_EQUIP_VEST]=cdz_make_item(CDZ_ITEM_PRESS_VEST,1,100);
    cdz_give(g,cdz_make_item(CDZ_ITEM_CANTEEN,1,100));
    cdz_give(g,cdz_make_item(CDZ_ITEM_RADIO,1,100));
    p->perks=(1UL<<CDZ_PERK_SPRINTER)|(1UL<<CDZ_PERK_SCOUT);
    break;
    default:break;
    }
}
void cdz_init(CdzGame *g,uint32_t seed,CdzDifficulty difficulty) {
    if(!g)return;
    memset(g,0,sizeof(*g));
    g->unlocks=7;
    if((unsigned)difficulty>CDZ_VETERAN)difficulty=CDZ_REGULAR;
    (void)cdz_start(g,seed,difficulty,CDZ_SCENARIO_SURVIVAL,CDZ_CHARACTER_SURVIVOR1);
}
CdzResult cdz_start(CdzGame *g,uint32_t seed,CdzDifficulty difficulty,CdzScenario scenario,CdzCharacter character) {
    uint32_t best,kills,deaths,unlocks;
    uint16_t pistol,shotgun,automatic,rifle;
    if(!g||(unsigned)difficulty>CDZ_VETERAN||(unsigned)scenario>=CDZ_SCENARIO_COUNT||(unsigned)character>=CDZ_CHARACTER_COUNT)return CDZ_ERR_ARGUMENT;
    if(character>=3&&!(g->unlocks&(1UL<<character)))return CDZ_ERR_MISSING;
    pistol=g->total_pistol_kills;shotgun=g->total_shotgun_kills;automatic=g->total_auto_kills;rifle=g->total_rifle_headshots;
    best=g->best_ticks;
    kills=g->total_kills;
    deaths=g->deaths;
    unlocks=g->unlocks|7u;
    memset(g,0,sizeof(*g));
    g->best_ticks=best;
    g->total_kills=kills;
    g->deaths=deaths;
    g->unlocks=unlocks;
    g->total_pistol_kills=pistol;g->total_shotgun_kills=shotgun;g->total_auto_kills=automatic;g->total_rifle_headshots=rifle;
    g->seed=seed;
    g->rng=seed?seed:0x9e3779b9u;
    g->difficulty=(uint8_t)difficulty;
    g->scenario=(uint8_t)scenario;
    g->day=1;
    g->time_of_day=CDZ_DAY_TICKS/4;
    g->weather_timer=300;
    g->encounter_timer=180;
    initial_player(g,character);
    cdz_world_generate(g);
    return CDZ_OK;
}
void cdz_restart(CdzGame *g,uint32_t seed,CdzDifficulty difficulty) {
    if(g)(void)cdz_start(g,seed,difficulty,(CdzScenario)g->scenario,(CdzCharacter)g->player.character);
}
void cdz_check_unlocks(CdzGame *g) {
    CdzPlayer *p=&g->player;
    if(g->scenario!=CDZ_SCENARIO_SURVIVAL)return;
    if(g->shotgun_kills>=5)g->unlocks|=1UL<<CDZ_CHARACTER_BILLY;
    if(g->bandages_used>=6)g->unlocks|=1UL<<CDZ_CHARACTER_EMILIO;
    if(g->fist_kills>=10)g->unlocks|=1UL<<CDZ_CHARACTER_DAVE;
    if(g->difficulty>=CDZ_REGULAR) {
        if(g->total_pistol_kills>=200)g->unlocks|=1UL<<18;
        if(g->total_shotgun_kills>=150)g->unlocks|=1UL<<19;
        if(g->total_auto_kills>=200)g->unlocks|=1UL<<20;
        if(g->run_flags&8)g->unlocks|=1UL<<CDZ_CHARACTER_LEE;
        if(p->bandit_kills>=3)g->unlocks|=1UL<<CDZ_CHARACTER_SERGEY;
        if(p->equipment[CDZ_EQUIP_SHIRT].id==CDZ_ITEM_JACKET&&
           (p->equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_MOTO_HELMET||p->equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_MOTO_HELMET2)&&cdz_has_tool(g,CDZ_ITEM_PIPEWRENCH))g->unlocks|=1UL<<CDZ_CHARACTER_JOHN;
    }
    if(g->difficulty==CDZ_VETERAN) {
        if(p->bandit_kills>=4)g->unlocks|=1UL<<CDZ_CHARACTER_GANZO;
        if(g->day>=8)g->unlocks|=1UL<<CDZ_CHARACTER_TOM;
        if(p->equipment[CDZ_EQUIP_SHIRT].id==CDZ_ITEM_GORKA_JACKET&&p->equipment[CDZ_EQUIP_PANTS].id==CDZ_ITEM_GORKA_PANTS&&p->equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_GORKA_HELMET)g->unlocks|=1UL<<CDZ_CHARACTER_GARRY;
        if(p->karma<=-100)g->run_flags|=1;
        if((g->run_flags&1)&&p->karma>=100)g->unlocks|=1UL<<CDZ_CHARACTER_JASMINE;
        if((g->run_flags&6)==6&&g->island>=3)g->unlocks|=1UL<<CDZ_CHARACTER_KATE;
        if(g->quests_done>=3)g->unlocks|=1UL<<CDZ_CHARACTER_AIKA;
        if(g->crashes_seen>=6)g->unlocks|=1UL<<16;
        if(g->total_rifle_headshots>=200)g->unlocks|=1UL<<17;
    }
}
void cdz_step(CdzGame *g,const CdzInput *input) {
    CdzInput in;
    CdzPlayer *p;
    int speed,dx,dy;
    uint16_t pressed;
    unsigned i;
    if(!g||g->mode==CDZ_DEAD)return;
    memset(&in,0,sizeof(in));
    if(input)in=*input;
    if(in.move_x>1)in.move_x=1;
    if(in.move_x<-1)in.move_x=-1;
    if(in.move_y>1)in.move_y=1;
    if(in.move_y<-1)in.move_y=-1;
    if(in.aim_x>1)in.aim_x=1;
    if(in.aim_x<-1)in.aim_x=-1;
    if(in.aim_y>1)in.aim_y=1;
    if(in.aim_y<-1)in.aim_y=-1;
    p=&g->player;
    if(p->action_ticks) {
        if(!--p->action_ticks)cdz_finish_use(g);
        in.move_x=in.move_y=0;in.buttons=0;
    }
    pressed=in.buttons&~g->last_buttons;
    g->last_buttons=in.buttons;
    ++g->ticks;
    cdz_scenario_tick(g);
    if(++g->time_of_day>=CDZ_DAY_TICKS){g->time_of_day=0;
    ++g->day;
    cdz_check_unlocks(g);
    }
    if(in.move_x||in.move_y) {
        speed=10;
    if(CDZ_HAS_PERK(g,CDZ_PERK_SPRINTER))speed=11;
        if(p->energy_ticks)speed=(CDZ_HAS_PERK(g,CDZ_PERK_SPRINTER)?13:12)+(int)(g->ticks&1u);
        if(in.buttons&CDZ_BTN_SNEAK)speed=6;
        if(p->pain)speed=speed*2/3;
        if(g->vehicle!=CDZ_NO_ENTITY)speed=64;
        dx=in.move_x*speed;
    dy=in.move_y*speed;
    if(dx&&dy){dx=dx*181/256;
    dy=dy*181/256;
    }
        cdz_move(g,&p->x,&p->y,dx,dy);
    p->distance+=(uint32_t)speed;
        p->facing=in.move_y<0?(in.move_x<0?7:in.move_x>0?1:0):in.move_y>0?(in.move_x<0?5:in.move_x>0?3:4):(in.move_x<0?6:2);
        if(g->vehicle!=CDZ_NO_ENTITY){CdzEntity *v=&g->entities[g->vehicle];
    v->x=p->x;
    v->y=p->y;
            for(i=0;i<CDZ_ENTITY_CAP;i++)if(i!=g->vehicle&&g->entities[i].type&&g->entities[i].type<CDZ_ENTITY_CAR&&g->entities[i].type!=CDZ_ENTITY_CORPSE&&cdz_distance(p->x,p->y,g->entities[i].x,g->entities[i].y)<256)cdz_entity_damage(g,(uint8_t)i,500,1);
    }
    }
    if(in.aim_x||in.aim_y)p->facing=in.aim_y<0?(in.aim_x<0?7:in.aim_x>0?1:0):in.aim_y>0?(in.aim_x<0?5:in.aim_x>0?3:4):(in.aim_x<0?6:2);
    if(g->scenario==CDZ_SCENARIO_BREACH&&(pressed&CDZ_BTN_MELEE))(void)cdz_start_wave(g);
    if(pressed&CDZ_BTN_INTERACT)(void)cdz_interact(g);
    if(pressed&CDZ_BTN_RELOAD)(void)cdz_reload(g);
    cdz_combat(g,&in);
    cdz_ai_tick(g);
    cdz_projectile_tick(g);
    if(g->mode==CDZ_DEAD)return;
    if(g->ticks%CDZ_TICK_HZ==0){cdz_environment(g);
    cdz_structure_tick(g);
    }
    if(g->ticks%5==0){cdz_stream_location(g);cdz_reveal(g);}
}
