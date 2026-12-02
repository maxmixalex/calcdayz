#include "internal.h"

void cdz_event(CdzGame *g,CdzEvent event,uint16_t item,uint16_t value) {
    g->event=(uint8_t)event;
    g->event_item=item;
    g->event_value=value;
    ++g->event_serial;
}
uint8_t cdz_inventory_capacity(const CdzGame *g) {
    unsigned i,n=0;
    if(!g)return 0;
    for(i=0;i<5;i++) {
        const CdzItemDef *d=cdz_item_def(g->player.equipment[i].id);
        if(d && g->player.equipment[i].condition)n+=d->capacity;
    }
    if(n<2)n=2;
    return(uint8_t)(n>CDZ_INVENTORY_CAP?CDZ_INVENTORY_CAP:n);
}
uint16_t cdz_inventory_count(const CdzGame *g,uint16_t id) {
    unsigned i,n=0;
    if(!g||!id)return 0;
    for(i=0;i<CDZ_INVENTORY_CAP;i++)if(g->player.inventory[i].id==id)n+=g->player.inventory[i].quantity;
    return(uint16_t)n;
}
void cdz_compact_inventory(CdzGame *g) {
    unsigned i,j=0;
    for(i=0;i<CDZ_INVENTORY_CAP;i++)if(g->player.inventory[i].id&&g->player.inventory[i].quantity) {
        if(i!=j)g->player.inventory[j]=g->player.inventory[i];
    ++j;
    }
    while(j<CDZ_INVENTORY_CAP)memset(&g->player.inventory[j++],0,sizeof(CdzItem));
}
CdzResult cdz_give(CdzGame *g,CdzItem item) {
    const CdzItemDef *d=cdz_item_def(item.id);
    unsigned i,n,room=0,qty=item.quantity;
    if(!g||!d||!item.id||!qty||item.condition>100)return CDZ_ERR_ARGUMENT;
    n=cdz_inventory_capacity(g);
    for(i=0;i<n;i++) {
        CdzItem *p=&g->player.inventory[i];
        if(!p->id)room+=d->stack?d->stack:1;
        else if(p->id==item.id&&d->stack>1&&p->condition==item.condition)room+=d->stack-p->quantity;
    }
    if(room<qty){cdz_event(g,CDZ_EVENT_FULL,item.id,0);
    return CDZ_ERR_FULL;
    }
    for(i=0;i<n&&qty;i++) {
        CdzItem *p=&g->player.inventory[i];
        if(p->id==item.id&&d->stack>1&&p->condition==item.condition) {
            unsigned add=d->stack-p->quantity;
    if(add>qty)add=qty;
    p->quantity+=(uint8_t)add;
    qty-=add;
        }
    }
    for(i=0;i<n&&qty;i++)if(!g->player.inventory[i].id) {
        unsigned add=qty>d->stack?d->stack:qty;
        g->player.inventory[i]=item;
    g->player.inventory[i].quantity=(uint8_t)add;
    qty-=add;
    }
    return CDZ_OK;
}
int cdz_take(CdzGame *g,uint16_t id,uint8_t qty) {
    unsigned i;
    if(cdz_inventory_count(g,id)<qty)return 0;
    for(i=0;i<CDZ_INVENTORY_CAP&&qty;i++)if(g->player.inventory[i].id==id) {
        unsigned n=g->player.inventory[i].quantity;
    if(n>qty)n=qty;
        g->player.inventory[i].quantity-=(uint8_t)n;
    qty-=(uint8_t)n;
    }
    cdz_compact_inventory(g);
    return 1;
}
int cdz_has_tool(const CdzGame *g,uint16_t id) {
    unsigned i;
    if(cdz_inventory_count(g,id))return 1;
    for(i=0;i<CDZ_EQUIP_COUNT;i++)if(g->player.equipment[i].id==id&&g->player.equipment[i].condition)return 1;
    return 0;
}
void cdz_check_capacity(CdzGame *g) {
    unsigned i,n=cdz_inventory_capacity(g);
    for(i=n;i<CDZ_INVENTORY_CAP;i++)if(g->player.inventory[i].id) {
        if(cdz_loot_spawn(g,g->player.inventory[i],g->player.x,g->player.y,1))
            memset(&g->player.inventory[i],0,sizeof(CdzItem));
    }
    cdz_compact_inventory(g);
}
CdzResult cdz_equip(CdzGame *g,uint8_t slot) {
    CdzItem tmp;
    const CdzItemDef *d;
    if(!g||slot>=CDZ_INVENTORY_CAP)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    d=cdz_item_def(g->player.inventory[slot].id);
    if(!d||d->equip>=CDZ_EQUIP_COUNT)return CDZ_ERR_ARGUMENT;
    tmp=g->player.equipment[d->equip];
    g->player.equipment[d->equip]=g->player.inventory[slot];
    g->player.inventory[slot]=tmp;
    cdz_compact_inventory(g);
    cdz_check_capacity(g);
    g->player.reload_ticks=0;
    if(d->equip==CDZ_EQUIP_GUN||d->equip==CDZ_EQUIP_SIDEARM)g->player.active_weapon=d->equip;
    cdz_event(g,CDZ_EVENT_EQUIPPED,d->id,0);
    cdz_check_unlocks(g);
    return CDZ_OK;
}
CdzResult cdz_unequip(CdzGame *g,CdzEquip slot) {
    CdzItem item;
    CdzResult r;
    if(!g||(unsigned)slot>=CDZ_EQUIP_COUNT)return CDZ_ERR_ARGUMENT;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    item=g->player.equipment[slot];
    if(!item.id)return CDZ_ERR_MISSING;
    memset(&g->player.equipment[slot],0,sizeof(CdzItem));
    r=cdz_give(g,item);
    if(r!=CDZ_OK){g->player.equipment[slot]=item;
    return r;
    }
    cdz_check_capacity(g);
    return CDZ_OK;
}
CdzResult cdz_drop(CdzGame *g,uint8_t slot,uint8_t qty) {
    CdzItem item;
    unsigned i;
    uint8_t flags=1;
    if(!g||slot>=CDZ_INVENTORY_CAP||!qty)return CDZ_ERR_ARGUMENT;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    item=g->player.inventory[slot];
    if(!item.id||qty>item.quantity)return CDZ_ERR_MISSING;
    for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(g->structures[i].type==CDZ_STRUCT_TENT&&
        cdz_distance(g->player.x,g->player.y,CDZ_CENTER(g->structures[i].x),
            CDZ_CENTER(g->structures[i].y))<CDZ_SOURCE_PX(70))flags|=2;
    item.quantity=qty;
    if(!cdz_loot_spawn(g,item,g->player.x,g->player.y,flags))return CDZ_ERR_FULL;
    g->player.inventory[slot].quantity-=qty;
    cdz_compact_inventory(g);
    return CDZ_OK;
}
static uint16_t add_stat(uint16_t v,int n){int r=(int)v+n;
    return(uint16_t)(r<0?0:r>1000?1000:r);
    }
