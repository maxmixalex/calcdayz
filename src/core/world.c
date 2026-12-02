#include "internal.h"

uint32_t cdz_rng(CdzGame *g) {
    uint32_t x=g->rng;
    x^=x<<13;
     x^=x>>17;
     x^=x<<5;
    g->rng=x?x:0x6d2b79f5u;
    return g->rng;
}
uint16_t cdz_random(CdzGame *g,uint16_t limit) { return limit ? (uint16_t)((uint16_t)(cdz_rng(g)>>16)%limit):0;
     }
uint8_t cdz_tile(const CdzGame *g,int x,int y) {
    const CdzLocation *loc;unsigned i;uint8_t t;
    if(!g || x<0 || y<0 || x>=(int)CDZ_MAP_W || y>=(int)CDZ_MAP_H) return CDZ_TILE_WATER;
    loc=&g->locations[(unsigned)(y/32)*16u+(unsigned)(x/32)];
    for(i=loc->first;i<(unsigned)loc->first+loc->count && i<g->building_count;i++) {
        const CdzBuilding *b=&g->buildings[i];int bx=x-b->x,by=y-b->y;
        if(bx<0||by<0||bx>=b->w||by>=b->h)continue;
        if(by==b->h-1 && bx>=b->w/2-1 && bx<=b->w/2)return CDZ_TILE_DOOR;
        if(!by&&bx==b->w/3)return CDZ_TILE_WINDOW;
        if(!bx||!by||bx==b->w-1||by==b->h-1)return CDZ_TILE_WALL;
        if(b->type==CDZ_BUILDING_MILITARY)return CDZ_TILE_MILITARY;
        if(b->type==CDZ_BUILDING_HOSPITAL)return CDZ_TILE_HOSPITAL;
        if(b->type==CDZ_BUILDING_FARM)return CDZ_TILE_FARM;
        return CDZ_TILE_FLOOR;
    }
    t=g->tiles[CDZ_CELL_INDEX(x,y)];
    if(t==CDZ_TILE_TREE && ((x&3)!=1||(y&3)!=1))return CDZ_TILE_FOREST;
    if((t==CDZ_TILE_BERRY||t==CDZ_TILE_WELL||t==CDZ_TILE_BOAT||t==CDZ_TILE_BUNKER)&&
       ((x&3)!=2||(y&3)!=2))return t==CDZ_TILE_BOAT?CDZ_TILE_SAND:CDZ_TILE_GRASS;
    if((t==CDZ_TILE_CAR||t==CDZ_TILE_WRECK)&&(!(x&3)||!(y&3)||(y&3)==3))return CDZ_TILE_GRASS;
    return t;
}
int cdz_explored(const CdzGame *g,int x,int y) {
    if(!g||x<0||y<0||x>=512||y>=512)return 0;
    return (int)CDZ_BIT_GET(g->explored,CDZ_CELL_INDEX(x,y));
}
int cdz_walkable(const CdzGame *g,int x,int y) {
    uint8_t t=cdz_tile(g,x,y);
    return t!=CDZ_TILE_WATER && t!=CDZ_TILE_WALL && t!=CDZ_TILE_TREE &&
           t!=CDZ_TILE_ROCK && t!=CDZ_TILE_WINDOW && t!=CDZ_TILE_CAR && t!=CDZ_TILE_WRECK;
}
int cdz_position_free(const CdzGame *g,int x,int y) {
    const int r=24;
    return cdz_walkable(g,(int)((x-r)>>CDZ_TILE_SHIFT),(int)((y-r)>>CDZ_TILE_SHIFT)) &&
           cdz_walkable(g,(int)((x+r)>>CDZ_TILE_SHIFT),(int)((y-r)>>CDZ_TILE_SHIFT)) &&
           cdz_walkable(g,(int)((x-r)>>CDZ_TILE_SHIFT),(int)((y+r)>>CDZ_TILE_SHIFT)) &&
           cdz_walkable(g,(int)((x+r)>>CDZ_TILE_SHIFT),(int)((y+r)>>CDZ_TILE_SHIFT));
}
int cdz_nearest_free(const CdzGame *g,uint16_t *x,uint16_t *y) {
    int cx=*x>>CDZ_TILE_SHIFT,cy=*y>>CDZ_TILE_SHIFT,r,dx,dy;
    if(cdz_position_free(g,*x,*y))return 1;
    for(r=1;r<=8;r++)for(dy=-r;dy<=r;dy++)for(dx=-r;dx<=r;dx++) {
        int xx=cx+dx,yy=cy+dy;
        if(dx!= -r&&dx!=r&&dy!= -r&&dy!=r)continue;
        if(xx<1||yy<1||xx>=(int)CDZ_MAP_W-1||yy>=(int)CDZ_MAP_H-1)continue;
        if(cdz_position_free(g,CDZ_CENTER(xx),CDZ_CENTER(yy))) {
            *x=CDZ_CENTER(xx);*y=CDZ_CENTER(yy);return 1;
        }
    }
    return 0;
}
void cdz_move(CdzGame *g,uint16_t *x,uint16_t *y,int dx,int dy) {
    int nx=(int)*x+dx,ny=(int)*y+dy;
    if(cdz_position_free(g,nx,*y)) *x=(uint16_t)nx;
    if(cdz_position_free(g,*x,ny)) *y=(uint16_t)ny;
}
int cdz_distance(uint16_t ax,uint16_t ay,uint16_t bx,uint16_t by) {
    int dx=(int)ax-bx,dy=(int)ay-by;
    if(dx<0) dx=-dx;
    if(dy<0) dy=-dy;
    return (int)(dx>dy ? dx+dy/2:dy+dx/2);
}
int cdz_line_clear(const CdzGame *g,int x0,int y0,int x1,int y1) {
    int dx=x1-x0,dy=y1-y0,sx=dx<0?-1:1,sy=dy<0?-1:1,err,e2;
    if(dx<0)dx=-dx;
    if(dy<0)dy=-dy;
    err=dx-dy;
    for(;;) {
        uint8_t t=cdz_tile(g,x0,y0);
        if(t==CDZ_TILE_WALL || t==CDZ_TILE_TREE || t==CDZ_TILE_ROCK)return 0;
        if(x0==x1 && y0==y1)return 1;
        e2=err*2;
        if(e2>-dy){err-=dy;
    x0+=sx;
    }
        if(e2< dx){err+=dx;
    y0+=sy;
    }
    }
}
int cdz_visible(const CdzGame *g,int x,int y) {
    int d,range;
    if(!g || x<0||y<0||x>=512||y>=512)return 0;
    range=cdz_light(g)/16+3;
    d=cdz_distance(g->player.x,g->player.y,CDZ_CENTER(x),CDZ_CENTER(y));
    if(d>range*(int)CDZ_TILE_UNIT)return 0;
    return cdz_line_clear(g,g->player.x>>CDZ_TILE_SHIFT,g->player.y>>CDZ_TILE_SHIFT,x,y);
}
int cdz_entity_visible(const CdzGame *g,uint8_t index) {
    const CdzEntity *e;
    if(!g||index>=CDZ_ENTITY_CAP)return 0;
    e=&g->entities[index];
    return e->type&&cdz_visible(g,e->x>>CDZ_TILE_SHIFT,e->y>>CDZ_TILE_SHIFT);
}
int cdz_entity_spotted(const CdzGame *g,uint8_t index) {
    const CdzEntity *e;
    if(!g||index>=CDZ_ENTITY_CAP||!CDZ_HAS_PERK(g,CDZ_PERK_SCOUT))return 0;
    e=&g->entities[index];
    return e->type==CDZ_ENTITY_BANDIT&&cdz_distance(g->player.x,g->player.y,e->x,e->y)<CDZ_SOURCE_PX(1500);
}
void cdz_reveal(CdzGame *g) {
    int px=g->player.x>>CDZ_TILE_SHIFT,py=g->player.y>>CDZ_TILE_SHIFT,x,y,r=cdz_light(g)/16+3;
    for(y=py-r;y<=py+r;y++)for(x=px-r;x<=px+r;x++)
        if(x>=0&&y>=0&&x<512&&y<512&&
           cdz_distance(g->player.x,g->player.y,CDZ_CENTER(x),CDZ_CENTER(y))<=r*(int)CDZ_TILE_UNIT&&
           cdz_line_clear(g,px,py,x,y))CDZ_BIT_SET(g->explored,CDZ_CELL_INDEX(x,y));
}
uint8_t cdz_spawn(CdzGame *g,uint8_t type,uint16_t x,uint16_t y) {
    unsigned i;
    if(!type || type>=CDZ_ENTITY_COUNT || x>=32768u || y>=32768u)return CDZ_NO_ENTITY;
    for(i=0;i<CDZ_ENTITY_CAP;i++)if(!g->entities[i].type){
        CdzEntity *e=&g->entities[i];
        memset(e,0,sizeof(*e));
     e->type=type;
    e->x=e->home_x=x;
    e->y=e->home_y=y;
        e->health=type==CDZ_ENTITY_HEAVY_INFECTED?2200:type==CDZ_ENTITY_RABBIT?150:
                  type==CDZ_ENTITY_DEER?350:type>=CDZ_ENTITY_CAR?1500:1000;
        e->target=CDZ_NO_ENTITY;
    e->direction=(uint8_t)cdz_random(g,8);
        e->timer=(uint16_t)(20+cdz_random(g,80));
        if(type==CDZ_ENTITY_BANDIT || type==CDZ_ENTITY_FRIENDLY) {
            static const uint16_t guns[]={CDZ_ITEM_COLT,CDZ_ITEM_MOSIN,CDZ_ITEM_IZH,CDZ_ITEM_AK74,CDZ_ITEM_PM};
            e->weapon=guns[cdz_random(g,5)];
    e->ammo=30;
        }
        if(type>=CDZ_ENTITY_CAR)e->aux=0;
        ++g->entity_count;
    return(uint8_t)i;
    }
    return CDZ_NO_ENTITY;
}
CdzItem cdz_make_item(uint16_t id,uint8_t quantity,uint8_t condition) {
    CdzItem i;
    memset(&i,0,sizeof(i));
    i.id=id;
    i.quantity=quantity;
    i.condition=condition;
    if(id==CDZ_ITEM_WATER_BOTTLE||id==CDZ_ITEM_CANTEEN)i.loaded=100;
    return i;
}
int cdz_loot_spawn(CdzGame *g,CdzItem item,uint16_t x,uint16_t y,uint8_t flags) {
    unsigned i,free_slots=0,remaining=item.quantity;
    const CdzItemDef *d=cdz_item_def(item.id);
    if(!d || !item.id || !remaining || !d->stack || x>=32768u || y>=32768u)return 0;
    if(!cdz_nearest_free(g,&x,&y))return 0;
    for(i=0;i<CDZ_LOOT_CAP;i++)if(!g->loot[i].item.id)++free_slots;
    if(free_slots<(remaining+d->stack-1)/d->stack)return 0;
    if(d->flags&CDZ_IF_AMMO)item.condition=100;
    for(i=0;i<CDZ_LOOT_CAP&&remaining;i++)if(!g->loot[i].item.id) {
        CdzLoot *l=&g->loot[i];
        unsigned qty=remaining>d->stack?d->stack:remaining;
        memset(l,0,sizeof(*l));l->item=item;l->item.quantity=(uint8_t)qty;
        l->x=x;l->y=y;l->flags=flags;++g->loot_count;remaining-=qty;
    }
    return 1;
}
uint16_t cdz_pick_loot(CdzGame *g,uint8_t group) {
    static const uint16_t civilian[]={1,2,3,4,6,7,8,9,10,18,22,24,25,26,29,30,33,34,35,37,38,39,40,41,49,54,63,69,73,74,75,82,85,86,88,300,301,302,350,351,352,353,354,356,357,358,361,362,363,365,453,450,151,152,153,154,165,166,167,170,173,179,180,181,200,203,205,250,252,253,254,255,256,257,258,259,260,261,264,266};
    static const uint16_t military[]={11,12,13,14,15,16,17,19,21,28,36,43,45,46,53,55,56,57,59,62,69,70,75,76,77,78,79,80,81,83,89,90,98,99,100,101,102,155,156,157,158,159,160,161,162,168,169,174,175,176,177,178,182,183,184,185,186,187,251,263,265,267,303,304,355,360,400,401,402,403,404,405,451,452,456,457};
    static const uint16_t medical[]={18,18,19,26,28,29,34,35,45,46,305,359};
    static const uint16_t farm[]={4,5,31,32,37,38,40,41,42,44,47,48,50,51,52,57,60,68,71,82,87,201,202,204,206,207,208,306,364,163,164};
    static const uint16_t nato[]={11,12,17,18,19,21,28,35,36,55,59,75,76,79,81,89,90,98,151,152,155,158,162,169,170,173,175,177,179,251,263,265,303,355,400,401,402,403,404,451,452,456};
    static const uint16_t east[]={13,14,15,16,17,18,19,21,28,36,43,53,56,57,70,75,77,78,80,83,98,99,100,101,156,157,159,160,161,168,174,178,181,182,183,184,185,186,187,250,251,263,303,304,355,360,400,405,451,457};
    const uint16_t *a=civilian;
    size_t n=sizeof(civilian)/sizeof(civilian[0]);
    uint16_t id;
    if(group==1){a=military;
    n=sizeof(military)/sizeof(military[0]);
    }
    if(group==2){a=medical;
    n=sizeof(medical)/sizeof(medical[0]);
    }
    if(group==3){a=farm;
    n=sizeof(farm)/sizeof(farm[0]);
    }
    if(group==4){a=nato;n=sizeof(nato)/sizeof(nato[0]);}
    if(group==5){a=east;n=sizeof(east)/sizeof(east[0]);}
    id=a[cdz_random(g,(uint16_t)n)];
    if(id==CDZ_ITEM_VSS&&!(g->unlocks&(1UL<<16)))id=CDZ_ITEM_AK74;
    if(id==CDZ_ITEM_SV98&&!(g->unlocks&(1UL<<17)))id=CDZ_ITEM_MOSIN;
    if(id==CDZ_ITEM_MAC10&&!(g->unlocks&(1UL<<18)))id=CDZ_ITEM_UMP;
    if(id==CDZ_ITEM_SAIGA&&!(g->unlocks&(1UL<<19)))id=CDZ_ITEM_REMINGTON;
    if(id==CDZ_ITEM_AUG&&!(g->unlocks&(1UL<<20)))id=CDZ_ITEM_M4;
    return id;
}
static void put(CdzGame *g,int x,int y,uint8_t t){if(x>=0&&y>=0&&x<128&&y<128)g->tiles[y*128+x]=t;
    }
