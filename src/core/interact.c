#include "internal.h"

CdzResult cdz_travel(CdzGame *g) {
    uint16_t required;
    CdzEvent ev;
    if(!g)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(cdz_distance(g->player.x,g->player.y,CDZ_CENTER(g->boat_x),CDZ_CENTER(g->boat_y))>CDZ_INTERACT_RANGE)return CDZ_ERR_RANGE;
    required=g->island==0?CDZ_ITEM_WOOD:g->island==1?CDZ_ITEM_DUCT_TAPE:CDZ_ITEM_GASOLINE;
    ev=g->island==0?CDZ_EVENT_TRAVEL_NEED_WOOD:g->island==1?CDZ_EVENT_TRAVEL_NEED_TAPE:CDZ_EVENT_TRAVEL_NEED_FUEL;
    if(!g->boat_repaired&&!cdz_take(g,required,1)){cdz_event(g,ev,required,0);
    return CDZ_ERR_MISSING;
    }
    if(g->island<254)++g->island;
    g->quest=0;
    g->quest_item=0;
    g->quest_timer=0;
    cdz_world_generate(g);
    cdz_add_xp(g,100);
    cdz_event(g,CDZ_EVENT_TRAVELLED,0,g->island+1);
    return CDZ_OK;
}
static CdzResult talk(CdzGame *g,CdzEntity *e) {
    CdzPlayer *p=&g->player;
    if(g->quest) {
        int done=(g->quest==1&&cdz_inventory_count(g,g->quest_item))||
            (g->quest==2&&cdz_inventory_count(g,CDZ_ITEM_CASE))||
            (g->quest==3&&p->bandit_kills>g->quest_timer);
        if(done) {
            if(g->quest==1)cdz_take(g,g->quest_item,1);
            if(g->quest==2)cdz_take(g,CDZ_ITEM_CASE,1);
            g->quest=0;
    g->quest_item=0;
    ++g->quests_done;
    p->karma+=10;
            cdz_loot_spawn(g,cdz_make_item(cdz_pick_loot(g,1),1,100),e->x,e->y,0);
            cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_BANDAGE,2,100),e->x,e->y,0);
            cdz_add_xp(g,150);
    cdz_event(g,CDZ_EVENT_TRADE,0,1);
    cdz_check_unlocks(g);
    return CDZ_OK;
        }
        cdz_event(g,CDZ_EVENT_QUEST,g->quest_item,g->quest);
    return CDZ_ERR_MISSING;
    }
    if(e->type==CDZ_ENTITY_FRIENDLY) {
        e->flags^=CDZ_EF_FOLLOW;
    cdz_event(g,CDZ_EVENT_TRADE,0,(e->flags&CDZ_EF_FOLLOW)!=0);
    return CDZ_OK;
    }
    g->quest=(uint8_t)(1+cdz_random(g,3));
    g->quest_timer=p->bandit_kills;
    if(g->quest==1)g->quest_item=CDZ_ITEM_BANDAGE;
    if(g->quest==2) {
        g->quest_item=CDZ_ITEM_CASE;
        uint16_t x=CDZ_CENTER(370),y=CDZ_CENTER(242);
        if(!cdz_nearest_free(g,&x,&y)||!cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_CASE,1,100),x,y,2)) {
            g->quest=0;g->quest_item=0;return CDZ_ERR_FULL;
        }
        CDZ_BIT_SET(g->explored,CDZ_CELL_INDEX(x>>CDZ_TILE_SHIFT,y>>CDZ_TILE_SHIFT));
    }
    cdz_event(g,CDZ_EVENT_QUEST,g->quest_item,g->quest);
    return CDZ_OK;
}
CdzResult cdz_interact_now(CdzGame *g,int schedule_actions) {
    CdzPlayer *p;
    unsigned i;
    int x,y,dx,dy;
    CdzResult r;
    if(!g)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    p=&g->player;
    if(g->vehicle!=CDZ_NO_ENTITY) {
        g->vehicle=CDZ_NO_ENTITY;
    cdz_event(g,CDZ_EVENT_USED,CDZ_ITEM_TOOLBOX,0);
    return CDZ_OK;
    }
    for(i=0;i<CDZ_LOOT_CAP;i++)if(g->loot[i].item.id&&cdz_distance(p->x,p->y,g->loot[i].x,g->loot[i].y)<=CDZ_INTERACT_RANGE) {
        CdzItem item=g->loot[i].item;
    const CdzItemDef *d=cdz_item_def(item.id);
        if(d&&(d->flags&CDZ_IF_AMMO)&&!(g->loot[i].flags&1)&&CDZ_HAS_PERK(g,CDZ_PERK_BULLET_FARMER)) {
            unsigned q=item.quantity+3;
    item.quantity=(uint8_t)(q>d->stack?d->stack:q);
        }
        r=cdz_give(g,item);
    if(r!=CDZ_OK)return r;
        memset(&g->loot[i],0,sizeof(CdzLoot));
    --g->loot_count;
        cdz_event(g,CDZ_EVENT_PICKUP,item.id,item.quantity);
    return CDZ_OK;
    }
    for(i=0;i<CDZ_ENTITY_CAP;i++)if(g->entities[i].type&&cdz_distance(p->x,p->y,g->entities[i].x,g->entities[i].y)<CDZ_INTERACT_RANGE) {
        CdzEntity *e=&g->entities[i];
        if(e->type==CDZ_ENTITY_CORPSE) {
            if(e->flags&CDZ_EF_LOOTED)return CDZ_ERR_MISSING;
            if(e->aux==CDZ_ENTITY_DEER||e->aux==CDZ_ENTITY_RABBIT) {
                if(!cdz_has_tool(g,CDZ_ITEM_HUNTER_KNIFE)&&!cdz_has_tool(g,CDZ_ITEM_ARMY_KNIFE)&&!cdz_has_tool(g,CDZ_ITEM_BUTCHER_KNIFE))return CDZ_ERR_MISSING;
                if(schedule_actions) {
                    unsigned k;for(k=0;k<CDZ_INVENTORY_CAP;k++)if(p->inventory[k].id>=CDZ_ITEM_HUNTER_KNIFE&&p->inventory[k].id<=CDZ_ITEM_BUTCHER_KNIFE)return cdz_use(g,(uint8_t)k);
                    return cdz_use_equipped(g,CDZ_EQUIP_MELEE);
                }
                cdz_loot_spawn(g,cdz_make_item(e->aux==CDZ_ENTITY_DEER?CDZ_ITEM_RAW_STEAK:CDZ_ITEM_RABBIT_MEAT,e->aux==CDZ_ENTITY_DEER?2:1,100),e->x,e->y,0);
            } else {
                uint16_t id=e->weapon?e->weapon:cdz_pick_loot(g,e->aux==CDZ_ENTITY_SOLDIER_INFECTED?1:0);
                cdz_loot_spawn(g,cdz_make_item(id,1,60),e->x,e->y,0);
                if(e->weapon){const CdzItemDef *d=cdz_item_def(e->weapon);
    if(d)cdz_loot_spawn(g,cdz_make_item(d->ammo,e->ammo?e->ammo:3,100),e->x,e->y,0);
    }
            }
            e->flags|=CDZ_EF_LOOTED;
    cdz_event(g,CDZ_EVENT_HARVESTED,0,1);
    return CDZ_OK;
        }
        if(e->type==CDZ_ENTITY_NEUTRAL||e->type==CDZ_ENTITY_FRIENDLY)return talk(g,e);
        if(e->type>=CDZ_ENTITY_CAR) {
            if(e->health<700) {if(!cdz_take(g,CDZ_ITEM_TOOLBOX,1))return CDZ_ERR_MISSING;
    e->health=1500;
    }
            if(!e->aux){if(!cdz_take(g,CDZ_ITEM_GASOLINE,1))return CDZ_ERR_MISSING;
    e->aux=100;
    }
            g->vehicle=(uint8_t)i;
    p->x=e->x;
    p->y=e->y;
            cdz_event(g,CDZ_EVENT_USED,CDZ_ITEM_GASOLINE,e->aux);
    return CDZ_OK;
        }
    }
    for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(g->structures[i].type&&
        cdz_distance(p->x,p->y,CDZ_CENTER(g->structures[i].x),CDZ_CENTER(g->structures[i].y))<CDZ_INTERACT_RANGE) {
        CdzStructure *s=&g->structures[i];
        if(s->type==CDZ_STRUCT_FARM&&!s->timer) {
            CdzItem item=cdz_make_item(s->item,(uint8_t)(CDZ_HAS_PERK(g,CDZ_PERK_AGRONOMIST)?4:3),100);
            r=cdz_give(g,item);
    if(r!=CDZ_OK)return r;
    s->timer=240;
            cdz_event(g,CDZ_EVENT_HARVESTED,s->item,item.quantity);
    return CDZ_OK;
        }
        if(s->type==CDZ_STRUCT_CAMPFIRE) {
            if(!s->flags){if(!cdz_take(g,CDZ_ITEM_MATCHES,1))return CDZ_ERR_MISSING;
    s->flags=1;
    s->timer=300;
    }
            else if(cdz_take(g,CDZ_ITEM_WOOD,1))s->timer=(uint16_t)(s->timer+180);
            cdz_event(g,CDZ_EVENT_USED,CDZ_ITEM_CAMPFIRE_KIT,s->timer);
    return CDZ_OK;
        }
        if(s->type==CDZ_STRUCT_BEAR_TRAP&&!s->health){s->health=100;
    return CDZ_OK;
    }
    }
    x=p->x>>CDZ_TILE_SHIFT;
    y=p->y>>CDZ_TILE_SHIFT;
    for(dy=-2;dy<=2;dy++)for(dx=-2;dx<=2;dx++) {
        int tx=x+dx,ty=y+dy;
    uint8_t t=cdz_tile(g,tx,ty);
    unsigned idx=CDZ_CELL_INDEX(tx,ty);
        if(t==CDZ_TILE_BOAT)return cdz_travel(g);
        if(t==CDZ_TILE_WELL) {
            p->water=1000;
    for(i=0;i<CDZ_INVENTORY_CAP;i++)if(p->inventory[i].id==CDZ_ITEM_WATER_BOTTLE||p->inventory[i].id==CDZ_ITEM_CANTEEN)p->inventory[i].loaded=100;
            cdz_event(g,CDZ_EVENT_DRANK,0,0);
    return CDZ_OK;
        }
        if(t==CDZ_TILE_BUNKER) {
            if(g->bunker){p->x=g->bunker_return_x;
    p->y=g->bunker_return_y;
    g->bunker=0;
    }
            else {
                g->bunker_return_x=p->x;
    g->bunker_return_y=p->y;
    g->bunker=1;
    p->x=35*256+128;
    p->y=5*256+128;
                if(!CDZ_BIT_GET(g->looted,idx)) {
                    CDZ_BIT_SET(g->looted,idx);
                    for(i=0;i<5;i++)cdz_spawn(g,CDZ_ENTITY_SOLDIER_INFECTED,(uint16_t)((39+i*3)*256+128),4*256+128);
                }
            }
            cdz_reveal(g);
    return CDZ_OK;
        }
        if(t==CDZ_TILE_TREE &&(cdz_has_tool(g,CDZ_ITEM_HATCHET)||cdz_has_tool(g,CDZ_ITEM_FIRE_AXE))) {
            if(g->loot_count>CDZ_LOOT_CAP-2)return CDZ_ERR_FULL;
            g->tiles[idx]=CDZ_TILE_FOREST;
            cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_WOOD,1,100),CDZ_CENTER(tx),CDZ_CENTER(ty),0);
            cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_STICKS,2,100),CDZ_CENTER(tx),CDZ_CENTER(ty),0);
            cdz_event(g,CDZ_EVENT_CHOPPED,CDZ_ITEM_WOOD,1);
    return CDZ_OK;
        }
        if(t==CDZ_TILE_BERRY&&!CDZ_BIT_GET(g->looted,idx)) {
            uint16_t berries[]={CDZ_ITEM_CRANBERRY,CDZ_ITEM_CLOUDBERRY,CDZ_ITEM_BILBERRY};
            CdzItem item=cdz_make_item(berries[cdz_random(g,3)],(uint8_t)(CDZ_HAS_PERK(g,CDZ_PERK_AGRONOMIST)?3:1),100);
            r=cdz_give(g,item);
    if(r!=CDZ_OK)return r;
    CDZ_BIT_SET(g->looted,idx);
            cdz_event(g,CDZ_EVENT_HARVESTED,item.id,item.quantity);
    return CDZ_OK;
        }
        if((t==CDZ_TILE_CAR||t==CDZ_TILE_WRECK)&&!CDZ_BIT_GET(g->looted,idx)) {
            uint16_t id=cdz_pick_loot(g,t==CDZ_TILE_WRECK?1:0);
            if(!cdz_loot_spawn(g,cdz_make_item(id,1,(uint8_t)(40+cdz_random(g,61))),p->x,p->y,0))return CDZ_ERR_FULL;
            CDZ_BIT_SET(g->looted,idx);
            if(t==CDZ_TILE_WRECK)++g->crashes_seen;
            if(CDZ_HAS_PERK(g,CDZ_PERK_TRUNK_DIGGER))cdz_loot_spawn(g,cdz_make_item(cdz_pick_loot(g,0),1,75),p->x,p->y,0);
            cdz_event(g,CDZ_EVENT_HARVESTED,id,1);
    return CDZ_OK;
        }
    }
    cdz_event(g,CDZ_EVENT_NO_TARGET,0,0);
    return CDZ_ERR_RANGE;
}

CdzResult cdz_interact(CdzGame *g) {
    if(!g)return CDZ_ERR_ARGUMENT;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    return cdz_interact_now(g,1);
}
