#include "internal.h"

/* Versioned little-endian records. Native padding, endianness and enum sizes are
 * never persisted. A 64-byte streaming buffer keeps calculator RAM bounded.
 * The reader must remain immutable between validation and the second pass. */
#if defined(__GNUC__) || defined(__clang__)
#define CDZ_CODEC_NOINLINE __attribute__((noinline))
#else
#define CDZ_CODEC_NOINLINE
#endif
#define META32(X) X(seed) X(rng) X(ticks) X(best_ticks) X(total_kills) X(deaths) X(unlocks)
#define META16(X) X(time_of_day) X(day) X(weather_timer) X(encounter_timer) X(last_buttons) \
 X(event_item) X(event_value) X(quest_item) X(quest_timer) X(shotgun_kills) X(fist_kills) \
 X(bandages_used) X(quests_done) X(total_pistol_kills) X(total_shotgun_kills) X(total_auto_kills) X(total_rifle_headshots) X(headshots) X(crashes_seen) X(wave) X(wave_timer) X(wave_pending) \
 X(bunker_return_x) X(bunker_return_y) X(boat_x) X(boat_y) X(radiation_x) X(radiation_y)
#define META8(X) X(island) X(difficulty) X(weather) X(mode) X(death_cause) X(event) \
 X(event_serial) X(quest) X(boat_repaired) X(building_count) X(entity_count) \
 X(loot_count) X(structure_count) X(scenario) X(vehicle) X(bunker) X(radiation) \
 X(run_flags) X(wave_ready)
#define DECL32(f) uint32_t f;
#define DECL16(f) uint16_t f;
#define DECL8(f) uint8_t f;
typedef struct {META32(DECL32) META16(DECL16) META8(DECL8)} Meta;
#undef DECL32
#undef DECL16
#undef DECL8

typedef struct {
    CdzReadFn read_fn;
     CdzWriteFn write_fn;
     void *user;
    uint32_t crc, count, remaining;
    uint8_t buffer[64];
    uint8_t used, available, reading, error;
} Codec;
static uint32_t crc_byte(uint32_t crc,uint8_t b) {
    unsigned i;
    crc^=b;
    for(i=0;i<8;i++)crc=(crc>>1)^(0xedb88320u & (0u-(crc&1u)));
    return crc;
}
static CDZ_CODEC_NOINLINE uint8_t byte(Codec *c,uint8_t b) {
    if(c->error)return 0;
    if(c->reading) {
        if(c->used==c->available) {
            size_t n=c->remaining>64?64:c->remaining;
            if(!n||c->read_fn(c->user,c->buffer,n)!=n){c->error=1;
    return 0;
    }
            c->remaining-=(uint32_t)n;
    c->used=0;
    c->available=(uint8_t)n;
        }
        b=c->buffer[c->used++];
    } else if(c->write_fn) {
        c->buffer[c->used++]=b;
        if(c->used==64){if(c->write_fn(c->user,c->buffer,64)!=64)c->error=1;
    c->used=0;
    }
    }
    c->crc=crc_byte(c->crc,b);
    ++c->count;
    return b;
}
static void u8(Codec *c,uint8_t *v){*v=byte(c,*v);
    }
static CDZ_CODEC_NOINLINE void u16(Codec *c,uint16_t *v){uint16_t a=byte(c,(uint8_t)*v),b=byte(c,(uint8_t)(*v>>8));
    *v=(uint16_t)(a|(b<<8));
    }
static CDZ_CODEC_NOINLINE void u32(Codec *c,uint32_t *v){uint32_t a=byte(c,(uint8_t)*v),b=byte(c,(uint8_t)(*v>>8)),d=byte(c,(uint8_t)(*v>>16)),e=byte(c,(uint8_t)(*v>>24));
    *v=a|(b<<8)|(d<<16)|(e<<24);
    }
static void i16(Codec *c,int16_t *v){uint16_t n=(uint16_t)*v;
    u16(c,&n);
    *v=(int16_t)n;
    }