static int near_tile(const CdzGame *g,uint8_t tile) {
    int x=g->player.x>>CDZ_TILE_SHIFT,y=g->player.y>>CDZ_TILE_SHIFT,dx,dy;
    for(dy=-2;dy<=2;dy++)for(dx=-2;dx<=2;dx++)if(cdz_tile(g,x+dx,y+dy)==tile)return 1;
    return 0;
}
int cdz_near_fire(const CdzGame *g) {
    unsigned i;
    for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(g->structures[i].type==CDZ_STRUCT_CAMPFIRE&&g->structures[i].flags&&
        cdz_distance(g->player.x,g->player.y,CDZ_CENTER(g->structures[i].x),
        CDZ_CENTER(g->structures[i].y))<CDZ_SOURCE_PX(50))return 1;
    return 0;
}
int cdz_deploy(CdzGame *g,uint8_t type,uint16_t item,uint16_t timer) {
    unsigned i;
    for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(!g->structures[i].type){
        CdzStructure *s=&g->structures[i];
    memset(s,0,sizeof(*s));
    s->type=type;
        s->x=(uint16_t)(g->player.x>>CDZ_TILE_SHIFT);
    s->y=(uint16_t)(g->player.y>>CDZ_TILE_SHIFT);
        s->health=100;
    s->item=item;
    s->timer=timer;
    s->quantity=1;
        s->flags=(type==CDZ_STRUCT_FLARE);
    ++g->structure_count;
    return 1;
    }return 0;
}
static void consume_slot(CdzGame *g,uint8_t slot) {
    if(g->player.inventory[slot].quantity)--g->player.inventory[slot].quantity;
    cdz_compact_inventory(g);
}
static CdzResult use_knife(CdzGame *g) {
    unsigned i;
        for(i=0;i<CDZ_INVENTORY_CAP;i++)if(g->player.inventory[i].id>=CDZ_ITEM_HERRING&&g->player.inventory[i].id<=CDZ_ITEM_PERCH) {
            uint16_t fish=g->player.inventory[i].id,fillet=fish==CDZ_ITEM_SALMON?CDZ_ITEM_BIG_FILLET:CDZ_ITEM_SMALL_FILLET;
            CdzPlayer backup=g->player;cdz_take(g,fish,1);
            if(cdz_give(g,cdz_make_item(fillet,1,100))!=CDZ_OK){g->player=backup;return CDZ_ERR_FULL;}
            cdz_event(g,CDZ_EVENT_HARVESTED,fillet,1);return CDZ_OK;
        }
        return cdz_interact_now(g,0);
 }