static void path(CdzGame *g,int x,int y,int xx,int yy) {
    while(x!=xx){put(g,x,y,CDZ_TILE_ROAD);
    x+=x<xx?1:-1;
    }
    while(y!=yy){put(g,x,y,CDZ_TILE_ROAD);
    y+=y<yy?1:-1;
    }
    put(g,x,y,CDZ_TILE_ROAD);
}
static void building(CdzGame *g,unsigned location,int x,int y,uint8_t type,uint8_t variant) {
    /* Source interior dimensions, quantized to the nearest 32-source-pixel
       collision cell. Roof overhang is rendered independently of this floor. */
    static const uint8_t houses[8][2]={{4,4},{5,4},{5,4},{6,4},{7,5},{7,5},{10,5},{7,5}};
    static const uint8_t sizes[CDZ_BUILDING_COUNT][2]={{4,4},{6,4},{16,7},{10,4},
        {7,4},{10,6},{12,7},{4,5},{9,9},{7,5},{17,5},{18,6}};
    int w=type==CDZ_BUILDING_CIVILIAN?houses[variant&7u][0]:sizes[type][0];
    int h=type==CDZ_BUILDING_CIVILIAN?houses[variant&7u][1]:sizes[type][1];
    CdzBuilding *b;CdzLocation *loc=&g->locations[location];
    int xx,yy;
    if(g->building_count>=CDZ_BUILDING_CAP)return;
    if(!loc->count)loc->first=g->building_count;
    ++loc->count;b=&g->buildings[g->building_count++];
    b->x=(uint16_t)x;b->y=(uint16_t)y;b->w=(uint8_t)w;b->h=(uint8_t)h;
    b->type=type;b->variant=variant;
    /* The fine footprint is independent of coarse terrain. It replaces the
       complete room with one-cell walls and a two-cell traversable doorway. */
    for(yy=y/4;yy<=(y+h)/4;yy++)for(xx=x/4;xx<=(x+w)/4;xx++)put(g,xx,yy,CDZ_TILE_GRASS);

}
static void location_templates(CdzGame *g) {
    unsigned cx,cy,i,settlements=0;
    for(cy=0;cy<16;cy++)for(cx=0;cx<16;cx++) {
        CdzLocation *l=&g->locations[cy*16+cx];unsigned r=cdz_random(g,100);
        l->type=(cx<1||cy<1||cx>14||cy>14)?CDZ_LOCATION_OCEAN:
            (cx==1||cy==1||cx==14||cy==14)?CDZ_LOCATION_COAST:
            r<10?CDZ_LOCATION_VILLAGE:r<13?CDZ_LOCATION_CITY:r<17?CDZ_LOCATION_FARM:
            r<19?CDZ_LOCATION_FACTORY:r<20?CDZ_LOCATION_GAS:r<60?CDZ_LOCATION_FOREST:CDZ_LOCATION_FIELD;
        if(l->type>=CDZ_LOCATION_VILLAGE) {
            if(settlements>=48)l->type=CDZ_LOCATION_FOREST;else ++settlements;
        }
    }
    {static const uint8_t sites[][3]={{4,4,CDZ_LOCATION_CITY},{9,10,CDZ_LOCATION_CITY},
        {10,5,CDZ_LOCATION_HOSPITAL},{11,11,CDZ_LOCATION_EAST},{5,11,CDZ_LOCATION_NATO},
        {8,8,CDZ_LOCATION_CAMP},{12,6,CDZ_LOCATION_AIRFIELD},{6,4,CDZ_LOCATION_CASTLE},
        {12,12,CDZ_LOCATION_BUNKER},{4,11,CDZ_LOCATION_FARM},{13,5,CDZ_LOCATION_CRASH},
        {3,9,CDZ_LOCATION_HUNTING},{10,2,CDZ_LOCATION_LAKE}};
     for(i=0;i<sizeof(sites)/sizeof(sites[0]);i++)g->locations[sites[i][1]*16+sites[i][0]].type=sites[i][2];}
    for(cy=2;cy<14;cy++)for(cx=2;cx<14;cx++) {
        unsigned index=cy*16+cx;CdzLocation *l=&g->locations[index];
        int x=(int)cx*32,y=(int)cy*32;uint8_t type=l->type;
        if(type==CDZ_LOCATION_FOREST||type==CDZ_LOCATION_FIELD)continue;
        if(type==CDZ_LOCATION_LAKE) {
            int xx,yy;for(yy=2;yy<6;yy++)for(xx=2;xx<6;xx++)put(g,(int)cx*8+xx,(int)cy*8+yy,CDZ_TILE_WATER);
            continue;
        }
        if(type==CDZ_LOCATION_VILLAGE) {
            building(g,index,x+3,y+4,CDZ_BUILDING_CIVILIAN,(uint8_t)cdz_random(g,4));
            building(g,index,x+16,y+6,CDZ_BUILDING_CIVILIAN,(uint8_t)cdz_random(g,4));
            building(g,index,x+7,y+19,CDZ_BUILDING_CIVILIAN,(uint8_t)cdz_random(g,4));
        } else if(type==CDZ_LOCATION_CITY) {
            building(g,index,x+2,y+2,CDZ_BUILDING_CIVILIAN,(uint8_t)(4+cdz_random(g,4)));
            building(g,index,x+20,y+2,CDZ_BUILDING_POLICE,0);
            building(g,index,x+2,y+20,CDZ_BUILDING_FIRESTATION,0);
            building(g,index,x+21,y+17,CDZ_BUILDING_CHURCH,0);
        } else if(type==CDZ_LOCATION_NATO||type==CDZ_LOCATION_EAST||type==CDZ_LOCATION_AIRFIELD) {
            building(g,index,x+3,y+3,CDZ_BUILDING_MILITARY,0);
            building(g,index,x+18,y+3,CDZ_BUILDING_MILITARY,1);
            building(g,index,x+3,y+18,CDZ_BUILDING_MILITARY,2);
        } else if(type==CDZ_LOCATION_CAMP||type==CDZ_LOCATION_HUNTING) {
            building(g,index,x+6,y+6,CDZ_BUILDING_SHED,0);
            cdz_spawn(g,type==CDZ_LOCATION_CAMP?CDZ_ENTITY_NEUTRAL:CDZ_ENTITY_DEER,CDZ_CENTER(x+23),CDZ_CENTER(y+23));
        } else if(type==CDZ_LOCATION_CRASH)put(g,(int)cx*8+4,(int)cy*8+4,CDZ_TILE_WRECK);
        else if(type==CDZ_LOCATION_BUNKER)put(g,(int)cx*8+4,(int)cy*8+4,CDZ_TILE_BUNKER);
        else {
            uint8_t kind=type==CDZ_LOCATION_HOSPITAL?CDZ_BUILDING_HOSPITAL:
                type==CDZ_LOCATION_FARM?CDZ_BUILDING_FARM:type==CDZ_LOCATION_FACTORY?CDZ_BUILDING_FACTORY:
                type==CDZ_LOCATION_GAS?CDZ_BUILDING_GAS:CDZ_BUILDING_CASTLE;
            building(g,index,x+5,y+4,kind,0);
            if(type==CDZ_LOCATION_FARM||type==CDZ_LOCATION_FACTORY)
                building(g,index,x+17,y+18,CDZ_BUILDING_SHED,0);
        }
        /* Roads follow chunk edges, so they never cut through room walls. */
        path(g,(int)cx*8+4,(int)cy*8+7,63,(int)cy*8+7);
        path(g,63,(int)cy*8+7,63,64);
        put(g,(int)cx*8,(int)cy*8+7,CDZ_TILE_WELL);
        put(g,(int)cx*8+7,(int)cy*8+4,CDZ_TILE_CAR);
    }
}
void cdz_world_generate(CdzGame *g) {
    unsigned x,y,i;
    uint32_t h;
    memset(g->entities,0,sizeof(g->entities));
    memset(g->projectiles,0,sizeof(g->projectiles));
    memset(g->loot,0,sizeof(g->loot));
    memset(g->structures,0,sizeof(g->structures));
    memset(g->explored,0,sizeof(g->explored));
    memset(g->looted,0,sizeof(g->looted));
    memset(g->locations,0,sizeof(g->locations));
    memset(g->buildings,0,sizeof(g->buildings));g->building_count=0;
    g->entity_count=g->loot_count=g->structure_count=0;
    g->boat_repaired=0;
    g->vehicle=CDZ_NO_ENTITY;
    g->bunker=0;
    for(y=0;y<128;y++)for(x=0;x<128;x++) {
        uint8_t t=CDZ_TILE_GRASS;
    h=cdz_rng(g);
        if(x<7+(y%17==0?2:0)||x>120||y<9||y>118)t=CDZ_TILE_WATER;
        else if(x<11||x>116||y<13||y>114)t=CDZ_TILE_SAND;
        else if((h&63)<16)t=CDZ_TILE_FOREST;
        else if((h&127)<38)t=CDZ_TILE_TREE;
        else if((h&1023)==82)t=CDZ_TILE_BERRY;
        else if((h&2047)==93)t=CDZ_TILE_ROCK;
        g->tiles[y*128+x]=t;
    }
    location_templates(g);
    path(g,10,64,119,64);
    /* Underground chamber is an isolated region reached through its entrance. */
    for(y=1;y<8;y++)for(x=33;x<55;x++)
        put(g,(int)x,(int)y,(y==1||y==7||x==33||x==54)?CDZ_TILE_WALL:CDZ_TILE_MILITARY);
    put(g,35,6,CDZ_TILE_BUNKER);
    put(g,102,101,CDZ_TILE_BUNKER);
    path(g,102,102,102,64);
    for(i=0;i<8;i++)cdz_loot_spawn(g,cdz_make_item(cdz_pick_loot(g,1),1,80),
        (uint16_t)((37+i*2)*256+128),4*256+128,0);
    g->boat_x=478;
    g->boat_y=258;
    put(g,119,64,CDZ_TILE_BOAT);
    put(g,108,42,CDZ_TILE_WRECK);
    path(g,107,42,107,64);
    cdz_loot_spawn(g,cdz_make_item(cdz_pick_loot(g,1),1,90),107*256+128,42*256+128,0);
    /* Every run has recoverable survival tools; the coast is a learnable start. */
    cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_BANDAGE,1,100),13*256+128,64*256+128,0);
    cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_BEANS,1,100),14*256+128,64*256+128,0);
    cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_WATER_BOTTLE,1,100),15*256+128,64*256+128,0);
    cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_HATCHET,1,80),18*256+128,64*256+128,0);
    cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_DUCT_TAPE,1,100),40*256+128,64*256+128,0);
    cdz_loot_spawn(g,cdz_make_item(CDZ_ITEM_GASOLINE,1,100),76*256+128,64*256+128,0);
    for(i=0;i<70;i++) {
        uint8_t type=CDZ_ENTITY_INFECTED;
    unsigned tries=0;
        do{x=18+cdz_random(g,95);
    y=15+cdz_random(g,94);
    }while(!cdz_walkable(g,(int)x*4+2,(int)y*4+2)&&++tries<100);
        if(tries==100)continue;
        if(i%17==0)type=CDZ_ENTITY_BANDIT;
        else if(i%19==0)type=CDZ_ENTITY_NEUTRAL;
        else if(i%23==0)type=CDZ_ENTITY_FRIENDLY;
        else if(i%11==0)type=CDZ_ENTITY_DEER;
        else if(i%13==0)type=CDZ_ENTITY_RABBIT;
        else if(i%7==0)type=CDZ_ENTITY_WOLF;
        else if(i%9==0)type=CDZ_ENTITY_SOLDIER_INFECTED;
        else if(i%5==0)type=CDZ_ENTITY_FAST_INFECTED;
        else if(i%3==0)type=CDZ_ENTITY_CRAWLER;
        if(g->island>1 && i%29==0)type=CDZ_ENTITY_HEAVY_INFECTED;
        if(g->scenario==CDZ_SCENARIO_WILDLIFE && type<=CDZ_ENTITY_HEAVY_INFECTED)type=cdz_wildlife(g);
        if(g->scenario==CDZ_SCENARIO_PUBLIC_ENEMY && g->ticks>=6000 && type>=CDZ_ENTITY_NEUTRAL && type<=CDZ_ENTITY_FRIENDLY)type=CDZ_ENTITY_BANDIT;
        {uint8_t ei=cdz_spawn(g,type,(uint16_t)(x*256+128),(uint16_t)(y*256+128));
         if(ei!=CDZ_NO_ENTITY && g->scenario==CDZ_SCENARIO_SHOOTOUT && type<=CDZ_ENTITY_HEAVY_INFECTED){g->entities[ei].weapon=CDZ_ITEM_PM;
    g->entities[ei].ammo=50;
    }}
    }
    cdz_spawn(g,CDZ_ENTITY_CAR,28*256+128,60*256+128);
    cdz_spawn(g,CDZ_ENTITY_HUMVEE,92*256+128,28*256+128);
    cdz_spawn(g,CDZ_ENTITY_TRUCK,60*256+128,92*256+128);
    g->player.x=12*256+128;
    g->player.y=64*256+128;
    g->radiation_x=(uint16_t)((45+cdz_random(g,50))*4+2);
    g->radiation_y=(uint16_t)((35+cdz_random(g,60))*4+2);
    if(g->scenario==CDZ_SCENARIO_BREACH) {
        memset(g->entities,0,sizeof(g->entities));
    g->entity_count=0;
    g->wave=0;
    g->wave_timer=400;
        g->player.x=60*256+128;
    g->player.y=64*256+128;
    }
    cdz_scenario_init(g);
    cdz_stream_location(g);
    cdz_reveal(g);
}