typedef struct { uint16_t offset; uint8_t size; } Field;
#define FIELD(T,f,n) {(uint16_t)offsetof(T,f),n}
#define F8(T,f) FIELD(T,f,1)
#define F16(T,f) FIELD(T,f,2)
#define F32(T,f) FIELD(T,f,4)
#define FIELD_COUNT(a) (sizeof(a)/sizeof((a)[0]))
static CDZ_CODEC_NOINLINE void field(Codec *c,void *address,unsigned size) {
    if(size==1)u8(c,(uint8_t *)address);
    else if(size==2)u16(c,(uint16_t *)address);
    else u32(c,(uint32_t *)address);
}
static CDZ_CODEC_NOINLINE void fields(Codec *c,void *record,const Field *definition,unsigned count) {
    unsigned i;
    for(i=0;i<count;i++)field(c,(uint8_t *)record+definition[i].offset,definition[i].size);
}
static CDZ_CODEC_NOINLINE void item(Codec *c,CdzItem *p) {
    static const Field f[]={F16(CdzItem,id),F8(CdzItem,quantity),F8(CdzItem,condition),F8(CdzItem,loaded),F8(CdzItem,attachment)};
    fields(c,p,f,FIELD_COUNT(f));
}
static int valid_item(const CdzItem *i) {
    const CdzItemDef *d;
    if(!i->id)return !i->quantity&&!i->condition&&!i->loaded&&!i->attachment;
    d=cdz_item_def(i->id);
    if(!d||!i->quantity||i->quantity>d->stack||i->condition>100)return 0;
    if(d->flags&CDZ_IF_GUN) {
        static const uint16_t ids[]={76,77,78,79,80,81,83,89,90,98};
        unsigned j;uint8_t permitted=(i->id==CDZ_ITEM_BOW)?128:0;
        if(i->loaded>d->capacity)return 0;
        for(j=0;j<sizeof(ids)/sizeof(ids[0]);j++) {
            const CdzAttachmentDef *a=cdz_attachment_def(ids[j]);
            if((i->attachment&a->mask)==a->value&&cdz_attachment_allowed(i->id,a->id))permitted|=a->value;
        }
        return (i->attachment&~permitted)==0;
    }
    if(i->id==CDZ_ITEM_HEADLAMP||i->id==CDZ_ITEM_NVG)return i->loaded<=100&&i->attachment<=1;
    if(i->attachment)return 0;
    if(i->id==CDZ_ITEM_RADIO||i->id==CDZ_ITEM_WATER_BOTTLE||i->id==CDZ_ITEM_CANTEEN)return i->loaded<=100;
    return i->loaded==0;
}
typedef struct {uint16_t offset,maximum;uint8_t size;} Bound;
#define B8(T,f,n) {(uint16_t)offsetof(T,f),(n),1}
#define B16(T,f,n) {(uint16_t)offsetof(T,f),(n),2}
static CDZ_CODEC_NOINLINE int bounds(const void *record,const Bound *limits,unsigned count) {
    unsigned i;
    for(i=0;i<count;i++) {
        const void *p=(const uint8_t *)record+limits[i].offset;
        unsigned value=limits[i].size==1?*(const uint8_t *)p:*(const uint16_t *)p;
        if(value>limits[i].maximum)return 0;
    }
    return 1;
}
static CDZ_CODEC_NOINLINE int valid_meta(const Meta *m) {
    static const Bound b[]={
        B16(Meta,time_of_day,CDZ_DAY_TICKS-1),B8(Meta,difficulty,CDZ_VETERAN),B8(Meta,weather,CDZ_WEATHER_COUNT-1),
        B8(Meta,mode,CDZ_DEAD),B8(Meta,death_cause,CDZ_DEATH_EXPLOSION),B8(Meta,event,CDZ_EVENT_MAX-1),
        B8(Meta,quest,3),B16(Meta,boat_x,511),B16(Meta,boat_y,511),
        B8(Meta,boat_repaired,1),B8(Meta,entity_count,CDZ_ENTITY_CAP),B8(Meta,loot_count,CDZ_LOOT_CAP),
        B8(Meta,structure_count,CDZ_STRUCTURE_CAP),B8(Meta,wave_ready,1),B8(Meta,scenario,CDZ_SCENARIO_COUNT-1),
        B8(Meta,bunker,1),B8(Meta,radiation,200),B16(Meta,radiation_x,511),
        B16(Meta,radiation_y,511),B16(Meta,bunker_return_x,32767),B16(Meta,bunker_return_y,32767)
    };
    return bounds(m,b,FIELD_COUNT(b))&&m->rng&&m->day&&
        (m->vehicle==CDZ_NO_ENTITY||m->vehicle<CDZ_ENTITY_CAP)&&
        (!m->quest_item||cdz_item_def(m->quest_item));
}
static CDZ_CODEC_NOINLINE int valid_player(const CdzPlayer *p) {
    static const Bound b[]={
        B16(CdzPlayer,x,32767),B16(CdzPlayer,y,32767),B16(CdzPlayer,blood,1000),
        B16(CdzPlayer,food,1000),B16(CdzPlayer,water,1000),B16(CdzPlayer,warmth,1000),
        B16(CdzPlayer,action_total,120),B8(CdzPlayer,action_slot,CDZ_INVENTORY_CAP-1),B16(CdzPlayer,status,63),
        B8(CdzPlayer,level,CDZ_PERK_COUNT+1),B8(CdzPlayer,perk_points,CDZ_PERK_COUNT),B8(CdzPlayer,facing,7),
        B8(CdzPlayer,bleeding,1),B8(CdzPlayer,spread_phase,1),B8(CdzPlayer,aim,100),
        B8(CdzPlayer,selected,CDZ_INVENTORY_CAP-1),B8(CdzPlayer,character,CDZ_CHARACTER_COUNT-1)
    };
    unsigned i;
    if(!bounds(p,b,FIELD_COUNT(b))||!p->level||p->perks>65535u||p->action_ticks>p->action_total||
       (p->action_ticks&&((p->action_id&0x8000u)?(p->action_id&0x7fffu)>=CDZ_RECIPE_COUNT:
           (p->action_id&0x4000u)?((p->action_id&0x3fffu)<42||(p->action_id&0x3fffu)>44||p->action_slot>=CDZ_EQUIP_COUNT||p->equipment[p->action_slot].id!=(p->action_id&0x3fffu)):
           !cdz_item_def(p->action_id)))||
       (p->active_weapon!=CDZ_EQUIP_GUN&&p->active_weapon!=CDZ_EQUIP_SIDEARM))return 0;
    for(i=0;i<CDZ_INVENTORY_CAP;i++)if(!valid_item(&p->inventory[i]))return 0;
    for(i=0;i<CDZ_EQUIP_COUNT;i++) {
        const CdzItemDef *d=cdz_item_def(p->equipment[i].id);
        if(!valid_item(&p->equipment[i])||(d&&d->equip!=i))return 0;
    }
    return 1;
}
static CDZ_CODEC_NOINLINE int valid_entity(const CdzEntity *e) {
    static const Bound b[]={B8(CdzEntity,type,CDZ_ENTITY_COUNT-1),B16(CdzEntity,x,32767),B16(CdzEntity,y,32767),B16(CdzEntity,health,10000),B8(CdzEntity,direction,7)};
    return bounds(e,b,FIELD_COUNT(b))&&(e->target==CDZ_NO_ENTITY||e->target<CDZ_ENTITY_CAP)&&(!e->weapon||cdz_item_def(e->weapon));
}
static CDZ_CODEC_NOINLINE int valid_loot(const CdzLoot *l) {
    static const Bound b[]={B16(CdzLoot,x,32767),B16(CdzLoot,y,32767),B8(CdzLoot,flags,3)};
    return bounds(l,b,FIELD_COUNT(b))&&valid_item(&l->item);
}
static CDZ_CODEC_NOINLINE int valid_structure(const CdzStructure *s) {
    static const Bound b[]={B8(CdzStructure,type,CDZ_STRUCT_COUNT-1),B16(CdzStructure,x,511),B16(CdzStructure,y,511),B8(CdzStructure,health,100)};
    return bounds(s,b,FIELD_COUNT(b))&&(!s->item||cdz_item_def(s->item));
}
static CDZ_CODEC_NOINLINE void player(Codec *c,CdzPlayer *p) {
    static const Field f[]={
        F16(CdzPlayer,x),F16(CdzPlayer,y),F16(CdzPlayer,blood),F16(CdzPlayer,food),
        F16(CdzPlayer,water),F16(CdzPlayer,warmth),F16(CdzPlayer,status),F16(CdzPlayer,illness),
        F16(CdzPlayer,pain),F16(CdzPlayer,action_ticks),F16(CdzPlayer,action_total),F16(CdzPlayer,action_id),
        F16(CdzPlayer,energy_ticks),F16(CdzPlayer,vitamin_ticks),F16(CdzPlayer,reload_ticks),F16(CdzPlayer,melee_ticks),
        F16(CdzPlayer,gun_ticks),F16(CdzPlayer,xp),F16(CdzPlayer,kills),F16(CdzPlayer,bandit_kills),
        F16(CdzPlayer,animal_kills),F32(CdzPlayer,perks),F32(CdzPlayer,distance),F16(CdzPlayer,karma),
        F8(CdzPlayer,level),F8(CdzPlayer,perk_points),F8(CdzPlayer,facing),F8(CdzPlayer,bleeding),
        F8(CdzPlayer,aim),F8(CdzPlayer,selected),F8(CdzPlayer,character),F8(CdzPlayer,active_weapon),
        F8(CdzPlayer,action_slot),F8(CdzPlayer,spread_q4),F8(CdzPlayer,spread_phase)
    };
    unsigned i;fields(c,p,f,FIELD_COUNT(f));
    for(i=0;i<CDZ_INVENTORY_CAP;i++)item(c,&p->inventory[i]);
    for(i=0;i<CDZ_EQUIP_COUNT;i++)item(c,&p->equipment[i]);
}
static CDZ_CODEC_NOINLINE void entity(Codec *c,CdzEntity *p) {
    static const Field f[]={
        F16(CdzEntity,x),F16(CdzEntity,y),F16(CdzEntity,home_x),F16(CdzEntity,home_y),
        F16(CdzEntity,health),F16(CdzEntity,timer),F16(CdzEntity,weapon),F8(CdzEntity,type),
        F8(CdzEntity,state),F8(CdzEntity,flags),F8(CdzEntity,cooldown),F8(CdzEntity,direction),
        F8(CdzEntity,ammo),F8(CdzEntity,target),F8(CdzEntity,aux)
    };
    fields(c,p,f,FIELD_COUNT(f));
}
static CDZ_CODEC_NOINLINE void loot(Codec *c,CdzLoot *p) {
    static const Field f[]={F16(CdzLoot,x),F16(CdzLoot,y),F16(CdzLoot,age),F8(CdzLoot,flags),F8(CdzLoot,reserved)};
    item(c,&p->item);fields(c,p,f,FIELD_COUNT(f));
}
static CDZ_CODEC_NOINLINE void structure(Codec *c,CdzStructure *p) {
    static const Field f[]={
        F16(CdzStructure,timer),F16(CdzStructure,item),F16(CdzStructure,x),F16(CdzStructure,y),
        F8(CdzStructure,type),F8(CdzStructure,health),F8(CdzStructure,flags),F8(CdzStructure,quantity)
    };
    fields(c,p,f,FIELD_COUNT(f));
}
static CDZ_CODEC_NOINLINE void metadata(Codec *c,Meta *m,const CdzGame *src,CdzGame *dst) {
    typedef struct {uint16_t local,game;uint8_t size;} MetaField;
#define M32(f) {(uint16_t)offsetof(Meta,f),(uint16_t)offsetof(CdzGame,f),4},
#define M16(f) {(uint16_t)offsetof(Meta,f),(uint16_t)offsetof(CdzGame,f),2},
#define M8(f) {(uint16_t)offsetof(Meta,f),(uint16_t)offsetof(CdzGame,f),1},
    static const MetaField f[]={META32(M32) META16(M16) META8(M8)};
#undef M32
#undef M16
#undef M8
    unsigned i;
    for(i=0;i<FIELD_COUNT(f);i++) {
        void *address=(uint8_t *)m+f[i].local;
        if(src)memcpy(address,(const uint8_t *)src+f[i].game,f[i].size);
        field(c,address,f[i].size);
        if(dst)memcpy((uint8_t *)dst+f[i].game,address,f[i].size);
    }
}
static int game(Codec *c,const CdzGame *src,CdzGame *dst) {
    Meta m;
    CdzPlayer p;
    unsigned i,ec=0,lc=0,sc=0;
    uint8_t vehicle_type=0;
    int valid=1;
    memset(&m,0,sizeof(m));
    memset(&p,0,sizeof(p));
    if(src)p=src->player;
    metadata(c,&m,src,dst);
    valid=valid_meta(&m);
    player(c,&p);
    if(!valid_player(&p))valid=0;
    if(dst)dst->player=p;
    for(i=0;i<CDZ_ENTITY_CAP;i++) {
        CdzEntity e;
    memset(&e,0,sizeof(e));
    if(src)e=src->entities[i];
    entity(c,&e);
        if(!valid_entity(&e))valid=0;
    if(e.type)++ec;
        if(i==m.vehicle)vehicle_type=e.type;
    if(dst)dst->entities[i]=e;
    }
    for(i=0;i<CDZ_PROJECTILE_CAP;i++) {
        CdzProjectile b;memset(&b,0,sizeof(b));if(src)b=src->projectiles[i];
        u16(c,&b.x);u16(c,&b.y);i16(c,&b.dx);i16(c,&b.dy);
        u16(c,&b.damage);u16(c,&b.weapon);u16(c,&b.life);u16(c,&b.remaining);u8(c,&b.owner);u8(c,&b.flags);
        if(b.x>=32768u||b.y>=32768u||b.dx< -512||b.dx>512||b.dy< -512||b.dy>512||
           (b.owner!=CDZ_NO_ENTITY&&b.owner>=CDZ_ENTITY_CAP)||
           (b.life&&(!cdz_weapon_def(b.weapon)||b.life>200||b.remaining>10000||b.damage>10000||
               (b.flags&CDZ_PF_HEADSHOT)||((b.flags&CDZ_PF_BONUS_MASK)&&!(b.flags&CDZ_PF_AIMED)))))valid=0;
        if(dst)dst->projectiles[i]=b;
    }
    for(i=0;i<CDZ_LOOT_CAP;i++) {
        CdzLoot l;
    memset(&l,0,sizeof(l));
    if(src)l=src->loot[i];
    loot(c,&l);
        if(!valid_loot(&l))valid=0;
    if(l.item.id)++lc;
    if(dst)dst->loot[i]=l;
    }
    for(i=0;i<CDZ_STRUCTURE_CAP;i++) {
        CdzStructure s;
    memset(&s,0,sizeof(s));
    if(src)s=src->structures[i];
    structure(c,&s);
        if(!valid_structure(&s))valid=0;
    if(s.type)++sc;
    if(dst)dst->structures[i]=s;
    }
    {
        CdzZone z;memset(&z,0,sizeof(z));if(src)z=src->zone;
        u16(c,&z.x);u16(c,&z.y);u16(c,&z.radius);u16(c,&z.target_x);u16(c,&z.target_y);
        u16(c,&z.target_radius);u16(c,&z.start_x);u16(c,&z.start_y);u16(c,&z.start_radius);u16(c,&z.timer);u8(c,&z.stage);u8(c,&z.phase);
        if(z.x>=32768u||z.y>=32768u||z.target_x>=32768u||z.target_y>=32768u||z.start_x>=32768u||z.start_y>=32768u||z.stage>3||z.phase>3||z.timer>12000||z.radius>17000||z.target_radius>17000||z.start_radius>17000)valid=0;
        if(dst)dst->zone=z;
    }
    {
        unsigned sum=0;
        for(i=0;i<CDZ_LOCATION_CAP;i++) {
            CdzLocation l={0,0,0,0};if(src)l=src->locations[i];
            u8(c,&l.type);u8(c,&l.first);u8(c,&l.count);u8(c,&l.flags);
            if(l.type>=CDZ_LOCATION_COUNT||(unsigned)l.first+l.count>m.building_count)valid=0;
            sum+=l.count;if(dst)dst->locations[i]=l;
        }
        if(sum!=m.building_count)valid=0;
        for(i=0;i<CDZ_BUILDING_CAP;i++) {
            CdzBuilding b;memset(&b,0,sizeof(b));if(src)b=src->buildings[i];
            u16(c,&b.x);u16(c,&b.y);u8(c,&b.w);u8(c,&b.h);u8(c,&b.type);u8(c,&b.variant);
            if(b.x>=512||b.y>=512||b.type>=CDZ_BUILDING_COUNT||b.variant>=16)valid=0;
            if(i<m.building_count&&(b.w<3||b.h<3||b.x+b.w>512||b.y+b.h>512))valid=0;
            if(dst)dst->buildings[i]=b;
        }
    }
    for(i=0;i<CDZ_COARSE_CELLS;i++){uint8_t b=byte(c,src?src->tiles[i]:0);
    if(b>=CDZ_TILE_COUNT)valid=0;
    if(dst)dst->tiles[i]=b;
    }
    for(i=0;i<CDZ_COARSE_CELLS/8;i++){uint8_t b=byte(c,src?src->explored[i]:0);
    if(dst)dst->explored[i]=b;
    }
    for(i=0;i<CDZ_COARSE_CELLS/8;i++){uint8_t b=byte(c,src?src->looted[i]:0);
    if(dst)dst->looted[i]=b;
    }
    if(ec!=m.entity_count||lc!=m.loot_count||sc!=m.structure_count)valid=0;
    if(m.vehicle!=CDZ_NO_ENTITY&&(vehicle_type<CDZ_ENTITY_CAR||vehicle_type>=CDZ_ENTITY_COUNT))valid=0;
    return valid&&!c->error;
}
size_t cdz_save_size(void){return 16u+103u+255u+22u+22u*CDZ_ENTITY_CAP+18u*CDZ_PROJECTILE_CAP+14u*CDZ_LOOT_CAP+12u*CDZ_STRUCTURE_CAP+4u*CDZ_LOCATION_CAP+8u*CDZ_BUILDING_CAP+CDZ_COARSE_CELLS+CDZ_COARSE_CELLS/4u;}