static CdzResult use_item(CdzGame *g,uint8_t slot) {
    CdzItem *item;
    const CdzItemDef *d;
    CdzPlayer *p;
    uint16_t id;
    unsigned i;
    int consume=1;
    if(!g||slot>=CDZ_INVENTORY_CAP)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    p=&g->player;
    item=&p->inventory[slot];
    id=item->id;
    d=cdz_item_def(id);
    if(!d||!id)return CDZ_ERR_MISSING;
    if(d->equip<CDZ_EQUIP_COUNT&&!(id>=CDZ_ITEM_HUNTER_KNIFE&&id<=CDZ_ITEM_BUTCHER_KNIFE))return cdz_equip(g,slot);
    if(d->flags&CDZ_IF_AMMO)return cdz_reload(g);
    if(d->flags&(CDZ_IF_FOOD|CDZ_IF_DRINK)) {
        if(id==CDZ_ITEM_RAW_STEAK||id==CDZ_ITEM_RABBIT_MEAT) {
            if(!cdz_near_fire(g)&&cdz_random(g,100)<25){p->status|=CDZ_STATUS_SICK;
    p->illness=600;
    }
        }
        if(id==CDZ_ITEM_WATER_BOTTLE||id==CDZ_ITEM_CANTEEN) {
            if(!item->loaded) {
                if(!near_tile(g,CDZ_TILE_WELL))return CDZ_ERR_RANGE;
                item->loaded=100;
            }
            item->loaded=(uint8_t)(item->loaded>=25?item->loaded-25:0);
    consume=0;
        }
        p->food=add_stat(p->food,d->food*10);
        p->water=add_stat(p->water,id==CDZ_ITEM_WATER_BOTTLE?125:id==CDZ_ITEM_CANTEEN?250:d->water*10);
        if(id==CDZ_ITEM_COOKED_STEAK||id==CDZ_ITEM_SMALL_FILLET||id==CDZ_ITEM_BIG_FILLET)p->blood=add_stat(p->blood,150);
        if(id==CDZ_ITEM_COOKED_RABBIT)p->blood=add_stat(p->blood,300);
        if(id==CDZ_ITEM_WHISKEY)p->warmth=add_stat(p->warmth,400);
        if(id==CDZ_ITEM_ENERGY_DRINK)p->energy_ticks=200;
        if(id==CDZ_ITEM_NUKO){p->water=1000;p->vitamin_ticks=1200;cdz_add_xp(g,50);}

    } else switch(id) {
    case CDZ_ITEM_BANDAGE:case CDZ_ITEM_RAGS:
        if(p->bleeding){p->bleeding=0;
    p->status&=(uint16_t)~CDZ_STATUS_BLEEDING;
    ++g->bandages_used;
    }
        break;
    case CDZ_ITEM_BLOOD_BAG:p->blood=add_stat(p->blood,500);
    break;
    case CDZ_ITEM_SALINE:p->blood=add_stat(p->blood,250);
    break;
    case CDZ_ITEM_TETRACYCLINE:p->illness=0;
    p->status&=(uint16_t)~CDZ_STATUS_SICK;
    break;
    case CDZ_ITEM_VITAMINS:p->vitamin_ticks=1200;
    break;
    case CDZ_ITEM_MORPHINE:p->pain=0;
    p->status&=(uint16_t)~CDZ_STATUS_FRACTURE;
    break;
    case CDZ_ITEM_HEATPACK:
    p->warmth=add_stat(p->warmth,250);
    break;
    case CDZ_ITEM_BATTERY: {
        CdzItem *device=NULL;
        if((p->equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_NVG||p->equipment[CDZ_EQUIP_HEAD].id==CDZ_ITEM_HEADLAMP)&&!p->equipment[CDZ_EQUIP_HEAD].loaded)device=&p->equipment[CDZ_EQUIP_HEAD];
        for(i=0;!device&&i<CDZ_INVENTORY_CAP;i++)if(p->inventory[i].id==CDZ_ITEM_RADIO&&!p->inventory[i].loaded)device=&p->inventory[i];
        if(!device)return CDZ_ERR_MISSING;
        device->loaded=100;if(device->id!=CDZ_ITEM_RADIO)device->attachment=1;break;
    }
    case CDZ_ITEM_SEWING_KIT:case CDZ_ITEM_DUCT_TAPE:case CDZ_ITEM_CLEANING_KIT: {
        unsigned best=CDZ_EQUIP_COUNT;
    uint8_t cond=100;
        for(i=0;i<CDZ_EQUIP_COUNT;i++)if(p->equipment[i].id && p->equipment[i].condition<cond &&
            (id==CDZ_ITEM_DUCT_TAPE||(id==CDZ_ITEM_CLEANING_KIT?(i==CDZ_EQUIP_GUN||i==CDZ_EQUIP_SIDEARM):i<5))) {best=i;
    cond=p->equipment[i].condition;
    }
        if(best==CDZ_EQUIP_COUNT)return CDZ_ERR_MISSING;
        p->equipment[best].condition=(uint8_t)(cond>(id==CDZ_ITEM_CLEANING_KIT?75:60)?100:cond+(id==CDZ_ITEM_CLEANING_KIT?25:40));
    break;
    }
    case CDZ_ITEM_CAMPFIRE_KIT:
        if(!cdz_deploy(g,CDZ_STRUCT_CAMPFIRE,0,300))return CDZ_ERR_FULL;
    break;
    case CDZ_ITEM_MATCHES: {
        int found=0;
        for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(g->structures[i].type==CDZ_STRUCT_CAMPFIRE&&
            cdz_distance(p->x,p->y,CDZ_CENTER(g->structures[i].x),CDZ_CENTER(g->structures[i].y))<CDZ_INTERACT_RANGE){g->structures[i].flags=1;
    g->structures[i].timer=300;
    found=1;
    }
        if(!found)return CDZ_ERR_RANGE;
    break;
    }
    case CDZ_ITEM_TENT:if(!cdz_deploy(g,CDZ_STRUCT_TENT,0,0))return CDZ_ERR_FULL;
    break;
    case CDZ_ITEM_FLARE:if(!cdz_deploy(g,CDZ_STRUCT_FLARE,0,180))return CDZ_ERR_FULL;
    break;
    case CDZ_ITEM_BEAR_TRAP:if(!cdz_deploy(g,CDZ_STRUCT_BEAR_TRAP,0,0))return CDZ_ERR_FULL;
    break;
    case CDZ_ITEM_LANDMINE:case CDZ_ITEM_CLAYMORE:if(!cdz_deploy(g,CDZ_STRUCT_LANDMINE,id,3))return CDZ_ERR_FULL;
    break;
    case CDZ_ITEM_BARBED_WIRE:if(!cdz_deploy(g,CDZ_STRUCT_WIRE,0,0))return CDZ_ERR_FULL;
    break;
    case CDZ_ITEM_TOMATO_SEEDS:case CDZ_ITEM_PEPPER_SEEDS:case CDZ_ITEM_ZUCCHINI_SEEDS:
        if(!cdz_has_tool(g,CDZ_ITEM_SHOVEL)&&!cdz_has_tool(g,CDZ_ITEM_PITCHFORK)&&!cdz_has_tool(g,CDZ_ITEM_PICKAXE))return CDZ_ERR_MISSING;
        if(!cdz_deploy(g,CDZ_STRUCT_FARM,id==CDZ_ITEM_TOMATO_SEEDS?CDZ_ITEM_TOMATO:id==CDZ_ITEM_PEPPER_SEEDS?CDZ_ITEM_PEPPER:CDZ_ITEM_ZUCCHINI,240))return CDZ_ERR_FULL;
        cdz_event(g,CDZ_EVENT_PLANTED,id,0);
    break;
    case CDZ_ITEM_GRENADE:case CDZ_ITEM_MOLOTOV: {
        static const int8_t dx[8]={0,1,1,1,0,-1,-1,-1},dy[8]={-1,-1,0,1,1,1,0,-1};
        int tx=p->x+dx[p->facing]*768,ty=p->y+dy[p->facing]*768;
        if(tx<0||tx>=32768||ty<0||ty>=32768)return CDZ_ERR_RANGE;
        for(i=0;i<CDZ_ENTITY_CAP;i++)if(g->entities[i].type&&cdz_distance((uint16_t)tx,(uint16_t)ty,g->entities[i].x,g->entities[i].y)<768)
            cdz_entity_damage(g,(uint8_t)i,id==CDZ_ITEM_GRENADE?1800:1000,1);
        if(cdz_distance(p->x,p->y,(uint16_t)tx,(uint16_t)ty)<500)cdz_player_damage(g,500,CDZ_DEATH_EXPLOSION,1);
        break;
    }
    case CDZ_ITEM_HACKSAW:
        if(cdz_has_tool(g,CDZ_ITEM_IZH))return cdz_craft(g,CDZ_RECIPE_SAWED_IZH);
        return cdz_craft(g,CDZ_RECIPE_SAWED_MOSIN);
    case CDZ_ITEM_SPINNING_ROD:case CDZ_ITEM_FISHING_ROD:
        if(!near_tile(g,CDZ_TILE_WATER))return CDZ_ERR_RANGE;
        if(cdz_give(g,cdz_make_item((uint16_t)(CDZ_ITEM_HERRING+cdz_random(g,4)),1,100))!=CDZ_OK)return CDZ_ERR_FULL;
        item->condition=item->condition>2?(uint8_t)(item->condition-2):0;
    consume=0;
    break;
    case CDZ_ITEM_HUNTER_KNIFE:case CDZ_ITEM_ARMY_KNIFE:case CDZ_ITEM_BUTCHER_KNIFE:
        return use_knife(g);
    case CDZ_ITEM_RDS:case CDZ_ITEM_PU:case CDZ_ITEM_PSO:case CDZ_ITEM_ACOG:case CDZ_ITEM_LONG_SCOPE:
    case CDZ_ITEM_SILENCER545:case CDZ_ITEM_SILENCER556:case CDZ_ITEM_BANDOLIER:case CDZ_ITEM_MAGPULL:case CDZ_ITEM_CHOKE: {
        static const uint16_t attachments[]={76,77,78,79,80,81,83,89,90,98};
        CdzItem *gun=&p->equipment[p->active_weapon];
        const CdzAttachmentDef *ad=cdz_attachment_def(id);uint16_t old=0;
        if(!ad||!cdz_attachment_allowed(gun->id,id))return CDZ_ERR_ARGUMENT;
        if((gun->attachment&ad->mask)==ad->value)return CDZ_ERR_ARGUMENT;
        for(i=0;i<sizeof(attachments)/sizeof(attachments[0]);i++) {
            const CdzAttachmentDef *other=cdz_attachment_def(attachments[i]);
            if(other->mask==ad->mask&&(gun->attachment&ad->mask)==other->value){old=other->id;break;}
        }
        consume_slot(g,slot);consume=0;
        gun->attachment=(uint8_t)((gun->attachment&~ad->mask)|ad->value);
        if(old)(void)cdz_give(g,cdz_make_item(old,1,100));
        break;
    }
    case CDZ_ITEM_RADIO:
        if(item->loaded<10)return CDZ_ERR_MISSING;
        item->loaded-=10;
        for(i=0;i<CDZ_COARSE_CELLS;i++)if(g->tiles[i]==CDZ_TILE_WRECK) {
            uint16_t x=(uint16_t)((i%128u)*256u+128u),y=(uint16_t)((i/128u)*256u+128u);
            if(cdz_distance(p->x,p->y,x,y)<=CDZ_SOURCE_PX(5000))CDZ_BIT_SET(g->explored,i);
        }
        consume=0;break;
    case CDZ_ITEM_TOOLBOX:case CDZ_ITEM_GASOLINE:return cdz_interact(g);
    case CDZ_ITEM_CASE:
        if(g->quest==2){g->quest=0;
    p->karma-=20;
    }
        consume_slot(g,slot);
        cdz_give(g,cdz_make_item(cdz_pick_loot(g,1),1,100));
    cdz_give(g,cdz_make_item(CDZ_ITEM_BEANS,1,100));
    return CDZ_OK;
    default:return CDZ_ERR_ARGUMENT;
    }
    if(consume)consume_slot(g,slot);
    cdz_event(g,CDZ_EVENT_USED,id,0);
    cdz_check_unlocks(g);
    return CDZ_OK;
}
static CdzResult craft_execute(CdzGame *g,CdzRecipe recipe,int dry_run) {
    const CdzRecipeDef *base=cdz_recipe_def(recipe);
    CdzRecipeDef d;CdzPlayer backup;CdzResult r;CdzItem result;
    int a_equipped=-1;unsigned i;
    int tool=recipe==CDZ_RECIPE_SAWED_IZH||recipe==CDZ_RECIPE_SAWED_MOSIN||recipe==CDZ_RECIPE_ARROWS;
    if(!g||!base)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    d=*base;
    if(recipe==CDZ_RECIPE_ARROWS) {
        if(cdz_has_tool(g,CDZ_ITEM_HUNTER_KNIFE))d.b=CDZ_ITEM_HUNTER_KNIFE;
        else if(cdz_has_tool(g,CDZ_ITEM_ARMY_KNIFE))d.b=CDZ_ITEM_ARMY_KNIFE;
        else d.b=CDZ_ITEM_BUTCHER_KNIFE;
    }
    if(recipe==CDZ_RECIPE_FIREPLACE) {
        if(cdz_inventory_count(g,CDZ_ITEM_RAGS))d.b=CDZ_ITEM_RAGS;
        else if(cdz_inventory_count(g,CDZ_ITEM_PAPER))d.b=CDZ_ITEM_PAPER;
        else d.b=CDZ_ITEM_STICKS;
    }
    if((recipe==CDZ_RECIPE_COOK_STEAK||recipe==CDZ_RECIPE_COOK_RABBIT)&&!cdz_near_fire(g))return CDZ_ERR_RANGE;
    if(recipe==CDZ_RECIPE_RAGS) {
        d.a=0;
        for(i=0;i<CDZ_INVENTORY_CAP;i++) {
            const CdzItemDef *id=cdz_item_def(g->player.inventory[i].id);
            if(id&&id->equip==CDZ_EQUIP_SHIRT){d.a=id->id;break;}
        }
        if(!d.a)d.a=g->player.equipment[CDZ_EQUIP_SHIRT].id;
    }
    if(cdz_inventory_count(g,d.a)<d.a_count&&d.a_count==1) {
        for(i=0;i<CDZ_EQUIP_COUNT;i++)if(g->player.equipment[i].id==d.a){a_equipped=(int)i;break;}
    }
    if(!d.a||(a_equipped<0&&cdz_inventory_count(g,d.a)<d.a_count)||
       (d.b_count&&(tool?!cdz_has_tool(g,d.b):cdz_inventory_count(g,d.b)<d.b_count))) {
        cdz_event(g,CDZ_EVENT_NO_MATERIALS,d.result,0);return CDZ_ERR_MISSING;
    }
    if(dry_run)return CDZ_OK;
    backup=g->player;result=cdz_make_item(d.result,d.result_count,100);
    if(recipe==CDZ_RECIPE_SAWED_IZH||recipe==CDZ_RECIPE_SAWED_MOSIN) {
        CdzItem original;
        memset(&original,0,sizeof(original));
        if(a_equipped>=0)original=g->player.equipment[a_equipped];
        else for(i=0;i<CDZ_INVENTORY_CAP;i++)if(g->player.inventory[i].id==d.a){original=g->player.inventory[i];break;}
        result.condition=original.condition;
        {const CdzItemDef *rd=cdz_item_def(d.result);result.loaded=(uint8_t)(original.loaded>rd->capacity?rd->capacity:original.loaded);}
    }
    if(a_equipped>=0)memset(&g->player.equipment[a_equipped],0,sizeof(CdzItem));
    else cdz_take(g,d.a,d.a_count);
    if(d.b_count&&!tool)cdz_take(g,d.b,d.b_count);
    if(recipe==CDZ_RECIPE_FENCE)r=cdz_deploy(g,CDZ_STRUCT_FENCE,0,0)?CDZ_OK:CDZ_ERR_FULL;
    else r=cdz_give(g,result);
    if(r!=CDZ_OK){g->player=backup;return r;}
    cdz_check_capacity(g);cdz_event(g,CDZ_EVENT_CRAFTED,d.result,d.result_count);return CDZ_OK;
}

