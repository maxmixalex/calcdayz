#include "internal.h"

static int hostile(uint8_t type){return(type>=CDZ_ENTITY_INFECTED&&type<=CDZ_ENTITY_WOLF)||type==CDZ_ENTITY_BANDIT;
    }
void cdz_add_xp(CdzGame *g,uint16_t amount) {
    uint32_t xp=(uint32_t)g->player.xp+amount;
    uint32_t need=216u+(uint32_t)(g->player.level-1u)*54u;
    while(xp>=need && g->player.level<CDZ_PERK_COUNT+1) {
        xp-=need;
    ++g->player.level;
    ++g->player.perk_points;
        need=216u+(uint32_t)(g->player.level-1u)*54u;
        cdz_event(g,CDZ_EVENT_LEVEL_UP,0,g->player.level);
    }
    g->player.xp=(uint16_t)(xp>65535?65535:xp);
}
CdzResult cdz_learn_perk(CdzGame *g,CdzPerk perk) {
    if(!g||(unsigned)perk>=CDZ_PERK_COUNT)return CDZ_ERR_ARGUMENT;
    if(!g->player.perk_points||CDZ_HAS_PERK(g,perk))return CDZ_ERR_MISSING;
    g->player.perks|=1UL<<perk;
    --g->player.perk_points;
    cdz_event(g,CDZ_EVENT_PERK,0,(uint16_t)perk);
    return CDZ_OK;
}
static void player_death(CdzGame *g,CdzDeath cause) {
    if(g->mode==CDZ_DEAD)return;
    g->death_cause=(uint8_t)cause;
    ++g->deaths;
    if(g->ticks>g->best_ticks)g->best_ticks=g->ticks;
    g->mode=CDZ_DEAD;
    (void)cdz_scenario_respawn(g);
    cdz_event(g,CDZ_EVENT_DEATH,0,(uint16_t)cause);
}
void cdz_player_damage(CdzGame *g,uint16_t damage,CdzDeath cause,int bleed) {
    CdzPlayer *p=&g->player;
    unsigned i,armor=0;
    if(g->mode==CDZ_DEAD||!damage)return;
    if(bleed) {
        for(i=0;i<5;i++) {
            CdzItem *item=&p->equipment[i];
    const CdzItemDef *d=cdz_item_def(item->id);
            if(d&&item->condition) {
                armor+=(unsigned)d->armor*item->condition/100;
                if(cdz_random(g,3)==0)--item->condition;
            }
        }
        if(armor>75)armor=75;
        damage=(uint16_t)((unsigned)damage*(100-armor)/100);
        if(g->difficulty==CDZ_NOVICE)damage=(uint16_t)(damage*3/4);
        if(bleed==1) {
            static const uint8_t block[]={15,35,25,15,25,15,35,35,35,25,35};
            uint16_t id=p->equipment[CDZ_EQUIP_MELEE].id;unsigned chance=0;
            if(id>=200&&id<=210)chance=block[id-200];
            if(id>=42&&id<=44)chance=5;
            if(chance&&CDZ_HAS_PERK(g,CDZ_PERK_BLOCKER))chance+=10;
            if(chance&&cdz_random(g,200)<chance*2u+1u)damage=0;
        }
        if(damage&&cdz_random(g,100)<12){p->bleeding=1;
    p->status|=CDZ_STATUS_BLEEDING;
    cdz_event(g,CDZ_EVENT_BLEEDING,0,p->bleeding);
    }
        if(damage>200&&cdz_random(g,100)<10){p->pain=1200;
    p->status|=CDZ_STATUS_FRACTURE;
    }
        if(cause==CDZ_DEATH_INFECTED&&cdz_random(g,1000)<8){p->illness=600;
    p->status|=CDZ_STATUS_SICK;
    cdz_event(g,CDZ_EVENT_SICK,0,0);
    }
        cdz_check_capacity(g);
    }
    if(damage>=p->blood){p->blood=0;
    player_death(g,cause);
    }else p->blood-=damage;
}
void cdz_entity_damage(CdzGame *g,uint8_t index,uint16_t damage,int player_hit) {
    CdzEntity *e;
    uint8_t old;
    if(index>=CDZ_ENTITY_CAP)return;
    e=&g->entities[index];
    if(!e->type||e->type==CDZ_ENTITY_CORPSE)return;
    if(player_hit&&e->type==CDZ_ENTITY_NEUTRAL){e->type=CDZ_ENTITY_BANDIT;
    g->player.karma-=20;
    }
    if(player_hit&&e->type==CDZ_ENTITY_FRIENDLY){e->type=CDZ_ENTITY_BANDIT;
    g->player.karma-=30;
    }
    e->flags|=CDZ_EF_ALERT;
    e->timer=240;
    if(damage<(uint16_t)e->health){e->health-=(int16_t)damage;
    return;
    }
    old=e->type;
    e->aux=old;
    e->type=CDZ_ENTITY_CORPSE;
    e->health=0;
    e->timer=600;
    e->flags=0;
    if(player_hit) {
        CdzPlayer *p=&g->player;
        if(old<=CDZ_ENTITY_HEAVY_INFECTED){++p->kills;
    ++g->total_kills;
    }
        else if(old==CDZ_ENTITY_BANDIT){++p->bandit_kills;
    p->karma+=5;
    }
        else if(old<=CDZ_ENTITY_RABBIT)++p->animal_kills;
        cdz_add_xp(g,(uint16_t)(old==CDZ_ENTITY_BANDIT?30:old==CDZ_ENTITY_HEAVY_INFECTED?40:10));
        cdz_event(g,CDZ_EVENT_KILL,0,old);
        cdz_check_unlocks(g);
    }
}
CdzResult cdz_reload(CdzGame *g) {
    CdzPlayer *p;
    CdzItem *gun;
    const CdzItemDef *d;
    uint16_t ammo;
    if(!g)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    p=&g->player;
    gun=&p->equipment[p->active_weapon];
    d=cdz_item_def(gun->id);
    if(!d||!d->ammo||p->reload_ticks)return CDZ_ERR_ARGUMENT;
    if(gun->loaded>=d->capacity)return CDZ_OK;
    ammo=d->ammo;
    if(gun->id==CDZ_ITEM_BOW&&!cdz_inventory_count(g,ammo))ammo=CDZ_ITEM_COMPOSITE_ARROW;
    if(!cdz_inventory_count(g,ammo)){cdz_event(g,CDZ_EVENT_NO_AMMO,ammo,0);
    return CDZ_ERR_MISSING;
    }
    p->reload_ticks=cdz_weapon_reload_ticks(gun->id,gun->attachment);
    cdz_event(g,CDZ_EVENT_RELOADING,gun->id,p->reload_ticks);
    return CDZ_OK;
}
static void finish_reload(CdzGame *g) {
    CdzItem *gun=&g->player.equipment[g->player.active_weapon];
    const CdzItemDef *d=cdz_item_def(gun->id);
    uint16_t ammo;
    uint16_t count;
    uint8_t need;
    if(!d||gun->loaded>d->capacity)return;
    ammo=d->ammo;
    count=cdz_inventory_count(g,ammo);
    if(gun->id==CDZ_ITEM_BOW&&!count){ammo=CDZ_ITEM_COMPOSITE_ARROW;
    count=cdz_inventory_count(g,ammo);
    gun->attachment|=128;
    }
    else gun->attachment&=(uint8_t)~128u;
    need=(uint8_t)(d->capacity-gun->loaded);
    if(need>count)need=(uint8_t)count;
    if(need&&cdz_take(g,ammo,need))gun->loaded+=need;
}
static uint8_t choose_target(CdzGame *g,int range,int ax,int ay) {
    uint8_t target=CDZ_NO_ENTITY;
    int best=range;
    unsigned i;
    for(i=0;i<CDZ_ENTITY_CAP;i++) {
        CdzEntity *e=&g->entities[i];
    int d;
        if(!e->type||e->type==CDZ_ENTITY_CORPSE||e->type>=CDZ_ENTITY_CAR)continue;
        if(!hostile(e->type)&&!ax&&!ay)continue;
        d=cdz_distance(g->player.x,g->player.y,e->x,e->y);
        if(d>best)continue;
        if((ax||ay)&&((int)e->x-g->player.x)*ax+((int)e->y-g->player.y)*ay<0)continue;
        if(!cdz_line_clear(g,g->player.x>>CDZ_TILE_SHIFT,g->player.y>>CDZ_TILE_SHIFT,e->x>>CDZ_TILE_SHIFT,e->y>>CDZ_TILE_SHIFT))continue;
        best=d;
    target=(uint8_t)i;
    }
    return target;
}
/* Packed scope bonus indices: 0,5,10,15,20,25,30,40 percent. */
static uint8_t headshot_bonus(uint16_t weapon,uint8_t attachment) {
    unsigned scope=attachment&7u;
    if(weapon==CDZ_ITEM_AUG||weapon==CDZ_ITEM_MADSEN)return 1;
    if(scope==1)return weapon==CDZ_ITEM_VSS?2:1;
    if(scope==2)return weapon==CDZ_ITEM_MOSIN?3:2;
    if(scope==3)return weapon==CDZ_ITEM_SVD?3:weapon==CDZ_ITEM_VSS||weapon==CDZ_ITEM_SV98?5:2;
    if(scope==4)return 2;
    if(scope==5)return weapon==CDZ_ITEM_SV98?7:weapon==CDZ_ITEM_SKS?4:6;
    return 0;
}
void cdz_combat(CdzGame *g,const CdzInput *input) {
    CdzPlayer *p=&g->player;
    CdzItem *gun=&p->equipment[p->active_weapon],*melee=&p->equipment[CDZ_EQUIP_MELEE];
    const CdzItemDef *gd=cdz_item_def(gun->id),*md=cdz_item_def(melee->id);
    const CdzWeaponDef *wd=cdz_weapon_def(gun->id);
    uint8_t target,aimed=0;
    unsigned i;
    if(p->reload_ticks&&!--p->reload_ticks)finish_reload(g);
    if(p->gun_ticks>5)p->gun_ticks-=5;
    if(p->melee_ticks>5)p->melee_ticks-=5;
    if(wd) {
        unsigned base=wd->base_spread_q4,reduction=0,scope=gun->attachment&7;
        static const uint16_t scope_ids[]={0,76,77,78,79,98};
        if(scope&&scope<6)reduction=cdz_attachment_def(scope_ids[scope])->spread_reduction*4u;
        if((gun->attachment&24)==24)reduction+=20;
        base=base>reduction?base-reduction:0;
        if(input->move_x||input->move_y)base+=wd->run_spread_q4;
        if(p->spread_q4<base)p->spread_q4=(uint8_t)base;
        if(!input->move_x&&!input->move_y&&!(input->buttons&CDZ_BTN_FIRE)) {
            if(++p->spread_phase>=2) {
                p->spread_phase=0;
                p->spread_q4=(uint8_t)(p->spread_q4>base+wd->decay_q4?(unsigned)p->spread_q4-wd->decay_q4:base);
            }
        } else p->spread_phase=0;
        aimed=(uint8_t)(!input->move_x&&!input->move_y&&p->spread_q4==base);
        p->aim=(uint8_t)(p->spread_q4>=wd->max_spread_q4?0:100u-(unsigned)p->spread_q4*100u/wd->max_spread_q4);
    }
    if(g->vehicle!=CDZ_NO_ENTITY||p->action_ticks)return;
    if((input->buttons&CDZ_BTN_FIRE)&&gd&&!p->reload_ticks&&p->gun_ticks<=5) {
        if(!gun->loaded){cdz_reload(g);
    return;
    }
        if(!gun->condition){cdz_event(g,CDZ_EVENT_INVALID,gun->id,0);
    return;
    }
        target=choose_target(g,(gd->range+((gun->attachment&7)?2:0))*64,input->aim_x,input->aim_y);
        {
            static const int8_t direction[8][2]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
            const CdzBallisticDef *bd=cdz_ballistic_def(gun->id);
            unsigned pellet,pellets=gd->ammo==CDZ_ITEM_AMMO12?5u:1u,free_slots=0;
            int tx=(int)p->x+direction[p->facing][0]*1024;
            int ty=(int)p->y+direction[p->facing][1]*1024;
            unsigned noise=bd?bd->noise:0;
            if(target!=CDZ_NO_ENTITY){tx=g->entities[target].x;ty=g->entities[target].y;}
            for(i=0;i<CDZ_PROJECTILE_CAP;i++)if(!g->projectiles[i].life)++free_slots;
            if(free_slots<pellets)return;
            for(pellet=0;pellet<pellets;pellet++) {
                uint16_t damage=(uint16_t)(gd->damage*10u);uint8_t flags=0;
                if(aimed&&pellets==1)flags|=(uint8_t)(CDZ_PF_AIMED|(headshot_bonus(gun->id,gun->attachment)<<4));
                if(gd->ammo==CDZ_ITEM_ARROWS||gd->ammo==CDZ_ITEM_COMPOSITE_ARROW)flags|=CDZ_PF_ARROW;
                if(gd->ammo==CDZ_ITEM_COMPOSITE_ARROW||(gun->id==CDZ_ITEM_BOW&&(gun->attachment&128)))flags|=CDZ_PF_COMPOSITE;
                if(gun->id==CDZ_ITEM_BOW&&(flags&CDZ_PF_COMPOSITE))damage=(uint16_t)(damage*3u/2u);
                (void)cdz_projectile_launch(g,p->x,p->y,tx,ty,gun->id,damage,p->spread_q4,CDZ_NO_ENTITY,flags);
            }
            --gun->loaded;p->gun_ticks=(uint16_t)(p->gun_ticks+(gd->delay?gd->delay:20));
            if(cdz_random(g,12)==0)--gun->condition;
            if(bd&&((gun->attachment&24)==8||(gun->attachment&24)==16))noise=bd->silenced_noise;
            for(i=0;i<CDZ_ENTITY_CAP;i++)if(hostile(g->entities[i].type)&&
                cdz_distance(p->x,p->y,g->entities[i].x,g->entities[i].y)<CDZ_SOURCE_PX((int)noise)) {
                g->entities[i].flags|=CDZ_EF_ALERT;g->entities[i].timer=240;
            }
        }
        if(wd){unsigned spread=p->spread_q4+wd->shot_spread_q4;p->spread_q4=(uint8_t)(spread>wd->max_spread_q4?wd->max_spread_q4:spread);}
    }
    target=choose_target(g,140,0,0);
    if(target!=CDZ_NO_ENTITY&&p->melee_ticks<=5&&!(input->buttons&CDZ_BTN_SNEAK)) {
        uint16_t damage=(uint16_t)(md&&melee->condition?md->damage*10:80);
        uint8_t before=g->entities[target].type;
        {
            static const uint8_t critical[]={25,15,25,25,25,25,15,15,15,35,40};
            unsigned chance=md&&melee->id>=200&&melee->id<=210?critical[melee->id-200]:10;
            if(melee->id==CDZ_ITEM_HUNTER_KNIFE)chance=15;
            if(melee->id==CDZ_ITEM_ARMY_KNIFE)chance=10;
            if(melee->id==CDZ_ITEM_BUTCHER_KNIFE)chance=20;
            if(CDZ_HAS_PERK(g,CDZ_PERK_PUNCHER))chance+=10;
            if(cdz_random(g,200)<chance*2u+1u)damage=(uint16_t)(damage*2u);
        }
        p->melee_ticks=(uint16_t)(p->melee_ticks+(md&&md->delay?md->delay:50));
        if(md&&melee->condition&&cdz_random(g,5)==0)--melee->condition;
        cdz_entity_damage(g,target,damage,1);
        if(!melee->id&&before<=CDZ_ENTITY_HEAVY_INFECTED&&g->entities[target].type==CDZ_ENTITY_CORPSE)++g->fist_kills;
        if(before==CDZ_ENTITY_BANDIT&&g->entities[target].type==CDZ_ENTITY_CORPSE&&
           (melee->id==CDZ_ITEM_HATCHET||melee->id==CDZ_ITEM_FIRE_AXE))g->run_flags|=8;
        cdz_check_unlocks(g);
    }
}
static void steer(CdzGame *g,CdzEntity *e,int tx,int ty,int speed,int flee) {
    int dx=tx-(int)e->x,dy=ty-(int)e->y,mx,my;
    uint16_t ox=e->x,oy=e->y;
    mx=dx>24?speed:dx<-24?-speed:0;
    my=dy>24?speed:dy<-24?-speed:0;
    if(mx&&my){mx=mx*181/256;
    my=my*181/256;
    }
    if(flee){mx=-mx;
    my=-my;
    }
    cdz_move(g,&e->x,&e->y,mx,my);
    if(e->x==ox&&e->y==oy){
        if(e->state&1)cdz_move(g,&e->x,&e->y,-my,mx);
        else cdz_move(g,&e->x,&e->y,my,-mx);
        if(e->x==ox&&e->y==oy)e->state^=1;
    }
    dx=(int)e->x-ox;dy=(int)e->y-oy;
    if(dx||dy)e->direction=(uint8_t)(dy<0?(dx<0?7:dx>0?1:0):dy>0?(dx<0?5:dx>0?3:4):(dx<0?6:2));
}
void cdz_ai_tick(CdzGame *g) {
    unsigned i,j;
    CdzPlayer *p=&g->player;
    for(i=0;i<CDZ_ENTITY_CAP;i++) {
        CdzEntity *e=&g->entities[i];
    int distance,range,speed=7,flee=0;
    uint16_t tx=p->x,ty=p->y;
    uint8_t target=CDZ_NO_ENTITY;
        if(!e->type||e->type==CDZ_ENTITY_CORPSE||e->type>=CDZ_ENTITY_CAR)continue;
        distance=cdz_distance(p->x,p->y,e->x,e->y);
        if(distance>6144&&g->ticks%20!=i%20)continue;
        if(e->cooldown)--e->cooldown;
        range=CDZ_SOURCE_PX(335);
        if(e->type==CDZ_ENTITY_DEER||e->type==CDZ_ENTITY_RABBIT) {
            flee=1;range=CDZ_SOURCE_PX(e->type==CDZ_ENTITY_DEER?300:250);speed=14;
        }
        if(e->type>=CDZ_ENTITY_WOLF&&e->type<=CDZ_ENTITY_RABBIT&&CDZ_HAS_PERK(g,CDZ_PERK_HUNTER))range=CDZ_SOURCE_PX(250);
        if(e->type>=CDZ_ENTITY_BANDIT)range=CDZ_SOURCE_PX(360);
        if(g->last_buttons&CDZ_BTN_SNEAK)range/=2;
        if(e->type==CDZ_ENTITY_FAST_INFECTED||e->type==CDZ_ENTITY_WOLF)speed=12;
        if(e->type==CDZ_ENTITY_CRAWLER)speed=4;
        if(e->type==CDZ_ENTITY_HEAVY_INFECTED)speed=6;
        {
            static const int8_t facing[8][2]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
            int front=((int)p->x-e->x)*facing[e->direction][0]+((int)p->y-e->y)*facing[e->direction][1]>=0;
            int sees=e->type>=CDZ_ENTITY_DEER||front||(e->type<=CDZ_ENTITY_HEAVY_INFECTED&&distance<CDZ_SOURCE_PX(70));
            if(sees&&distance<range&&cdz_line_clear(g,e->x>>CDZ_TILE_SHIFT,e->y>>CDZ_TILE_SHIFT,p->x>>CDZ_TILE_SHIFT,p->y>>CDZ_TILE_SHIFT)) {
                e->flags|=CDZ_EF_ALERT;e->timer=200;
            }
        }
        if(e->type==CDZ_ENTITY_NEUTRAL)e->flags&=(uint8_t)~CDZ_EF_ALERT;
        if(e->type==CDZ_ENTITY_FRIENDLY) {
            int closest=2048;
            for(j=0;j<CDZ_ENTITY_CAP;j++)if(hostile(g->entities[j].type)) {
                int d=cdz_distance(e->x,e->y,g->entities[j].x,g->entities[j].y);
                if(d<closest&&cdz_line_clear(g,e->x>>CDZ_TILE_SHIFT,e->y>>CDZ_TILE_SHIFT,g->entities[j].x>>CDZ_TILE_SHIFT,g->entities[j].y>>CDZ_TILE_SHIFT)){closest=d;
    target=(uint8_t)j;
    }
            }
            if(target!=CDZ_NO_ENTITY){tx=g->entities[target].x;
    ty=g->entities[target].y;
    distance=closest;
    e->flags|=CDZ_EF_ALERT;
    }
            else if(e->flags&CDZ_EF_FOLLOW){if(distance>512)steer(g,e,p->x,p->y,10,0);
    continue;
    }
            else e->flags&=(uint8_t)~CDZ_EF_ALERT;
        }
        if(e->flags&CDZ_EF_ALERT) {
            if(e->timer)--e->timer;
    else e->flags&=(uint8_t)~CDZ_EF_ALERT;
            if(flee){steer(g,e,tx,ty,speed,1);
    continue;
    }
            if(e->weapon&&e->ammo&&distance>300&&distance<2048&&
               cdz_line_clear(g,e->x>>CDZ_TILE_SHIFT,e->y>>CDZ_TILE_SHIFT,tx>>CDZ_TILE_SHIFT,ty>>CDZ_TILE_SHIFT)) {
                if(!e->cooldown) {
                    const CdzItemDef *d=cdz_item_def(e->weapon);
    e->cooldown=28;
    --e->ammo;
                    uint16_t damage=(uint16_t)(d?d->damage*7u:100);
                    uint8_t flags=(uint8_t)(target==CDZ_NO_ENTITY?CDZ_PF_HOSTILE:0);
                    (void)cdz_projectile_launch(g,e->x,e->y,tx,ty,e->weapon,damage,32,(uint8_t)i,flags);
                }
                continue;
            }
            if(distance>80)steer(g,e,tx,ty,speed,0);
            else if(!e->cooldown) {
                uint16_t damage=e->type==CDZ_ENTITY_HEAVY_INFECTED?220:e->type==CDZ_ENTITY_WOLF?100:80;
                e->cooldown=e->type==CDZ_ENTITY_FAST_INFECTED?14:24;
                if(target==CDZ_NO_ENTITY)cdz_player_damage(g,damage,e->type==CDZ_ENTITY_WOLF?CDZ_DEATH_WOLF:e->type==CDZ_ENTITY_BANDIT?CDZ_DEATH_BANDIT:CDZ_DEATH_INFECTED,1);
                else cdz_entity_damage(g,target,damage,0);
            }
        } else {
            if(e->timer)--e->timer;
            else {e->timer=(uint16_t)(80+cdz_random(g,120));
    e->home_x=(uint16_t)(e->x+(int)cdz_random(g,1537)-768);
    e->home_y=(uint16_t)(e->y+(int)cdz_random(g,1537)-768);
    }
            steer(g,e,e->home_x,e->home_y,5,0);
        }
        if(g->mode==CDZ_DEAD)return;
    }
}

const CdzItem *cdz_active_weapon(const CdzGame *g) {
    if(!g)return NULL;
    return &g->player.equipment[g->player.active_weapon==CDZ_EQUIP_SIDEARM?CDZ_EQUIP_SIDEARM:CDZ_EQUIP_GUN];
}
CdzResult cdz_switch_weapon(CdzGame *g) {
    if(!g)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    g->player.active_weapon=g->player.active_weapon==CDZ_EQUIP_GUN?CDZ_EQUIP_SIDEARM:CDZ_EQUIP_GUN;
    g->player.reload_ticks=0;
    cdz_event(g,CDZ_EVENT_EQUIPPED,g->player.equipment[g->player.active_weapon].id,0);
    return CDZ_OK;
}
