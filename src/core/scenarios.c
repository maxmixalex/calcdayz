#include "internal.h"

/* Original 1.4.1 event groups: project[6][0][1][258], children 6 (Public
 * enemy), 7 (Battle Royale), 8 (Breach). Positions are source pixels times 2;
 * zone radii below therefore equal the source circle diameters numerically. */
static const uint16_t zone_radius[4]={12000,6000,3000,1500};
static const uint16_t zone_wait[4]={2000,1400,800,400};
static const uint16_t zone_shrink[4]={1800,1200,600,300};
static const int8_t direction[16][2]={
    {127,0},{117,49},{90,90},{49,117},{0,127},{-49,117},{-90,90},{-117,49},
    {-127,0},{-117,-49},{-90,-90},{-49,-117},{0,-127},{49,-117},{90,-90},{117,-49}
};
static const uint16_t breach_gate[4][2]={{4528,1860},{2478,3742},{4530,5516},{6306,3742}};
static const uint8_t wave_count[6]={8,32,40,40,60,32};

/* Source marker frames 3,3,3,3,4,6 spawn wolf, deer and rabbit. */
uint8_t cdz_wildlife(CdzGame*g)
{
    unsigned choice=cdz_random(g,6);
    return choice<4?CDZ_ENTITY_WOLF:choice==4?CDZ_ENTITY_DEER:CDZ_ENTITY_RABBIT;
}
static uint16_t integer_sqrt(uint32_t n)
{
    uint32_t result=0,bit=1uL<<30;
    while(bit>n)bit>>=2;
    while(bit){if(n>=result+bit){n-=result+bit;result=(result>>1)+bit;}else result>>=1;bit>>=2;}
    return(uint16_t)result;
}
/* Radiation zones are reconstructed from the seed, island and location. This
 * keeps their positions stable through streaming/save without a heap pool.
 * Category odds correspond to the Original's five location groups; offsets,
 * radii and intensity retain its 300/400--600 source-pixel ranges. */