CdzResult cdz_craft(CdzGame *g,CdzRecipe recipe) {
    CdzResult result=craft_execute(g,recipe,1);uint16_t duration=100;
    const CdzRecipeDef *d=cdz_recipe_def(recipe);
    if(result!=CDZ_OK)return result;
    if(recipe==CDZ_RECIPE_FENCE)return craft_execute(g,recipe,0);
    if(recipe==CDZ_RECIPE_FIREPLACE)duration=60;
    if(recipe==CDZ_RECIPE_FISHING_ROD)duration=80;
    if(recipe==CDZ_RECIPE_SAWED_IZH||recipe==CDZ_RECIPE_SAWED_MOSIN)duration=40;
    if(recipe==CDZ_RECIPE_RAGS)duration=2;
    if(recipe==CDZ_RECIPE_COOK_STEAK||recipe==CDZ_RECIPE_COOK_RABBIT)duration=60;
    g->player.action_ticks=g->player.action_total=duration;
    g->player.action_id=(uint16_t)(0x8000u|(unsigned)recipe);g->player.action_slot=0;
    cdz_event(g,CDZ_EVENT_USING,d->result,duration);return CDZ_OK;
}

CdzResult cdz_use(CdzGame *g,uint8_t slot) {
    CdzItem *it;const CdzItemDef *d;uint16_t duration=0;
    if(!g||slot>=CDZ_INVENTORY_CAP)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    it=&g->player.inventory[slot];d=cdz_item_def(it->id);
    if(!d)return CDZ_ERR_MISSING;
    if(d->flags&(CDZ_IF_FOOD|CDZ_IF_DRINK))duration=40;
    switch(it->id) {
    case CDZ_ITEM_BANDAGE:case CDZ_ITEM_TETRACYCLINE:case CDZ_ITEM_MATCHES:case CDZ_ITEM_HEATPACK:
    case CDZ_ITEM_HUNTER_KNIFE:case CDZ_ITEM_ARMY_KNIFE:case CDZ_ITEM_BUTCHER_KNIFE:
    case CDZ_ITEM_COOKED_STEAK:case CDZ_ITEM_SMALL_FILLET:case CDZ_ITEM_BIG_FILLET:duration=60;break;
    case CDZ_ITEM_RAGS:case CDZ_ITEM_CLEANING_KIT:duration=100;break;
    case CDZ_ITEM_BLOOD_BAG:case CDZ_ITEM_SALINE:duration=120;break;
    case CDZ_ITEM_VITAMINS:duration=40;break;
    case CDZ_ITEM_SPINNING_ROD:case CDZ_ITEM_FISHING_ROD:duration=80;break;
    default:break;
    }
    if(!duration)return use_item(g,slot);
    g->player.action_ticks=g->player.action_total=duration;
    g->player.action_id=it->id;g->player.action_slot=slot;
    cdz_event(g,CDZ_EVENT_USING,it->id,duration);return CDZ_OK;
}
void cdz_finish_use(CdzGame *g) {
    uint8_t slot=g->player.action_slot;uint16_t id=g->player.action_id;
    g->player.action_ticks=g->player.action_total=g->player.action_id=0;
    g->player.action_slot=0;
    if(id&0x8000u) {
        CdzResult result=craft_execute(g,(CdzRecipe)(id&0x7fffu),0);
        if(result!=CDZ_OK)cdz_event(g,CDZ_EVENT_NO_MATERIALS,0,0);
    } else if(id&0x4000u) {
        if(slot<CDZ_EQUIP_COUNT&&g->player.equipment[slot].id==(id&0x3fffu))(void)use_knife(g);
    } else if(slot<CDZ_INVENTORY_CAP&&g->player.inventory[slot].id==id)(void)use_item(g,slot);
}