uint32_t cdz_state_hash(const CdzGame *g) {
    Codec c;
    if(!g)return 0;
    memset(&c,0,sizeof(c));
    c.crc=0xffffffffu;
    (void)game(&c,g,NULL);
    return c.crc^0xffffffffu;
}
int cdz_validate(const CdzGame *g) {
    Codec c;
    if(!g)return 0;
    memset(&c,0,sizeof(c));
    c.crc=0xffffffffu;
    return game(&c,g,NULL);
}
static void store32(uint8_t *p,uint32_t n){p[0]=(uint8_t)n;
    p[1]=(uint8_t)(n>>8);
    p[2]=(uint8_t)(n>>16);
    p[3]=(uint8_t)(n>>24);
    }
static uint32_t read32(const uint8_t *p){return(uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
    }
CdzResult cdz_save(const CdzGame *g,CdzWriteFn write_fn,void *user) {
    Codec c;
    uint8_t h[16]={'C','D','Z','1',1,0,16,0,0,0,0,0,0,0,0,0};
    if(!g||!write_fn)return CDZ_ERR_ARGUMENT;
    if(!cdz_validate(g))return CDZ_ERR_FORMAT;
    store32(h+8,(uint32_t)cdz_save_size()-16);
    store32(h+12,cdz_state_hash(g));
    if(write_fn(user,h,16)!=16)return CDZ_ERR_IO;
    memset(&c,0,sizeof(c));
    c.write_fn=write_fn;
    c.user=user;
    c.crc=0xffffffffu;
    (void)game(&c,g,NULL);
    if(c.used&&write_fn(user,c.buffer,c.used)!=c.used)c.error=1;
    return c.error?CDZ_ERR_IO:CDZ_OK;
}
CdzResult cdz_load(CdzGame *g,CdzReadFn read_fn,CdzSeekFn seek_fn,void *user) {
    Codec c;
    uint8_t h[16];
    uint32_t crc,payload;
    int valid;
    if(!g||!read_fn||!seek_fn)return CDZ_ERR_ARGUMENT;
    if(seek_fn(user,0)||read_fn(user,h,16)!=16)return CDZ_ERR_IO;
    if(memcmp(h,"CDZ1",4)||h[6]!=16||h[7])return CDZ_ERR_FORMAT;
    if(h[4]!=1||h[5])return CDZ_ERR_VERSION;
    payload=read32(h+8);
    crc=read32(h+12);
    if(payload!=cdz_save_size()-16)return CDZ_ERR_FORMAT;
    memset(&c,0,sizeof(c));
    c.read_fn=read_fn;
    c.user=user;
    c.reading=1;
    c.remaining=payload;
    c.crc=0xffffffffu;
    valid=game(&c,NULL,NULL);
    if(c.error)return CDZ_ERR_IO;
    if((c.crc^0xffffffffu)!=crc)return CDZ_ERR_CHECKSUM;
    if(!valid)return CDZ_ERR_FORMAT;
    if(seek_fn(user,16))return CDZ_ERR_IO;
    memset(&c,0,sizeof(c));
    c.read_fn=read_fn;
    c.user=user;
    c.reading=1;
    c.remaining=payload;
    c.crc=0xffffffffu;
    if(!game(&c,NULL,g))return c.error?CDZ_ERR_IO:CDZ_ERR_FORMAT;
    return(c.crc^0xffffffffu)==crc?CDZ_OK:CDZ_ERR_CHECKSUM;
}