static int radiation_zone(const CdzGame*g,unsigned index,uint16_t*x,uint16_t*y,uint16_t*radius,uint16_t*intensity)
{
    static const uint8_t odds[CDZ_LOCATION_COUNT]={0,0,10,10,5,3,5,5,5,5,3,5,8,0,8,5,8,0,10};
    unsigned chance=odds[g->locations[index].type];
    uint32_t h=g->seed^((uint32_t)index*2654435761u)^((uint32_t)g->island<<24);
    h^=h>>16;h*=2246822519u;h^=h>>13;
    if(!chance||h%chance)return 0;
    *x=(uint16_t)((index%16)*2048+1024+(int)((h>>4)%1200)-600);
    *y=(uint16_t)((index/16)*2048+1024+(int)((h>>16)%1200)-600);
    *radius=(uint16_t)(800+(h>>8)%400);
    unsigned spread=chance==10?256:chance==3?512:384;
    *intensity=(uint16_t)(256u*(g->island+2u)+(h>>12)%spread);
    return 1;
}
static void radiation_second(CdzGame*g)
{
    uint32_t nearest=0xffffffffu;uint16_t radius=0,intensity=0;
    int px=g->player.x/2048,py=g->player.y/2048;
    if(!g->bunker)for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
        int cx=px+dx,cy=py+dy;uint16_t x,y,r,power;
        if(cx<0||cy<0||cx>=16||cy>=16||!radiation_zone(g,(unsigned)(cy*16+cx),&x,&y,&r,&power))continue;
        int xx=(int)g->player.x-x,yy=(int)g->player.y-y;
        uint32_t distance=(uint32_t)((int32_t)xx*xx)+(uint32_t)((int32_t)yy*yy);
        if(distance<nearest){nearest=distance;radius=r;intensity=power;}
    }
    if(nearest<(uint32_t)radius*radius){
        unsigned insulation=0;
        for(unsigned i=0;i<5;i++){
            const CdzItemDef*d=cdz_item_def(g->player.equipment[i].id);
            if(d)insulation+=(unsigned)d->warmth*g->player.equipment[i].condition/100;
        }
        int exposure=(int)(((radius-integer_sqrt(nearest))/200u)*intensity)-(int)(insulation*256u);
        unsigned dose=exposure>=2048?4u:exposure>=1024&&exposure<=1792?2u:exposure>=0&&exposure<=768?1u:0u;
        g->radiation=(uint8_t)(g->radiation+dose>200u?200u:g->radiation+dose);
    }
    if(g->ticks%100u==0){
        /* Half-percent dose units: health loss is radiation/25 percent each
         * five seconds. Carry sub-permille damage in the existing tick phase. */
        unsigned damage=g->radiation/5u+((g->ticks/100u)%5u<g->radiation%5u);
        if(damage)cdz_player_damage(g,(uint16_t)damage,CDZ_DEATH_DISEASE,0);
        if(g->radiation)--g->radiation;
    }
}
static unsigned living(const CdzGame *g)
{
    unsigned n=0;
    for(unsigned i=0;i<CDZ_ENTITY_CAP;i++)if(g->entities[i].type&&g->entities[i].type!=CDZ_ENTITY_CORPSE&&g->entities[i].type<CDZ_ENTITY_CAR)++n;
    return n;
}
static uint16_t clamp_coordinate(int x)
{return(uint16_t)(x<0?0:x>32767?32767:x);}
static void move_target(CdzGame *g,uint16_t distance)
{
    unsigned angle=cdz_random(g,16),r=cdz_random(g,(uint16_t)(distance+1));
    g->zone.target_x=clamp_coordinate((int)g->zone.x+(int)((int32_t)direction[angle][0]*r/127));
    g->zone.target_y=clamp_coordinate((int)g->zone.y+(int)((int32_t)direction[angle][1]*r/127));
}
static void next_zone(CdzGame *g,int first)
{
    CdzZone*z=&g->zone;
    if(first){z->x=z->y=17000;z->radius=17000;z->stage=0;}
    else ++z->stage;
    z->target_radius=zone_radius[z->stage];
    move_target(g,first?4000:(uint16_t)(z->radius-z->target_radius));
    z->start_x=z->x;z->start_y=z->y;z->start_radius=z->radius;
    z->phase=1;z->timer=zone_wait[z->stage];
    /* Source survivors receive destinations inside the next circle. */
    for(unsigned i=0;i<CDZ_ENTITY_CAP;i++){
        CdzEntity*e=&g->entities[i];
        if(e->type>=CDZ_ENTITY_BANDIT&&e->type<=CDZ_ENTITY_FRIENDLY){
            e->home_x=z->target_x;e->home_y=z->target_y;e->timer=2000;
        }
    }
}
static uint16_t interpolate(uint16_t from,uint16_t to,unsigned elapsed,unsigned total)
{return(uint16_t)((int)from+((int32_t)((int)to-(int)from)*(int32_t)elapsed)/(int32_t)total);}
static void battle_tick(CdzGame*g)
{
    CdzZone*z=&g->zone;
    if(z->timer)--z->timer;
    if(z->phase==0||z->phase==3){if(!z->timer)next_zone(g,1);return;}
    if(z->phase==1){if(!z->timer){z->phase=2;z->timer=zone_shrink[z->stage];}return;}
    if((g->ticks&1u)==0||!z->timer){
        unsigned total=zone_shrink[z->stage],elapsed=total-z->timer;
        z->x=interpolate(z->start_x,z->target_x,elapsed,total);
        z->y=interpolate(z->start_y,z->target_y,elapsed,total);
        z->radius=interpolate(z->start_radius,z->target_radius,elapsed,total);
    }
    if(!z->timer){
        if(z->stage==3){z->phase=3;z->timer=12000;z->radius=0;}
        else next_zone(g,0);
    }
}
/* Supply crate contents from project[6][0][1][269][7][2][7][3][7][1]
 * [7][0]. The four bytes are weapon, ammunition, reserve rounds and loaded
 * rounds. IDs are Original item IDs, shared by the portable item catalog. */