CdzResult cdz_eject(CdzGame *g,CdzEquip weapon) {
    CdzItem *gun;const CdzItemDef *d;CdzResult result;uint16_t ammo;
    if(!g||(weapon!=CDZ_EQUIP_GUN&&weapon!=CDZ_EQUIP_SIDEARM))return CDZ_ERR_ARGUMENT;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    gun=&g->player.equipment[weapon];d=cdz_item_def(gun->id);
    if(!d||!gun->loaded)return CDZ_ERR_MISSING;
    ammo=gun->id==CDZ_ITEM_BOW&&(gun->attachment&128)?CDZ_ITEM_COMPOSITE_ARROW:d->ammo;
    result=cdz_give(g,cdz_make_item(ammo,gun->loaded,100));
    if(result==CDZ_OK){gun->loaded=0;g->player.reload_ticks=0;}
    return result;
}
CdzResult cdz_detach(CdzGame *g,CdzEquip weapon,uint8_t attachment_slot) {
    static const uint16_t ids[]={76,77,78,79,80,81,83,89,90,98};
    static const uint8_t masks[]={7,24,96};CdzItem *gun;unsigned i;
    if(!g||(weapon!=CDZ_EQUIP_GUN&&weapon!=CDZ_EQUIP_SIDEARM)||attachment_slot>2)return CDZ_ERR_ARGUMENT;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    gun=&g->player.equipment[weapon];
    for(i=0;i<sizeof(ids)/sizeof(ids[0]);i++) {
        const CdzAttachmentDef *d=cdz_attachment_def(ids[i]);
        if(d->mask==masks[attachment_slot]&&(gun->attachment&d->mask)==d->value) {
            CdzResult result=cdz_give(g,cdz_make_item(d->id,1,100));
            if(result==CDZ_OK){gun->attachment&=(uint8_t)~d->mask;g->player.reload_ticks=0;}
            return result;
        }
    }
    return CDZ_ERR_MISSING;
}