void cdz_stream_location(CdzGame *g) {
    unsigned px=g->player.x>>CDZ_TILE_SHIFT,py=g->player.y>>CDZ_TILE_SHIFT;
    unsigned index=(py/32)*16+px/32,i,n;CdzLocation *l=&g->locations[index];
    if(g->bunker||g->scenario==CDZ_SCENARIO_BREACH||(l->flags&1))return;
    l->flags|=1;
    n=l->type==CDZ_LOCATION_NATO||l->type==CDZ_LOCATION_EAST?12:
      l->type==CDZ_LOCATION_CITY?10:l->type==CDZ_LOCATION_VILLAGE?6:3;
    if(g->scenario==CDZ_SCENARIO_INVASION)n=12;
    if(g->scenario==CDZ_SCENARIO_WILDLIFE)n=7;
    /* Actor slots outside the original 2,000-source-pixel activation radius are
       recycled. Persistent survivors and drivable vehicles remain registered. */
    for(i=0;i<CDZ_ENTITY_CAP&&g->entity_count+n>=CDZ_ENTITY_CAP;i++) {
        CdzEntity *e=&g->entities[i];
        if(e->type&&e->type!=CDZ_ENTITY_NEUTRAL&&e->type!=CDZ_ENTITY_FRIENDLY&&e->type<CDZ_ENTITY_CAR&&
           cdz_distance(g->player.x,g->player.y,e->x,e->y)>CDZ_SOURCE_PX(2000)) {
            memset(e,0,sizeof(*e));--g->entity_count;
        }
    }
    for(i=0;i<n;i++) {
        unsigned x=(px/32)*32+3+cdz_random(g,26),y=(py/32)*32+3+cdz_random(g,26);
        uint8_t type=CDZ_ENTITY_INFECTED,ei;
        if(!cdz_walkable(g,(int)x,(int)y)||cdz_distance(g->player.x,g->player.y,CDZ_CENTER(x),CDZ_CENTER(y))<CDZ_SOURCE_PX(100))continue;
        if(l->type==CDZ_LOCATION_NATO||l->type==CDZ_LOCATION_EAST)type=CDZ_ENTITY_SOLDIER_INFECTED;
        if(l->type==CDZ_LOCATION_FOREST||l->type==CDZ_LOCATION_FIELD)type=i==0?CDZ_ENTITY_DEER:CDZ_ENTITY_WOLF;
        if(l->type==CDZ_LOCATION_CAMP)type=CDZ_ENTITY_NEUTRAL;
        if(g->scenario==CDZ_SCENARIO_WILDLIFE)type=cdz_wildlife(g);
        if(g->scenario==CDZ_SCENARIO_PUBLIC_ENEMY&&g->ticks>=6000&&type==CDZ_ENTITY_NEUTRAL)type=CDZ_ENTITY_BANDIT;
        ei=cdz_spawn(g,type,CDZ_CENTER(x),CDZ_CENTER(y));
        if(ei!=CDZ_NO_ENTITY&&g->scenario==CDZ_SCENARIO_SHOOTOUT){g->entities[ei].weapon=CDZ_ITEM_PM;g->entities[ei].ammo=40;}
    }
    for(i=l->first;i<(unsigned)l->first+l->count;i++) {
        const CdzBuilding *b=&g->buildings[i];unsigned k;
        for(k=0;k<2;k++) {
            uint16_t id=cdz_pick_loot(g,b->type==CDZ_BUILDING_MILITARY?(l->type==CDZ_LOCATION_EAST?5:4):b->type==CDZ_BUILDING_HOSPITAL?2:b->type==CDZ_BUILDING_FARM?3:0);
            const CdzItemDef *d=cdz_item_def(id);uint8_t quantity=d&&(d->flags&CDZ_IF_AMMO)?(uint8_t)(4+cdz_random(g,8)):1;
            cdz_loot_spawn(g,cdz_make_item(id,quantity,75),CDZ_CENTER(b->x+1+k*(b->w-3)),CDZ_CENTER(b->y+b->h/2),0);
        }
    }
}