static const uint8_t pistol_crate[][4]={
    {181,100,50,8},{152,12,50,7},{170,69,50,17},
    {153,16,30,6},{165,58,70,10},{179,69,50,30}
};
static const uint8_t rifle_crate[][4]={
    {154,17,20,2},{155,17,20,6},{183,100,60,40},{169,69,60,30},
    {173,12,60,30},{157,14,20,6},{159,14,60,30},{160,15,60,30},
    {161,15,60,30},{156,13,20,5},{168,13,20,10},{167,16,25,6},
    {166,58,50,30},{175,11,60,20},{162,11,60,30},{158,11,60,30},
    {174,14,40,40},{184,101,60,30},{185,101,40,20},{177,11,60,30},
    {178,17,25,8},{186,13,20,10}
};
static void supply_item(CdzGame*g,uint16_t id,uint8_t quantity,uint16_t x)
{
    if(id)cdz_loot_spawn(g,cdz_make_item(id,quantity,100),
        (uint16_t)(x+(int)cdz_random(g,49)-24),(uint16_t)(3540+(int)cdz_random(g,49)-24),2);
}
static void supply_choice(CdzGame*g,const uint16_t*items,unsigned count,uint16_t x)
{supply_item(g,items[cdz_random(g,(uint16_t)count)],1,x);}
static void supply_crate(CdzGame*g,unsigned kind,uint16_t x)
{
    if(kind==20||kind==21){
        const uint8_t *entry;
        if(kind==20){
            unsigned choice=cdz_random(g,6);
            if(choice==5&&!(g->unlocks&(1u<<18)))choice=cdz_random(g,5);
            entry=pistol_crate[choice];
        }else{
            static const uint8_t unlock_bit[4]={16,20,19,17};
            unsigned choice=cdz_random(g,22);
            if(choice>=18&&!(g->unlocks&(1u<<unlock_bit[choice-18])))choice=cdz_random(g,18);
            entry=rifle_crate[choice];
        }
        CdzItem weapon=cdz_make_item(entry[0],1,100);weapon.loaded=entry[3];
        cdz_loot_spawn(g,weapon,x,3540,2);supply_item(g,entry[1],entry[2],x);
    }else if(kind==10){
        supply_item(g,CDZ_ITEM_BARBED_WIRE,2,x);
        supply_item(g,CDZ_ITEM_LANDMINE,2,x);supply_item(g,CDZ_ITEM_CLAYMORE,2,x);
    }else if(kind==11){
        supply_item(g,CDZ_ITEM_BLOOD_BAG,1,x);supply_item(g,CDZ_ITEM_SALINE,1,x);
        supply_item(g,CDZ_ITEM_ENERGY_DRINK,1,x);supply_item(g,CDZ_ITEM_BANDAGE,3,x);
    }else if(kind==12){
        static const uint16_t attachments[]={76,77,78,79,83,89,90,82};
        static const uint8_t ammo[][3]={{11,15,20},{12,10,20},{13,5,15},{14,10,20},{15,15,20},
            {16,10,17},{17,8,12},{69,10,25},{100,10,20},{101,15,25}};
        supply_choice(g,attachments,8,x);
        for(unsigned i=0;i<2;i++){
            unsigned choice=cdz_random(g,10);const uint8_t*a=ammo[choice];
            unsigned quantity=choice>=8?a[1]+5u*cdz_random(g,3):a[1]+cdz_random(g,(uint16_t)(a[2]-a[1]));
            supply_item(g,a[0],(uint8_t)quantity,x);
        }
        supply_item(g,CDZ_ITEM_SEWING_KIT,1,x);supply_item(g,CDZ_ITEM_CLEANING_KIT,1,x);
    }else if(kind==22){
        static const uint16_t vest[]={400,401,402,403,404,0,0,0,0};
        static const uint16_t pack[]={450,451,452,453,457,0,0};
        static const uint16_t shirt[]={300,301,303,304,305,306};
        static const uint16_t pants[]={351,353,354,355,356,359,360,362,364,365};
        static const uint16_t melee[]={200,201,202,203,204,205,206,207,208,200,201,202,203,204,205,206,207,208,209};
        static const uint16_t head[]={250,251,252,255,256,259,262,263,0,0,0};
        supply_choice(g,vest,9,x);supply_choice(g,pack,7,x);supply_choice(g,shirt,6,x);
        supply_choice(g,pants,10,x);supply_choice(g,melee,19,x);supply_choice(g,head,11,x);
    }
}
static void breach_supplies(CdzGame*g)
{
    static const uint8_t help[]={20,11,10,12},late_help[]={22,10,11,12};
    unsigned stage=(g->wave-1u)%6u;
    supply_crate(g,stage<4?help[stage]:late_help[cdz_random(g,4)],4648);
    supply_crate(g,stage==0?22:stage<4?21:20+cdz_random(g,2),4350);
}
static uint16_t wave_size(unsigned stage,unsigned cycle)
{
    uint32_t n=(uint32_t)wave_count[stage]*cycle;
    return(uint16_t)(n>65535?65535:n);
}
static void spawn_pending(CdzGame*g)
{
    unsigned stage=(g->wave-1u)%6u,cycle=(g->wave-1u)/6u+1u;
    unsigned total=wave_size(stage,cycle);
    while(g->wave_pending){
        if(g->entity_count>=CDZ_ENTITY_CAP){
            unsigned corpse=0;
            while(corpse<CDZ_ENTITY_CAP&&g->entities[corpse].type!=CDZ_ENTITY_CORPSE)++corpse;
            if(corpse==CDZ_ENTITY_CAP)break;
            memset(&g->entities[corpse],0,sizeof(CdzEntity));--g->entity_count;
        }
        unsigned ordinal=total-g->wave_pending,gate=ordinal&3u;
        uint8_t type=CDZ_ENTITY_INFECTED;
        if(stage==2&&ordinal>=24u*cycle)type=CDZ_ENTITY_FAST_INFECTED;
        if(stage==3)type=CDZ_ENTITY_FAST_INFECTED;
        if(stage==4)type=CDZ_ENTITY_SOLDIER_INFECTED;
        int x=breach_gate[gate][0]+(int)cdz_random(g,121)-60;
        int y=breach_gate[gate][1]+(int)cdz_random(g,121)-60;
        uint8_t index=cdz_spawn(g,type,(uint16_t)x,(uint16_t)y);
        if(index==CDZ_NO_ENTITY)break;
        CdzEntity*e=&g->entities[index];e->flags|=CDZ_EF_ALERT;e->timer=65000;
        if(stage==5){e->weapon=CDZ_ITEM_PM;e->ammo=50;}
        --g->wave_pending;
    }
}
CdzResult cdz_start_wave(CdzGame*g)
{
    if(!g||g->scenario!=CDZ_SCENARIO_BREACH)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(!g->wave_ready||g->wave_pending||living(g)||g->player.action_ticks)return CDZ_ERR_BLOCKED;
    if(g->wave==65535)return CDZ_ERR_FULL;
    /* The next wave is an explicit action; remove old corpse actors to make
     * room, while already dropped loot and placed defenses remain intact. */
    for(unsigned i=0;i<CDZ_ENTITY_CAP;i++)if(g->entities[i].type==CDZ_ENTITY_CORPSE){memset(&g->entities[i],0,sizeof(CdzEntity));--g->entity_count;}
    ++g->wave;g->wave_ready=0;
    g->wave_pending=wave_size((g->wave-1u)%6u,(g->wave-1u)/6u+1u);
    g->player.food=g->player.water=g->player.warmth=1000;
    g->player.illness=0;g->player.status&=(uint16_t)~CDZ_STATUS_SICK;
    spawn_pending(g);return CDZ_OK;
}
void cdz_scenario_init(CdzGame*g)
{
    memset(&g->zone,0,sizeof(g->zone));g->wave_pending=0;g->wave_ready=0;
    if(g->scenario==CDZ_SCENARIO_RADIATION){
        for(unsigned i=0;i<CDZ_LOCATION_CAP;i++){
            uint16_t x,y,radius,intensity;
            if(radiation_zone(g,i,&x,&y,&radius,&intensity)){
                g->radiation_x=x>>CDZ_TILE_SHIFT;g->radiation_y=y>>CDZ_TILE_SHIFT;break;
            }
        }
    }
    if(g->scenario==CDZ_SCENARIO_BATTLE_ROYALE){
        g->zone.timer=3600;
        /* The source bonus mode increases available loot. Keep the bounded
         * pool and add useful supplies in already generated locations. */
        for(unsigned i=0;i<g->building_count&&g->loot_count<CDZ_LOOT_CAP/2;i++){
            const CdzBuilding*b=&g->buildings[i];
            cdz_loot_spawn(g,cdz_make_item(cdz_pick_loot(g,1),1,100),CDZ_CENTER(b->x+b->w/2),CDZ_CENTER(b->y+b->h/2),0);
        }
    }
    if(g->scenario==CDZ_SCENARIO_BREACH){
        memset(g->entities,0,sizeof(g->entities));memset(g->loot,0,sizeof(g->loot));
        memset(g->locations,0,sizeof(g->locations));memset(g->buildings,0,sizeof(g->buildings));
        memset(g->structures,0,sizeof(g->structures));memset(g->explored,0,sizeof(g->explored));memset(g->looted,0,sizeof(g->looted));
        g->entity_count=g->loot_count=g->building_count=g->structure_count=0;
        memset(g->tiles,CDZ_TILE_ROCK,sizeof(g->tiles));
        for(unsigned y=4;y<26;y++)for(unsigned x=6;x<30;x++)g->tiles[y*128+x]=CDZ_TILE_GRASS;
        for(unsigned y=11;y<19;y++)for(unsigned x=14;x<22;x++)g->tiles[y*128+x]=CDZ_TILE_FLOOR;
        g->player.x=4510;g->player.y=3742;g->boat_x=g->boat_y=0;g->vehicle=CDZ_NO_ENTITY;
        g->wave=0;g->wave_timer=0;g->wave_ready=1;
    }
}
void cdz_scenario_tick(CdzGame*g)
{
    if(g->scenario==CDZ_SCENARIO_BATTLE_ROYALE)battle_tick(g);
    if(g->scenario==CDZ_SCENARIO_BREACH&&!g->wave_ready){
        if(g->wave_pending)spawn_pending(g);
        if(!g->wave_pending&&!living(g)){g->wave_ready=1;breach_supplies(g);}
    }
}
void cdz_scenario_second(CdzGame*g)
{
    unsigned i;
    if(g->scenario==CDZ_SCENARIO_RADIATION)radiation_second(g);
    if(g->scenario==CDZ_SCENARIO_PUBLIC_ENEMY&&g->ticks>=6000){
        if(g->ticks%200u==0){
            g->player.karma=-100;
            for(i=0;i<CDZ_ENTITY_CAP;i++){
                CdzEntity*e=&g->entities[i];
                if(e->type>=CDZ_ENTITY_BANDIT&&e->type<=CDZ_ENTITY_FRIENDLY){
                    e->type=CDZ_ENTITY_BANDIT;e->flags=(uint8_t)((e->flags|CDZ_EF_ALERT)&~CDZ_EF_FOLLOW);e->timer=400;
                }
            }
        }
        if(g->ticks%100u==0)for(i=0;i<CDZ_ENTITY_CAP;i++){
            CdzEntity*e=&g->entities[i];
            if(e->type>=CDZ_ENTITY_INFECTED&&e->type<=CDZ_ENTITY_WOLF&&cdz_distance(e->x,e->y,g->player.x,g->player.y)<3000){e->flags|=CDZ_EF_ALERT;e->timer=200;}
        }
    }
    if(g->scenario==CDZ_SCENARIO_BATTLE_ROYALE){
        CdzZone*z=&g->zone;
        if(g->ticks%400u==0)g->player.karma=-100;
        if(z->phase==1||z->phase==2){
            int dx=(int)g->player.x-z->x,dy=(int)g->player.y-z->y;
            int32_t squared=(int32_t)dx*dx+(int32_t)dy*dy;
            if(squared>=(int32_t)z->radius*z->radius)cdz_player_damage(g,(uint16_t)((z->stage+1u)*10u),CDZ_DEATH_DISEASE,0);
        }
    }
}
int cdz_scenario_respawn(CdzGame*g)
{
    if(g->scenario!=CDZ_SCENARIO_CASUAL)return 0;
    CdzPlayer*p=&g->player;
    for(unsigned i=0;i<CDZ_INVENTORY_CAP;i++)if(p->inventory[i].id)cdz_loot_spawn(g,p->inventory[i],p->x,p->y,1);
    for(unsigned i=0;i<CDZ_EQUIP_COUNT;i++)if(p->equipment[i].id)cdz_loot_spawn(g,p->equipment[i],p->x,p->y,1);
    memset(p->inventory,0,sizeof(p->inventory));memset(p->equipment,0,sizeof(p->equipment));
    p->equipment[CDZ_EQUIP_PANTS]=cdz_make_item(CDZ_ITEM_JEANS,1,100);
    p->equipment[CDZ_EQUIP_SHIRT]=cdz_make_item(CDZ_ITEM_TSHIRT,1,100);
    p->x=3200;p->y=16512;p->blood=1000;p->food=p->water=p->warmth=500;
    p->status=p->illness=p->pain=p->reload_ticks=p->energy_ticks=0;
    p->action_ticks=p->action_total=p->action_id=0;p->action_slot=p->bleeding=0;
    g->vehicle=CDZ_NO_ENTITY;g->bunker=0;g->mode=CDZ_ALIVE;return 1;
}