CdzResult cdz_toggle_device(CdzGame *g) {
    CdzItem *head;
    if(!g)return CDZ_ERR_ARGUMENT;
    head=&g->player.equipment[CDZ_EQUIP_HEAD];
    if((head->id!=CDZ_ITEM_HEADLAMP&&head->id!=CDZ_ITEM_NVG)||!head->loaded)return CDZ_ERR_MISSING;
    head->attachment^=1;return CDZ_OK;
}

CdzResult cdz_use_equipped(CdzGame *g,CdzEquip slot) {
    uint16_t id;
    if(!g||(unsigned)slot>=CDZ_EQUIP_COUNT)return CDZ_ERR_ARGUMENT;
    if(g->mode==CDZ_DEAD)return CDZ_ERR_DEAD;
    if(g->player.action_ticks)return CDZ_ERR_BLOCKED;
    id=g->player.equipment[slot].id;
    if(id<CDZ_ITEM_HUNTER_KNIFE||id>CDZ_ITEM_BUTCHER_KNIFE)return CDZ_ERR_ARGUMENT;
    g->player.action_id=(uint16_t)(0x4000u|id);g->player.action_slot=(uint8_t)slot;
    g->player.action_ticks=g->player.action_total=60;
    cdz_event(g,CDZ_EVENT_USING,id,60);return CDZ_OK;
}
