#include "cdz/render.h"
#include "cdz/asset_ids.h"
#include <string.h>
#if defined(__GNUC__) || defined(__clang__)
#define CDZ_NOINLINE __attribute__((noinline))
#else
#define CDZ_NOINLINE
#endif
#include "animations.inc"
#include "equipment.inc"
#include "buildings.inc"
/* Read-only metadata remains in the archived pack, with bounded hot records.
   No pixel decoder or platform-specific code enters this cache. */
typedef struct {uint32_t offset;uint8_t data[20];} MetadataRecord;
static MetadataRecord metadata_cache[16];
static uint8_t metadata_next;
#ifndef CDZ_DISABLE_TERRAIN_CACHE
static uint8_t terrain_cache[8][256];
static uint8_t terrain_valid,terrain_tried;
#endif

static uint16_t le16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t le32(const uint8_t *p){return (uint32_t)le16(p)|((uint32_t)le16(p+2)<<16);}
static int min_i(int a,int b){return a<b?a:b;}
static int max_i(int a,int b){return a>b?a:b;}
static CDZ_NOINLINE void rect(const CdDraw *d,int x,int y,int w,int h,uint8_t c){
    if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
    if(x+w>d->w)w=d->w-x;
    if(y+h>d->h)h=d->h-y;
    if(w>0&&h>0)d->fill(d->ctx,(int16_t)x,(int16_t)y,(int16_t)w,(int16_t)h,cdz_palette[c]);
}
static CDZ_NOINLINE void frame(const CdDraw *d,int x,int y,int w,int h,uint8_t c){
    rect(d,x,y,w,1,c);rect(d,x,y+h-1,w,1,c);rect(d,x,y,1,h,c);rect(d,x+w-1,y,1,h,c);
}
static CDZ_NOINLINE void number(const CdDraw*d,int x,int y,uint32_t n,uint8_t color){
    char b[11];unsigned i=10;b[i]=0;do{b[--i]=(char)('0'+n%10u);n/=10u;}while(n&&i);
    cdz_text(d,x,y,b+i,color);
}
static int text_width(const char*s){return (int)strlen(s)*6;}
static void centered(const CdDraw*d,int y,const char*s,uint8_t color){cdz_text(d,(d->w-text_width(s))/2,y,s,color);}

/* Small ROM-resident 5x7 font. Lowercase maps to uppercase for readability. */
static const uint8_t letters[36][5]={
 {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x42,0x61,0x51,0x49,0x46},
 {0x21,0x41,0x45,0x4b,0x31},{0x18,0x14,0x12,0x7f,0x10},{0x27,0x45,0x45,0x45,0x39},
 {0x3c,0x4a,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1e},
 {0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},{0x3e,0x41,0x41,0x41,0x22},
 {0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},{0x7f,9,9,9,1},
 {0x3e,0x41,0x49,0x49,0x7a},{0x7f,8,8,8,0x7f},{0,0x41,0x7f,0x41,0},
 {0x20,0x40,0x41,0x3f,1},{0x7f,8,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},
 {0x7f,2,0x0c,2,0x7f},{0x7f,4,8,0x10,0x7f},{0x3e,0x41,0x41,0x41,0x3e},
 {0x7f,9,9,9,6},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,9,0x19,0x29,0x46},
 {0x46,0x49,0x49,0x49,0x31},{1,1,0x7f,1,1},{0x3f,0x40,0x40,0x40,0x3f},
 {0x1f,0x20,0x40,0x20,0x1f},{0x3f,0x40,0x38,0x40,0x3f},{0x63,0x14,8,0x14,0x63},
 {7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43}
};
static CDZ_NOINLINE void glyph(const CdDraw*d,int x,int y,unsigned char c,uint8_t color){
    uint8_t p[5]={0,0,0,0,0};const uint8_t *g=p;unsigned a,b;
    if(c>='a'&&c<='z')c=(unsigned char)(c-'a'+'A');
    if(c>='0'&&c<='9')g=letters[c-'0'];
    else if(c>='A'&&c<='Z')g=letters[c-'A'+10];
    else switch(c){
        case ':':p[2]=0x24;break;case '.':p[2]=0x40;break;
        case ',':p[1]=0x40;p[2]=0x20;break;case '-':p[1]=p[2]=p[3]=8;break;
        case '_':p[0]=p[1]=p[2]=p[3]=p[4]=0x40;break;
        case '/':p[0]=0x40;p[1]=0x20;p[2]=0x10;p[3]=8;p[4]=4;break;
        case '+':p[1]=8;p[2]=0x3e;p[3]=8;break;case '!':p[2]=0x5f;break;
        case '?':p[0]=2;p[1]=1;p[2]=0x51;p[3]=9;p[4]=6;break;
        case '[':p[1]=0x7f;p[2]=p[3]=0x41;break;
        case ']':p[1]=p[2]=0x41;p[3]=0x7f;break;
        case '(':p[1]=0x1c;p[2]=0x22;p[3]=0x41;break;
        case ')':p[1]=0x41;p[2]=0x22;p[3]=0x1c;break;
        case '>':p[1]=0x41;p[2]=0x22;p[3]=0x1c;break;
        case '<':p[1]=0x1c;p[2]=0x22;p[3]=0x41;break;
        case '%':p[0]=0x63;p[1]=0x13;p[2]=8;p[3]=0x64;p[4]=0x63;break;
        case '=':p[1]=p[2]=p[3]=0x14;break;case '\'':p[2]=3;break;
        case '*':p[0]=0x14;p[1]=8;p[2]=0x3e;p[3]=8;p[4]=0x14;break;
        default:break;
    }
    for(a=0;a<5;a++)for(b=0;b<7;){unsigned first;
        while(b<7&&!(g[a]&(1u<<b)))++b;
        first=b;while(b<7&&(g[a]&(1u<<b)))++b;
        if(b>first)rect(d,x+(int)a,y+(int)first,1,(int)(b-first),color);
    }
}
void cdz_text(const CdDraw*d,int x,int y,const char*s,uint8_t color){
    int start=x;if(!s)return;while(*s){if(*s=='\n'){x=start;y+=10;}else{glyph(d,x,y,(unsigned char)*s,color);x+=6;}++s;}
}

bool cdz_assets_init(CdzAssets*a,CdzAssetRead read,void*ctx){
    uint8_t h[32];memset(a,0,sizeof(*a));a->ctx=ctx;a->read=read;
    memset(metadata_cache,0,sizeof(metadata_cache));metadata_next=0;
#ifndef CDZ_DISABLE_TERRAIN_CACHE
    terrain_valid=terrain_tried=0;
#endif
    if(!read||!read(ctx,0,h,32)||memcmp(h,"CDZA",4)||le16(h+4)!=2)return false;
    a->count=le16(h+6);a->size=le32(h+8);a->directory=le32(h+12);
    a->metadata[0]=le32(h+20);a->metadata[1]=le32(h+24);a->metadata[2]=le32(h+28);
    if(a->directory!=544||!a->count||a->metadata[0]<a->directory+(uint32_t)a->count*16u||
       a->metadata[0]>a->metadata[1]||a->metadata[1]>a->metadata[2]||a->metadata[2]>a->size||
       a->metadata[1]-a->metadata[0]!=CDZ_ANIMATION_COUNT*20u||
       a->metadata[2]-a->metadata[1]!=CDZ_EQUIPMENT_ART_COUNT*3u||
       a->size-a->metadata[2]!=CDZ_BUILDING_ART_COUNT*16u)return false;
    a->ready=1;return true;
}
static const uint8_t *metadata(const CdzAssets*a,uint32_t offset,uint8_t size){
    MetadataRecord*r;unsigned i;
    for(i=0;i<16;i++)if(metadata_cache[i].offset==offset)return metadata_cache[i].data;
    r=&metadata_cache[metadata_next++&15u];
    if(!a->read(a->ctx,offset,r->data,size)){r->offset=0;return NULL;}
    r->offset=offset;return r->data;
}
typedef struct {const CdzAssets*a;uint32_t pos,end;uint8_t bytes[128];uint16_t at,count;} Stream;
static uint8_t byte(Stream*s){
    if(s->at==s->count){
        uint32_t remaining=s->end-s->pos;
        s->count=(uint16_t)(remaining>128u?128u:remaining);s->at=0;
        if(!s->count||!s->a->read(s->a->ctx,s->pos,s->bytes,s->count)){s->count=0;return 0;}
        s->pos+=s->count;
    }return s->bytes[s->at++];
}
static CDZ_NOINLINE void sprite_blit(const CdzAssets*a,const CdDraw*d,uint16_t id,int x,int y,int fitw,int fith,bool stretch){
    uint8_t e[16],row[320],out[128],local[16];uint32_t offset,length;int w,h,ow,oh,sy,dy=-1,flags;
    Stream stream;
    if(!a||!a->ready||id>=a->count||!a->read(a->ctx,a->directory+(uint32_t)id*16u,e,16))return;
    offset=le32(e);length=le32(e+4);w=le16(e+8);h=le16(e+10);flags=le16(e+12);
    if(w<1||w>320||h<1||h>264||offset>a->size||length>a->size-offset)return;
    ow=w;oh=h;
    if(stretch){ow=fitw;oh=fith;}
    else{
        if(fitw>0&&ow>fitw){oh=max_i(1,h*fitw/w);ow=fitw;}
        if(fith>0&&oh>fith){ow=max_i(1,ow*fith/oh);oh=fith;}
    }
    if(ow<1||oh<1)return;
    if(x>=d->w||y>=d->h||x+ow<=0||y+oh<=0)return;
    stream.a=a;stream.pos=offset;stream.end=offset+length;stream.at=stream.count=0;
    if(flags&4){int k;for(k=0;k<16;k++)local[k]=byte(&stream);}
    for(sy=0;sy<h;sy++){
        int sx=0,newdy=sy*oh/h,start,end,base,dy_end;
        if(flags&1){
            memset(row,0,(size_t)w);
            while(sx<w){uint8_t token=byte(&stream);int n=token&127;
                if(!token)break;
                if(n>w-sx)return;
                if(token&128)sx+=n;
                else if(flags&4)while(n>0){uint8_t v=byte(&stream);row[sx++]=local[v&15u];--n;if(n){row[sx++]=local[v>>4];--n;}}
                else while(n--)row[sx++]=byte(&stream);
            }
            if(sx!=w||byte(&stream)!=0)return;
        }else if(flags&4)for(sx=0;sx<w;){uint8_t v=byte(&stream);row[sx++]=local[v&15u];if(sx<w)row[sx++]=local[v>>4];}
        else for(sx=0;sx<w;sx++)row[sx]=byte(&stream);
        if(newdy==dy)continue;
        dy=newdy;
        dy_end=max_i(dy+1,(sy+1)*oh/h);
        if(y+dy_end<=0||y+dy>=d->h)continue;
        start=max_i(0,-x);end=min_i(ow,d->w-x);
        for(base=start;base<end;base+=128){int count=min_i(128,end-base),yy,j;
            if(ow==w)memcpy(out,row+base,(size_t)count);
            else for(j=0;j<count;j++)out[j]=row[(uint32_t)(base+j)*(unsigned)w/(unsigned)ow];
            for(yy=max_i(dy,-y);yy<dy_end&&y+yy<d->h;yy++){
                if(flags&2)d->span(d->ctx,(int16_t)(x+base),(int16_t)(y+yy),out,(uint16_t)count,cdz_palette);
                else for(j=0;j<count;){int first;while(j<count&&!out[j])++j;first=j;
                    while(j<count&&out[j])++j;
                    if(j>first)d->span(d->ctx,(int16_t)(x+base+first),(int16_t)(y+yy),out+first,(uint16_t)(j-first),cdz_palette);
                }
            }
        }
    }
}
static void sprite_fit(const CdzAssets*a,const CdDraw*d,uint16_t id,int x,int y,int w,int h){sprite_blit(a,d,id,x,y,w,h,false);}
static void sprite_stretch(const CdzAssets*a,const CdDraw*d,uint16_t id,int x,int y,int w,int h){sprite_blit(a,d,id,x,y,w,h,true);}
void cdz_sprite(const CdzAssets*a,const CdDraw*d,uint16_t id,int x,int y){sprite_fit(a,d,id,x,y,0,0);}
#ifndef CDZ_DISABLE_TERRAIN_CACHE
static void cache_span(void*ctx,int16_t x,int16_t y,const uint8_t*indices,uint16_t count,const uint16_t*palette){
    (void)palette;memcpy((uint8_t*)ctx+(unsigned)y*16u+(unsigned)x,indices,count);
}
#endif
static void terrain(const CdzAssets*a,const CdDraw*d,uint16_t id,int x,int y){
#ifndef CDZ_DISABLE_TERRAIN_CACHE
    static const uint16_t ids[]={CDZ_SPR_TILE_GRASS,CDZ_SPR_TILE_DIRT,CDZ_SPR_TILE_ROAD,CDZ_SPR_TILE_SAND,
        CDZ_SPR_TILE_WATER,CDZ_SPR_TILE_FLOOR,CDZ_SPR_TILE_WALL,CDZ_SPR_UI_RUST};
    unsigned index;int left=max_i(0,-x),right=min_i(16,d->w-x),top=max_i(0,-y),bottom=min_i(16,d->h-y),row;
    if(left>=right||top>=bottom)return;
    for(index=0;index<8;index++)if(ids[index]==id)break;
    if(index<8){
        uint8_t bit=(uint8_t)(1u<<index);
        if(!(terrain_tried&bit)){
            uint8_t entry[16];terrain_tried|=bit;
            if(a->read(a->ctx,a->directory+(uint32_t)id*16u,entry,16)&&le16(entry+8)==16&&le16(entry+10)==16&&(le16(entry+12)&2u)){
                CdDraw target={terrain_cache[index],16,16,NULL,cache_span};
                sprite_blit(a,&target,id,0,0,0,0,false);terrain_valid|=bit;
            }
        }
        if(terrain_valid&bit){
            for(row=top;row<bottom;row++)d->span(d->ctx,(int16_t)(x+left),(int16_t)(y+row),
                terrain_cache[index]+row*16+left,(uint16_t)(right-left),cdz_palette);
            return;
        }
    }
#endif
    cdz_sprite(a,d,id,x,y);
}

static const uint8_t *equipment_art(const CdzAssets*a,unsigned id){
    const uint8_t*p;if(!id||id>=CDZ_EQUIPMENT_ART_COUNT)return NULL;
    p=metadata(a,a->metadata[1]+(uint32_t)id*3u,3);return p&&p[0]!=255?p:NULL;
}
static uint16_t item_sprite(const CdzAssets*a,uint16_t id){
    const uint8_t*art;
    if(id<103)return (uint16_t)(CDZ_SPR_T6_A0+id);
    art=equipment_art(a,id);return art?le16(art+1):CDZ_SPR_T6_A0;
}
static uint16_t player_base(unsigned c){
    static const uint16_t skins[]={CDZ_SPR_PLAYER_SKIN_DEF_1_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_DEF_2_IDLE_DOWN,
        CDZ_SPR_PLAYER_SKIN_DEF_3_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_REDNECK_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_DOC_IDLE_DOWN,
        CDZ_SPR_PLAYER_SKIN_BOXER_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_MANIAC_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_BIKER_IDLE_DOWN,
        CDZ_SPR_PLAYER_SKIN_BANDIT_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_GANZO_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_SURVIVALIST_IDLE_DOWN,
        CDZ_SPR_PLAYER_SKIN_VETERAN_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_KATE_IDLE_DOWN,CDZ_SPR_PLAYER_SKIN_JASMINE_IDLE_DOWN,
        CDZ_SPR_PLAYER_SKIN_AIKA_IDLE_DOWN};
    return skins[c%15u];
}
static unsigned cardinal(unsigned facing){static const uint8_t dirs[]={1,1,2,2,0,0,3,3};return dirs[facing&7u];}
static uint16_t anim_frame(const CdzAssets*a,unsigned anim,unsigned dir,unsigned tick,bool moving){
    const uint8_t*v=metadata(a,a->metadata[0]+(uint32_t)anim*20u,20);dir=cardinal(dir);
    if(!v)return 0;
    return moving?(uint16_t)(le16(v+8+dir*2)+tick%(v[16+dir]?v[16+dir]:1)):le16(v+dir*2);
}
static unsigned player_anim(unsigned c){
    static const uint8_t a[]={CDZ_ANIM_T736,CDZ_ANIM_T673,CDZ_ANIM_T674,CDZ_ANIM_T735,CDZ_ANIM_T742,
        CDZ_ANIM_T739,CDZ_ANIM_T743,CDZ_ANIM_T738,CDZ_ANIM_T737,CDZ_ANIM_T744,CDZ_ANIM_T740,
        CDZ_ANIM_T741,CDZ_ANIM_T808,CDZ_ANIM_T823,CDZ_ANIM_T824};return a[c%15u];
}
static int equipment_anim(const CdzAssets*a,unsigned id){const uint8_t*p=equipment_art(a,id);return p?p[0]:-1;}
static CDZ_NOINLINE void draw_player(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a,int x,int y){
    const uint8_t order[]={CDZ_EQUIP_PANTS,CDZ_EQUIP_SHIRT,CDZ_EQUIP_VEST,CDZ_EQUIP_HEAD,CDZ_EQUIP_PACK};
    bool moving=(u->last_keys&(CDZ_KEY_UP|CDZ_KEY_DOWN|CDZ_KEY_LEFT|CDZ_KEY_RIGHT))!=0;
    unsigned i,tick=u->frame/3u;
    cdz_sprite(a,d,anim_frame(a,player_anim(g->player.character),g->player.facing,tick,moving),x,y);
    for(i=0;i<5;i++){
        int anim=equipment_anim(a,g->player.equipment[order[i]].id);
        if(anim>=0)cdz_sprite(a,d,anim_frame(a,(unsigned)anim,g->player.facing,tick,moving),x,y);
    }
    {const CdzItem*weapon=cdz_active_weapon(g);int anim=equipment_anim(a,weapon->id);
        if(anim<0)anim=equipment_anim(a,g->player.equipment[CDZ_EQUIP_MELEE].id);
        if(anim>=0)cdz_sprite(a,d,anim_frame(a,(unsigned)anim,g->player.facing,tick,moving),x,y);
    }
}
static uint16_t ground_sprite(uint8_t t){
    switch(t){case CDZ_TILE_WATER:return CDZ_SPR_TILE_WATER;case CDZ_TILE_SAND:return CDZ_SPR_TILE_SAND;
        case CDZ_TILE_ROAD:return CDZ_SPR_TILE_ROAD;case CDZ_TILE_WALL:return CDZ_SPR_TILE_WALL;
        case CDZ_TILE_FLOOR:case CDZ_TILE_DOOR:case CDZ_TILE_WINDOW:case CDZ_TILE_MILITARY:
        case CDZ_TILE_HOSPITAL:case CDZ_TILE_BUNKER:return CDZ_SPR_TILE_FLOOR;
        case CDZ_TILE_FOREST:case CDZ_TILE_TREE:return CDZ_SPR_TILE_GRASS;default:return CDZ_SPR_TILE_GRASS;}
}
static uint16_t entity_base(unsigned type){
    switch(type){case CDZ_ENTITY_FAST_INFECTED:return CDZ_SPR_ZED_FAST_SKIN1_IDLE_DOWN;
        case CDZ_ENTITY_SOLDIER_INFECTED:return CDZ_SPR_ZED_ARMY_SKIN1_IDLE_DOWN;
        case CDZ_ENTITY_CRAWLER:return CDZ_SPR_ZED_BURIED_SKIN_IDLE_DOWN;
        case CDZ_ENTITY_HEAVY_INFECTED:return CDZ_SPR_ZED_TANK_SKIN_IDLE_DOWN;
        case CDZ_ENTITY_WOLF:return CDZ_SPR_WOLF_SKIN_IDLE_DOWN;
        case CDZ_ENTITY_DEER:return CDZ_SPR_DEER_SKIN_IDLE_DOWN;
        case CDZ_ENTITY_RABBIT:return CDZ_SPR_RABBIT_SKIN_IDLE_DOWN;
        case CDZ_ENTITY_BANDIT:return CDZ_SPR_BANDIT_SKIN_IDLE_DOWN;
        case CDZ_ENTITY_NEUTRAL:return CDZ_SPR_PLAYER_SKIN_REDNECK_IDLE_DOWN;
        case CDZ_ENTITY_FRIENDLY:return CDZ_SPR_PLAYER_SKIN_VETERAN_IDLE_DOWN;
        case CDZ_ENTITY_CORPSE:return CDZ_SPR_ZED_NORMAL_SKIN1_DEAD_DIE1;
        case CDZ_ENTITY_CAR:return CDZ_SPR_CAR_VOLGA_ANIMS;
        case CDZ_ENTITY_HUMVEE:return CDZ_SPR_CAR_UAZ_ANIMS;
        case CDZ_ENTITY_TRUCK:return CDZ_SPR_CAR_TRUCK;
        default:return CDZ_SPR_ZED_NORMAL_SKIN1_IDLE_DOWN;}
}
static uint16_t entity_sprite(const CdzAssets*a,const CdzEntity*e,unsigned tick){
    static const uint8_t types[]={CDZ_ANIM_T197,CDZ_ANIM_T197,CDZ_ANIM_T394,CDZ_ANIM_T212,
        CDZ_ANIM_T716,CDZ_ANIM_T847,CDZ_ANIM_T469,CDZ_ANIM_T472,CDZ_ANIM_T609,CDZ_ANIM_T830,
        CDZ_ANIM_T735,CDZ_ANIM_T741};
    return e->type<CDZ_ENTITY_CORPSE?anim_frame(a,types[e->type],e->direction,tick,e->state!=0):entity_base(e->type);
}
typedef struct {uint16_t roof,interior,iw,ih,rw,rh;int16_t dx,dy;} BuildingArt;
static bool building_art(const CdzAssets*a,const CdzBuilding*b,BuildingArt*out){
    unsigned index=b->type==CDZ_BUILDING_CIVILIAN?12u+b->variant%8u:b->type<CDZ_BUILDING_COUNT?b->type:0u;
    const uint8_t*p=metadata(a,a->metadata[2]+(uint32_t)index*16u,16);
    if(!p)return false;
    out->roof=le16(p);out->interior=le16(p+2);out->iw=le16(p+4);out->ih=le16(p+6);
    out->rw=le16(p+8);out->rh=le16(p+10);out->dx=(int16_t)le16(p+12);out->dy=(int16_t)le16(p+14);
    return out->iw&&out->ih;
}
static CDZ_NOINLINE void world(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    int camera_x=(int)(g->player.x>>(CDZ_TILE_SHIFT-4u))-d->w/2;
    int view_h=d->h>360?d->h-96:d->h-31;
    int camera_y=(int)(g->player.y>>(CDZ_TILE_SHIFT-4u))-view_h/2-16;
    int x0=max_i(0,camera_x/16-1),y0=max_i(0,camera_y/16-1);
    int x1=min_i(CDZ_MAP_W-1,(camera_x+d->w)/16+1),y1=min_i(CDZ_MAP_H-1,(camera_y+view_h)/16+4);
    int x,y;unsigned i;uint8_t light=cdz_light(g);
    rect(d,0,0,d->w,d->h,22);
    for(y=y0;y<=y1;y++)for(x=x0;x<=x1;x++){
        uint8_t t=cdz_tile(g,x,y);int sx=x*16-camera_x,sy=y*16-camera_y;
        terrain(a,d,ground_sprite(t),sx,sy);
        if(t==CDZ_TILE_FARM){rect(d,sx,sy+4,16,2,16);rect(d,sx,sy+10,16,2,16);}
        if(t==CDZ_TILE_WALL){rect(d,sx,sy,16,2,20);rect(d,sx,sy+13,16,3,16);}
        if(t==CDZ_TILE_DOOR){rect(d,sx+3,sy,10,15,17);rect(d,sx+11,sy+8,1,1,7);}
        if(t==CDZ_TILE_WINDOW){rect(d,sx+3,sy+4,10,7,12);rect(d,sx+7,sy+4,1,7,20);}
    }
    if(g->scenario==CDZ_SCENARIO_BREACH){
        static const uint16_t gates[4][2]={{4528,1860},{2478,3742},{4530,5516},{6306,3742}};
        int sx=(4510>>(CDZ_TILE_SHIFT-4u))-camera_x,sy=(3742>>(CDZ_TILE_SHIFT-4u))-camera_y;
        cdz_sprite(a,d,CDZ_SPR_POLYGON_TARGET_BASE,sx-4,sy-3);
        cdz_sprite(a,d,CDZ_SPR_PANEL_BUTTON,sx-4,sy-10);
        for(i=0;i<4;i++)cdz_sprite(a,d,CDZ_SPR_ZED_TD_SPAWNER,
            (gates[i][0]>>(CDZ_TILE_SHIFT-4u))-camera_x-5,(gates[i][1]>>(CDZ_TILE_SHIFT-4u))-camera_y-5);
    }
    for(i=0;i<g->building_count;i++){
        const CdzBuilding*b=&g->buildings[i];int sx=b->x*16-camera_x,sy=b->y*16-camera_y;
        bool inside=(g->player.x>>CDZ_TILE_SHIFT)>b->x&&(g->player.x>>CDZ_TILE_SHIFT)<b->x+b->w-1u&&
                    (g->player.y>>CDZ_TILE_SHIFT)>b->y&&(g->player.y>>CDZ_TILE_SHIFT)<b->y+b->h-1u;
        BuildingArt art;int width=b->w*16,height=b->h*16;
        if(sx-width/2>=d->w||sx+width*2<=0||sy-height*2>=view_h||sy+height*2<=0||!building_art(a,b,&art))continue;
        if(!inside){
            sx+=(int)((int32_t)art.dx*width/art.iw);sy+=(int)((int32_t)art.dy*height/art.ih);
            width=(int)((uint32_t)art.rw*width/art.iw);height=(int)((uint32_t)art.rh*height/art.ih);
        }
        if(sx<d->w&&sy<view_h&&sx+width>0&&sy+height>0)
            sprite_stretch(a,d,inside?art.interior:art.roof,sx,sy,width,height);
    }
    for(i=0;i<CDZ_LOOT_CAP;i++)if(g->loot[i].item.id){
        const CdzLoot*l=&g->loot[i];int sx=(int)(l->x>>(CDZ_TILE_SHIFT-4u))-camera_x,sy=(int)(l->y>>(CDZ_TILE_SHIFT-4u))-camera_y;
        if(sx>-24&&sy>-24&&sx<d->w&&sy<view_h&&cdz_visible(g,l->x>>CDZ_TILE_SHIFT,l->y>>CDZ_TILE_SHIFT)){
            sprite_fit(a,d,item_sprite(a,l->item.id),sx-4,sy-4,10,10);
            if(u->high_contrast)frame(d,sx-5,sy-5,12,12,11);
        }
    }
    /* Sort without an entity-sized temporary array: each scanline band draws
       occupants, then foliage. This keeps total mutable renderer memory tiny. */
    for(y=y0;y<=y1;y++){
        for(i=0;i<CDZ_STRUCTURE_CAP;i++)if(g->structures[i].type&&g->structures[i].y==(unsigned)y){
            const CdzStructure*s=&g->structures[i];int sx=s->x*16-camera_x,sy=s->y*16-camera_y;
            uint16_t spr=CDZ_SPR_CAMPFIRE_OFF;
            switch(s->type){case CDZ_STRUCT_CAMPFIRE:spr=(uint16_t)(CDZ_SPR_FIREPLACE_ON+(u->frame/4u)%4u);break;
                case CDZ_STRUCT_TENT:spr=CDZ_SPR_B_MILITAY_TENT;break;
                case CDZ_STRUCT_WIRE:spr=CDZ_SPR_BARBERWIRE_DEPLOYED;break;
                case CDZ_STRUCT_BEAR_TRAP:spr=CDZ_SPR_BEARTRAP_DEPLOYED;break;
                case CDZ_STRUCT_LANDMINE:spr=CDZ_SPR_LANDMINE;break;
                case CDZ_STRUCT_FENCE:spr=CDZ_SPR_FENCE_HORIZONTAL;break;default:break;}
            sprite_fit(a,d,spr,sx-8,sy-8,48,48);
        }
        for(i=0;i<CDZ_ENTITY_CAP;i++)if(g->entities[i].type&&(g->entities[i].y>>CDZ_TILE_SHIFT)==(unsigned)y){
            const CdzEntity*e=&g->entities[i];int sx=(int)(e->x>>(CDZ_TILE_SHIFT-4u))-camera_x,sy=(int)(e->y>>(CDZ_TILE_SHIFT-4u))-camera_y;
            uint16_t spr=entity_sprite(a,e,u->frame/4u+i);
            if(sx>-48&&sy>-48&&sx<d->w+48&&sy<view_h+48&&cdz_entity_visible(g,(uint8_t)i)){
                cdz_sprite(a,d,spr,sx-7,sy-7);
                if(e->flags&CDZ_EF_ALERT){rect(d,sx-7,sy-15,14,2,1);rect(d,sx-7,sy-15,min_i(14,max_i(0,e->health/72)),2,10);}
                if(e->flags&CDZ_EF_QUEST)cdz_text(d,sx-2,sy-24,"!",11);
            }
        }
        if((g->player.y>>CDZ_TILE_SHIFT)==(unsigned)y){
            if(g->vehicle==CDZ_NO_ENTITY)draw_player(g,u,d,a,(int)(g->player.x>>(CDZ_TILE_SHIFT-4u))-camera_x-7,(int)(g->player.y>>(CDZ_TILE_SHIFT-4u))-camera_y-7);
        }
        for(x=x0;x<=x1;x++){
            uint8_t t=cdz_tile(g,x,y);int sx=x*16-camera_x,sy=y*16-camera_y;
            switch(t){case CDZ_TILE_TREE:cdz_sprite(a,d,CDZ_SPR_TREE_PINE,sx-4,sy-36);break;
                case CDZ_TILE_BERRY:cdz_sprite(a,d,CDZ_SPR_BERRY_BUSH,sx-4,sy-8);break;
                case CDZ_TILE_WELL:cdz_sprite(a,d,CDZ_SPR_WATERPUMP,sx+3,sy-3);break;
                case CDZ_TILE_CAR:cdz_sprite(a,d,CDZ_SPR_CAR_REGULAR_RED,sx-12,sy-16);break;
                case CDZ_TILE_BOAT:cdz_sprite(a,d,CDZ_SPR_BOAT_ARRIVE,sx-6,sy-3);break;
                case CDZ_TILE_BUNKER:sprite_fit(a,d,CDZ_SPR_BUNKER_ENTRANCE,sx-16,sy-16,48,32);break;
                default:break;}
        }
    }
    for(i=0;i<CDZ_PROJECTILE_CAP;i++)if(g->projectiles[i].life){
        const CdzProjectile*p=&g->projectiles[i];int sx=(p->x>>(CDZ_TILE_SHIFT-4u))-camera_x,sy=(p->y>>(CDZ_TILE_SHIFT-4u))-camera_y;
        int dx=(p->dx>0)-(p->dx<0),dy=(p->dy>0)-(p->dy<0),j;
        uint8_t color=p->flags&CDZ_PF_ARROW?18:p->flags&CDZ_PF_HOSTILE?10:11;
        if(sx>=0&&sx<d->w&&sy>=0&&sy<view_h)for(j=0;j<3;j++)rect(d,sx-j*dx,sy-j*dy,1,1,color);
    }
    for(i=0;i<CDZ_ENTITY_CAP;i++)if(cdz_entity_spotted(g,(uint8_t)i)){
        const CdzEntity*e=&g->entities[i];int sx=(e->x>>(CDZ_TILE_SHIFT-4u))-camera_x,sy=(e->y>>(CDZ_TILE_SHIFT-4u))-camera_y;
        sx=max_i(5,min_i(d->w-6,sx));sy=max_i(72,min_i(view_h-8,sy-12));
        rect(d,sx-2,sy-2,5,5,1);rect(d,sx-2,sy,5,1,10);rect(d,sx,sy-2,1,5,10);
    }
    if(light<80){
        /* Spatial edge darkness leaves center crisp and needs no color buffer. */
        int margin=(80-light)/2;rect(d,0,0,d->w,margin,22);rect(d,0,view_h-margin,d->w,margin,22);
        rect(d,0,margin,margin,view_h-margin*2,22);rect(d,d->w-margin,margin,margin,view_h-margin*2,22);
    }
    if(g->weather==CDZ_WEATHER_RAIN||g->weather==CDZ_WEATHER_SNOW){
        for(i=0;i<28;i++){int rx=(int)((i*43u+u->frame*3u)%(unsigned)d->w),ry=(int)((i*71u+u->frame*7u)%(unsigned)view_h);
            rect(d,rx,ry,1,g->weather==CDZ_WEATHER_RAIN?4:1,20);}
    }
}

static CDZ_NOINLINE void bar(const CdDraw*d,int x,int y,int w,uint16_t value,uint8_t color){
    rect(d,x,y,w,4,1);rect(d,x,y,max_i(0,min_i(w,(int)((uint32_t)value*(unsigned)w/1000u))),4,color);
}
static CDZ_NOINLINE void hud(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    int col=d->w/4,i;uint16_t values[]={g->player.blood,g->player.food,g->player.water,g->player.warmth};
    const uint8_t colors[]={10,15,12,11};const char*labels[]={"BLOOD","FOOD","WATER","HEAT"};
    rect(d,0,0,d->w,23,1);
    for(i=0;i<4;i++){
        cdz_text(d,i*col+5,3,labels[i],6);number(d,i*col+col-22,3,values[i]/10u,values[i]<200?10:8);
        bar(d,i*col+5,14,col-10,values[i],colors[i]);
    }
    if(!u->compact_hud){
        int yy=d->h>360?44:27;
        rect(d,4,yy,97,22,1);cdz_text(d,8,yy+3,"DAY",6);number(d,32,yy+3,g->day,8);
        cdz_text(d,50,yy+3,"ISLAND",6);number(d,91,yy+3,g->island+1u,8);
        cdz_text(d,8,yy+13,"LV",6);number(d,26,yy+13,g->player.level,11);cdz_text(d,48,yy+13,"XP",6);number(d,65,yy+13,g->player.xp,8);
        if(g->quest){rect(d,4,yy+24,97,12,1);cdz_text(d,8,yy+27,"M: MISSION",11);}
    }
    if(d->h>360){static const char*labels[]={"MENU","PACK","CRAFT","MAP","PERKS"};int width=d->w/5;
        for(i=0;i<5;i++){rect(d,i*width,24,width,16,2);frame(d,i*width,24,width,16,4);cdz_text(d,i*width+(width-text_width(labels[i]))/2,29,labels[i],7);}}
    if(g->player.status&CDZ_STATUS_BLEEDING){cdz_sprite(a,d,CDZ_SPR_GUI_BLEEDING,d->w-18,28);cdz_text(d,d->w-63,44,"BLEEDING",10);}
    if(g->player.status&CDZ_STATUS_SICK)cdz_text(d,d->w-30,55,"SICK",11);
    if(g->player.status&CDZ_STATUS_FRACTURE)cdz_text(d,d->w-54,65,"FRACTURE",11);
    if(g->player.status&CDZ_STATUS_WET)cdz_text(d,d->w-24,75,"WET",12);
    if(g->scenario==CDZ_SCENARIO_BREACH){
        int yy=d->h>360?44:27;rect(d,d->w-87,yy,83,22,1);
        cdz_text(d,d->w-82,yy+3,"WAVE",6);number(d,d->w-48,yy+3,g->wave,11);
        cdz_text(d,d->w-82,yy+13,g->wave_ready?"PREPARE":"INFECTED",7);
        if(!g->wave_ready){unsigned living=g->wave_pending;for(i=0;i<(int)CDZ_ENTITY_CAP;i++)if(g->entities[i].type&&g->entities[i].type<CDZ_ENTITY_CORPSE)++living;
            number(d,d->w-27,yy+13,living,10);}
        else {int wy=d->h>360?70:52;rect(d,d->w/2-62,wy,124,20,1);frame(d,d->w/2-62,wy,124,20,11);centered(d,wy+6,"F: START WAVE",11);}
    }else if(g->scenario==CDZ_SCENARIO_BATTLE_ROYALE){
        static const char*phase[]={"FIRST ZONE","NEXT ZONE","SHRINKING","REST"};int yy=d->h>360?44:27;
        rect(d,d->w-112,yy,108,22,1);cdz_text(d,d->w-108,yy+3,phase[g->zone.phase%4u],6);
        number(d,d->w-108,yy+13,(g->zone.timer+CDZ_TICK_HZ-1u)/CDZ_TICK_HZ,11);cdz_text(d,d->w-78,yy+13,"SEC  M:MAP",5);
        if(g->zone.phase==1||g->zone.phase==2){int32_t dx=(int32_t)g->player.x-g->zone.x,dy=(int32_t)g->player.y-g->zone.y;
            if(dx*dx+dy*dy>=(int32_t)g->zone.radius*g->zone.radius)centered(d,d->h>360?73:54,"OUTSIDE SAFE ZONE",10);}
    }else if(g->scenario==CDZ_SCENARIO_PUBLIC_ENEMY){
        int yy=d->h>360?44:27;rect(d,d->w-112,yy,108,22,1);
        cdz_text(d,d->w-108,yy+3,g->ticks<6000?"HUNT BEGINS IN":"HUNT ACTIVE",10);
        if(g->ticks<6000){number(d,d->w-108,yy+13,(6000u-g->ticks+19u)/20u,11);cdz_text(d,d->w-78,yy+13,"SECONDS",5);}
    }
    if(g->scenario==CDZ_SCENARIO_RADIATION||g->radiation){int yy=d->h>360?44:27;
        if(g->scenario==CDZ_SCENARIO_BREACH||g->scenario==CDZ_SCENARIO_BATTLE_ROYALE||g->scenario==CDZ_SCENARIO_PUBLIC_ENEMY)yy+=25;
        rect(d,d->w-112,yy,108,22,1);sprite_fit(a,d,CDZ_SPR_GUI_RADIATION,d->w-109,yy+2,15,15);
        cdz_text(d,d->w-89,yy+3,"RADIATION",6);number(d,d->w-89,yy+13,g->radiation/2u,11);cdz_text(d,d->w-66,yy+13,"%",5);
        bar(d,d->w-51,yy+15,43,(uint16_t)(g->radiation*5u),g->radiation>=100?10:11);
    }
    if(g->vehicle<CDZ_ENTITY_CAP){const CdzEntity*car=&g->entities[g->vehicle];int yy=d->h>360?83:65;
        rect(d,4,yy,97,22,1);cdz_text(d,8,yy+3,"FUEL",6);number(d,40,yy+3,car->aux,11);
        cdz_text(d,8,yy+13,"CAR",6);bar(d,32,yy+14,63,(uint16_t)(max_i(0,car->health)*1000u/1500u),15);
    }
    if(g->player.action_ticks&&g->player.action_total){
        const CdzItemDef*use=cdz_item_def(g->player.action_id&0x3fffu);
        const char*label=use?use->name:"USING ITEM";
        if((g->player.action_id&0x8000u)&&(g->player.action_id&0x7fffu)<CDZ_RECIPE_COUNT)
            label=cdz_recipe_def((CdzRecipe)(g->player.action_id&0x7fffu))->name;
        int yy=d->h-(d->h>360?115:64);
        rect(d,d->w/2-69,yy,138,20,1);
        cdz_text(d,d->w/2-62,yy+3,label,7);
        bar(d,d->w/2-62,yy+14,124,(uint16_t)(1000u-1000u*g->player.action_ticks/g->player.action_total),11);
    }
    rect(d,0,d->h-30,d->w,30,1);
    {const CdzItem*gun=cdz_active_weapon(g);const CdzItemDef*def=cdz_item_def(gun->id);
        if(def&&gun->id){sprite_fit(a,d,item_sprite(a,gun->id),5,d->h-26,30,14);cdz_text(d,40,d->h-26,def->name,7);number(d,d->w-48,d->h-26,gun->loaded,11);cdz_text(d,d->w-28,d->h-26,"RLD",6);}
        else cdz_text(d,6,d->h-26,"UNARMED - FIND A WEAPON",6);
    }
    if(u->show_help)cdz_text(d,6,d->h-12,"I PACK  C CRAFT  M MAP  P PERKS",5);
    if(d->h>360){
        rect(d,0,d->h-90,d->w,58,2);frame(d,6,d->h-84,86,48,4);
        cdz_text(d,39,d->h-80,"UP",7);cdz_text(d,9,d->h-61,"<",7);cdz_text(d,72,d->h-61,">",7);cdz_text(d,32,d->h-45,"DOWN",7);
        frame(d,101,d->h-84,d->w-207,22,4);cdz_text(d,109,d->h-76,"WEAPON",7);
        frame(d,101,d->h-59,d->w-207,23,4);cdz_text(d,109,d->h-51,"RELOAD",7);
        frame(d,d->w-98,d->h-84,44,48,4);cdz_text(d,d->w-91,d->h-62,"USE",11);
        frame(d,d->w-50,d->h-84,44,48,9);cdz_text(d,d->w-43,d->h-62,"FIRE",10);
    }
    if(u->event_timer&&u->event){const char*s=u->result?cdz_result_text((CdzResult)u->result):cdz_event_text((CdzEvent)u->event);int w=min_i(d->w-8,text_width(s)+12);
        rect(d,(d->w-w)/2,d->h-46,w,13,1);centered(d,d->h-43,s,11);}
}
static void panel(const CdDraw*d,const char*title){
    rect(d,0,0,d->w,d->h,2);frame(d,3,3,d->w-6,d->h-6,4);
    rect(d,4,4,d->w-8,22,1);cdz_text(d,11,11,title,8);cdz_text(d,d->w-25,11,"[X]",5);
    rect(d,7,29,d->w-14,1,4);
}
static CDZ_NOINLINE void menu_row(const CdDraw*d,int x,int y,int width,const char*text,bool selected,bool enabled){
    if(selected){rect(d,x-4,y-4,width,15,3);rect(d,x-4,y-4,2,15,11);}
    cdz_text(d,x+5,y,text,!enabled?4:selected?11:7);
}
static CDZ_NOINLINE void title(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    static const char*rows[]={"NEW GAME","CONTINUE","SURVIVOR RECORDS","OPTIONS","SURVIVAL GUIDE","CREDITS","QUIT"};
    int i,rowh=d->h<230?17:18,start=d->h/2-(d->h<230?24:22); (void)g;
    rect(d,0,0,d->w,d->h,22);
    cdz_sprite(a,d,CDZ_SPR_MENU_SKY,0,0);
    cdz_sprite(a,d,CDZ_SPR_MENU_CITY,0,0);
    for(i=0;i<d->w;i+=16)terrain(a,d,CDZ_SPR_UI_RUST,i,d->h-18);
    centered(d,22,"C A L C D A Y Z",8);centered(d,39,"ORIGINAL SURVIVAL",6);
    sprite_stretch(a,d,player_base(u->frame/100u),(d->w/2)-15,52,30,30);
    for(i=0;i<7;i++)menu_row(d,d->w/2-80,start+i*rowh,166,rows[i],u->selection==i,i!=1||u->has_game||u->has_save);
    centered(d,d->h-11,"ARROWS SELECT   ENTER CONFIRM",5);
}

static const char*difficulty_name(unsigned d){static const char*n[]={"NOVICE","REGULAR","VETERAN"};return n[d%3u];}
static CDZ_NOINLINE void character(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    static const char*requirements[][2]={
        {"",""},{"",""},{"",""},
        {"5 SHOTGUN KILLS","ANY SURVIVAL DIFFICULTY"},
        {"USE 6 BANDAGES","ANY SURVIVAL DIFFICULTY"},
        {"10 KILLS WITH BARE FISTS","ANY SURVIVAL DIFFICULTY"},
        {"KILL A BANDIT WITH AN AXE","REGULAR OR VETERAN SURVIVAL"},
        {"EQUIP BIKER JACKET, MOTO HELMET, PIPE WRENCH","REGULAR OR VETERAN SURVIVAL"},
        {"3 BANDIT KILLS","REGULAR OR VETERAN SURVIVAL"},
        {"4 BANDIT KILLS","VETERAN SURVIVAL"},
        {"SURVIVE TO DAY 8","VETERAN SURVIVAL"},
        {"EQUIP GORKA JACKET, PANTS AND HELMET","VETERAN SURVIVAL"},
        {"DRIVE CIVILIAN AND MILITARY VEHICLES","ISLAND 4 OR LATER - VETERAN SURVIVAL"},
        {"REACH -100 KARMA, THEN +100 KARMA","VETERAN SURVIVAL"},
        {"COMPLETE 3 SURVIVOR MISSIONS","VETERAN SURVIVAL"}};
    int y=80,i;const char*labels[]={"SURVIVOR","DIFFICULTY","SCENARIO"};
    const char*values[]={cdz_character_name((CdzCharacter)u->character),difficulty_name(u->difficulty),cdz_scenario_name((CdzScenario)u->scenario)};
    bool unlocked=u->character<3||(g->unlocks&(1UL<<u->character));
    panel(d,"NEW SURVIVOR");centered(d,39,"UP/DOWN SELECT  LEFT/RIGHT CHANGE",5);
    sprite_stretch(a,d,(uint16_t)(player_base(u->character)+4u+(u->frame/4u)%4u),d->w/2-15,48,30,30);
    for(i=0;i<3;i++){menu_row(d,15,y+i*29,d->w-30,labels[i],u->selection==i,true);cdz_text(d,105,y+i*29,values[i],i==0&&!unlocked?9:8);}
    if(unlocked)centered(d,d->h-47,"EVERY RUN BEGINS ON THE COAST",6);
    else {centered(d,d->h-59,requirements[u->character%CDZ_CHARACTER_COUNT][0],10);
        centered(d,d->h-48,requirements[u->character%CDZ_CHARACTER_COUNT][1],6);}
    centered(d,d->h-27,"ENTER: BEGIN SURVIVAL",11);
}
static CDZ_NOINLINE void inventory(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    unsigned i,cap=cdz_inventory_capacity(g);int cell=(d->w-24)/6,rowh=d->h<230?28:32,infoy=48+4*rowh+6;const CdzItem*selected;
    panel(d,"INVENTORY");cdz_text(d,12,35,u->focus?"EQUIPMENT  [X: BACKPACK]":"BACKPACK  [X: EQUIPMENT]",6);
    if(!u->focus){
        for(i=0;i<CDZ_INVENTORY_CAP;i++){
            int x=12+(int)(i%6u)*cell,y=48+(int)(i/6u)*rowh;const CdzItem*item=&g->player.inventory[i];
            rect(d,x,y,cell-4,rowh-4,i<cap?1:2);frame(d,x,y,cell-4,rowh-4,i==u->selection?11:i<cap?4:3);
            if(item->id){sprite_fit(a,d,item_sprite(a,item->id),x+5,y+3,cell-13,18);
                if(item->quantity>1)number(d,x+cell-16,y+19,item->quantity,7);
                rect(d,x+3,y+rowh-7,(cell-10)*item->condition/100,1,item->condition<25?10:15);
            }
        }
        selected=&g->player.inventory[u->selection<CDZ_INVENTORY_CAP?u->selection:0];
    }else{
        static const char*labels[]={"SHIRT","PANTS","BACKPACK","HEAD","VEST","MELEE","PRIMARY","SIDEARM"};
        for(i=0;i<CDZ_EQUIP_COUNT;i++){
            int y=48+(int)i*15;const CdzItem*item=&g->player.equipment[i];const CdzItemDef*def=cdz_item_def(item->id);
            if(i==u->selection)rect(d,9,y-3,d->w-18,16,3);
            cdz_text(d,15,y,labels[i],5);sprite_fit(a,d,item_sprite(a,item->id),81,y-3,30,13);
            cdz_text(d,116,y,def&&item->id?def->name:"EMPTY",i==u->selection?11:7);
        }
        selected=&g->player.equipment[u->selection<CDZ_EQUIP_COUNT?u->selection:0];
    }
    if(selected->id){const CdzItemDef*def=cdz_item_def(selected->id);
        if(def){cdz_text(d,12,infoy,def->name,11);cdz_text(d,12,infoy+12,"CONDITION",5);number(d,76,infoy+12,selected->condition,7);
            if(def->flags&(CDZ_IF_GUN|CDZ_IF_MELEE)){cdz_text(d,120,infoy+12,"DAMAGE",5);number(d,164,infoy+12,def->damage,7);}
            else if(selected->id==CDZ_ITEM_HEADLAMP||selected->id==CDZ_ITEM_NVG){
                cdz_text(d,120,infoy+12,selected->attachment&1u?"ON":"OFF",11);
                cdz_text(d,150,infoy+12,"BATTERY",5);number(d,199,infoy+12,selected->loaded,7);}
        }
    }else cdz_text(d,12,infoy,"EMPTY SLOT",5);
    if(d->h>260){int yy=225;cdz_text(d,12,yy,"NEARBY GROUND",6);yy+=15;
        for(i=0;i<CDZ_LOOT_CAP&&yy<d->h-40;i++){const CdzLoot*l=&g->loot[i];
            int dx=(int)(l->x>>CDZ_TILE_SHIFT)-(int)(g->player.x>>CDZ_TILE_SHIFT),dy=(int)(l->y>>CDZ_TILE_SHIFT)-(int)(g->player.y>>CDZ_TILE_SHIFT);
            if(l->item.id&&dx*dx+dy*dy<5){const CdzItemDef*def=cdz_item_def(l->item.id);
                sprite_fit(a,d,item_sprite(a,l->item.id),12,yy-2,24,13);if(def)cdz_text(d,44,yy,def->name,7);yy+=17;}}
    }
    cdz_text(d,12,d->h-24,u->focus?"ENTER ACTIONS   Q REMOVE":"ENTER ACTIONS  SPACE EQUIP  Q DROP",6);
    cdz_text(d,12,d->h-13,"E ACTIONS   X GEAR   ESC RETURN",5);
}
static CDZ_NOINLINE void item_actions(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    static const char*labels[]={"USE ITEM","EQUIP","DROP ONE","RELOAD ACTIVE WEAPON","EJECT AMMUNITION","DETACH SCOPE","DETACH SILENCER","DETACH BELT","BACK"};
    const CdzItem*item=u->context_gear?&g->player.equipment[u->context_slot<CDZ_EQUIP_COUNT?u->context_slot:0]:
        &g->player.inventory[u->context_slot<CDZ_INVENTORY_CAP?u->context_slot:0];
    const CdzItemDef*def=cdz_item_def(item->id);
    bool gun=u->context_gear&&(u->context_slot==CDZ_EQUIP_GUN||u->context_slot==CDZ_EQUIP_SIDEARM);
    unsigned i;panel(d,"ITEM ACTIONS");
    sprite_fit(a,d,item_sprite(a,item->id),12,31,27,13);cdz_text(d,48,34,def&&item->id?def->name:"EMPTY SLOT",11);
    for(i=0;i<9;i++){
        const char*label=labels[i];bool enabled=true;
        if(i==0&&u->context_gear){bool device=u->context_slot==CDZ_EQUIP_HEAD&&(item->id==CDZ_ITEM_HEADLAMP||item->id==CDZ_ITEM_NVG);
            label=gun?"SELECT THIS WEAPON":device?(item->attachment&1u?"SWITCH DEVICE OFF":"SWITCH DEVICE ON"):"USE ITEM";
            enabled=gun||device||(item->id>=CDZ_ITEM_HUNTER_KNIFE&&item->id<=CDZ_ITEM_BUTCHER_KNIFE);}
        if(i==1&&u->context_gear)label="UNEQUIP";
        if(i==2&&u->context_gear)enabled=false;
        if(i>=3&&i<=7&&!cdz_active_weapon(g)->id&&!gun)enabled=false;
        menu_row(d,19,50+(int)i*17,d->w-38,label,u->selection==i,enabled);
    }
    cdz_text(d,15,d->h-13,"ENTER ACTION   ESC BACK",5);
}

static CDZ_NOINLINE void craft(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    unsigned rows=(unsigned)(d->h-96)/20u,first=u->selection>=rows?u->selection-rows+1u:0u,i;
    panel(d,"CRAFTING");
    for(i=first;i<CDZ_RECIPE_COUNT&&i<first+rows;i++){
        const CdzRecipeDef*r=cdz_recipe_def((CdzRecipe)i);int y=40+(int)(i-first)*20;
        bool ready=cdz_inventory_count(g,r->a)>=r->a_count&&cdz_inventory_count(g,r->b)>=r->b_count;
        menu_row(d,40,y,d->w-54,r->name,i==u->selection,ready);
        sprite_fit(a,d,item_sprite(a,r->result),13,y-4,23,15);
    }
    {const CdzRecipeDef*r=cdz_recipe_def((CdzRecipe)u->selection);const CdzItemDef*ad=cdz_item_def(r->a),*bd=cdz_item_def(r->b);
        cdz_text(d,12,d->h-54,"REQUIRES",5);number(d,12,d->h-41,r->a_count,11);if(ad)cdz_text(d,28,d->h-41,ad->name,7);
        if(r->b_count){number(d,12,d->h-29,r->b_count,11);if(bd)cdz_text(d,28,d->h-29,bd->name,7);}
    }
    cdz_text(d,12,d->h-13,"ENTER CRAFT   ESC RETURN",5);
}
static CDZ_NOINLINE void perks(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    static const char*effects[]={
        "+10 PERCENTAGE POINTS HEADSHOT CHANCE",
        "SPOT SURVIVORS FROM FARTHER AWAY",
        "MOVE 10 PERCENT FASTER",
        "LESS THIRST LOSS EVERY 5 SECONDS",
        "LESS HUNGER LOSS EVERY 5 SECONDS",
        "+2 CLOTHING INSULATION",
        "+3 ROUNDS IN FOUND AMMO STACKS",
        "DOUBLE REGENERATION BELOW HALF BLOOD",
        "MORE LIKELY TO BLOCK MELEE ATTACKS",
        "MORE CRITICAL HITS; DOUBLE MELEE DAMAGE",
        "FIND AN EXTRA ITEM IN CARS AND WRECKS",
        "ANIMALS NOTICE YOU AT SHORTER RANGE",
        "+2 INSULATION WHILE INDOORS",
        "BLEEDING DRAINS HALF AS MUCH BLOOD",
        "SEE FARTHER IN DARKNESS",
        "LARGER HARVESTS; RIPE CROPS DO NOT ROT"};
    unsigned rows=(unsigned)(d->h-98)/25u,first=u->selection>=rows?u->selection-rows+1u:0u,i;
    panel(d,"SURVIVOR PERKS");cdz_text(d,12,34,"AVAILABLE POINTS",6);number(d,118,34,g->player.perk_points,11);
    for(i=first;i<CDZ_PERK_COUNT&&i<first+rows;i++){
        int y=54+(int)(i-first)*25;bool learned=(g->player.perks&(1UL<<i))!=0;
        menu_row(d,45,y,d->w-61,cdz_perk_name((CdzPerk)i),i==u->selection,true);
        sprite_fit(a,d,(uint16_t)(CDZ_SPR_GUI_PERK_ICON_DEFAULT+i),12,y-7,22,22);
        if(learned)cdz_text(d,d->w-40,y,"[+ ]",15);
    }
    cdz_text(d,12,d->h-43,effects[u->selection%CDZ_PERK_COUNT],6);
    cdz_text(d,12,d->h-29,g->player.perks&(1UL<<u->selection)?"LEARNED":g->player.perk_points?"COST: 1 PERK POINT":"GAIN EXPERIENCE FOR A PERK POINT",5);
    cdz_text(d,12,d->h-13,"ENTER LEARN   ESC RETURN",5);
}
static uint8_t map_color(unsigned t){
    static const uint8_t colors[]={13,18,14,3,3,19,17,17,17,17,12,20,11,9,21,15,15,4,20,19};
    return colors[t<CDZ_TILE_COUNT?t:0];
}
static void map_circle(const CdDraw*d,int cx,int cy,int r,int ox,int oy,int size,uint8_t color){
    int x=r,y=0,error=1-r;
    while(x>=y){int px[8]={cx+x,cx+y,cx-y,cx-x,cx-x,cx-y,cx+y,cx+x};
        int py[8]={cy+y,cy+x,cy+x,cy+y,cy-y,cy-x,cy-x,cy-y};unsigned i;
        for(i=0;i<8;i++)if(px[i]>=ox&&py[i]>=oy&&px[i]<ox+size&&py[i]<oy+size)rect(d,px[i],py[i],1,1,color);
        ++y;if(error<0)error+=2*y+1;else{--x;error+=2*(y-x)+1;}
    }
}
static CDZ_NOINLINE void map_screen(const CdzGame*g,const CdDraw*d){
    int scale=min_i((d->w-24)/128,(d->h-68)/128),x,y,ox,oy;if(scale<1)scale=1;
    panel(d,"ISLAND MAP");ox=(d->w-128*scale)/2;oy=39;
    for(y=0;y<128;y++)for(x=0;x<128;x++){
        int wx=x*(CDZ_MAP_W/128),wy=y*(CDZ_MAP_H/128);
        if(cdz_explored(g,wx,wy))rect(d,ox+x*scale,oy+y*scale,scale,scale,map_color(cdz_tile(g,wx,wy)));
        else rect(d,ox+x*scale,oy+y*scale,scale,scale,1);
    }
    if(g->scenario==CDZ_SCENARIO_BATTLE_ROYALE&&(g->zone.phase==1||g->zone.phase==2)){
        unsigned divisor=CDZ_TILE_UNIT*(CDZ_MAP_W/128);
        map_circle(d,ox+(int)((uint32_t)g->zone.x*scale/divisor),oy+(int)((uint32_t)g->zone.y*scale/divisor),
            (int)((uint32_t)g->zone.radius*scale/divisor),ox,oy,128*scale,8);
        map_circle(d,ox+(int)((uint32_t)g->zone.target_x*scale/divisor),oy+(int)((uint32_t)g->zone.target_y*scale/divisor),
            (int)((uint32_t)g->zone.target_radius*scale/divisor),ox,oy,128*scale,11);
    }
    if(g->quest==2){unsigned i;for(i=0;i<CDZ_LOOT_CAP;i++)if(g->loot[i].item.id==CDZ_ITEM_CASE){
        x=ox+(int)((uint32_t)g->loot[i].x*scale/(CDZ_TILE_UNIT*(CDZ_MAP_W/128)));
        y=oy+(int)((uint32_t)g->loot[i].y*scale/(CDZ_TILE_UNIT*(CDZ_MAP_W/128)));
        rect(d,x-2,y,5,1,11);rect(d,x,y-2,1,5,11);}}
    {unsigned i;for(i=0;i<CDZ_ENTITY_CAP;i++)if(cdz_entity_spotted(g,(uint8_t)i)){
        x=ox+(int)((uint32_t)g->entities[i].x*scale/(CDZ_TILE_UNIT*(CDZ_MAP_W/128)));
        y=oy+(int)((uint32_t)g->entities[i].y*scale/(CDZ_TILE_UNIT*(CDZ_MAP_W/128)));
        rect(d,x-1,y-1,3,3,10);}}
    frame(d,ox-1,oy-1,128*scale+2,128*scale+2,4);
    x=ox+(int)(g->player.x>>CDZ_TILE_SHIFT)*scale/(CDZ_MAP_W/128);y=oy+(int)(g->player.y>>CDZ_TILE_SHIFT)*scale/(CDZ_MAP_H/128);rect(d,x-2,y-2,5,5,8);rect(d,x,y,1,1,10);
    if(g->quest){const char*goal=g->quest==1?"BRING A BANDAGE TO A SURVIVOR":g->quest==2?"FIND CASE (+), RETURN TO SURVIVOR":
            g->player.bandit_kills>g->quest_timer?"RETURN TO A SURVIVOR":"MISSION: KILL ONE BANDIT";
        cdz_text(d,12,d->h-35,goal,11);
    }else{cdz_text(d,12,d->h-35,"ISLAND",5);number(d,55,d->h-35,g->island+1u,8);cdz_text(d,83,d->h-35,"DAY",5);number(d,108,d->h-35,g->day,8);}
    cdz_text(d,12,d->h-22,g->scenario==CDZ_SCENARIO_BATTLE_ROYALE?"WHITE: SAFE ZONE   GOLD: NEXT ZONE":"ENTER: REPAIR / TRAVEL AT BOAT",6);
    cdz_text(d,12,d->h-11,"EXPLORE TO REVEAL THE COAST",5);
}

static CDZ_NOINLINE void help(const CdzUi*u,const CdDraw*d){
    static const char*pages[]={
        "MOVE: ARROW KEYS\nFIRE: SPACE / ACTION KEY\nINTERACT OR PICK UP: E / ENTER\nRELOAD: R    MELEE: F\nX: SWITCH PRIMARY / SIDEARM\n\nI: INVENTORY    C: CRAFTING\nM: MAP          P: PERKS\nESC: PAUSE OR BACK\nF5: SAVE        F9: LOAD",
        "BLOOD IS YOUR LIFE. BANDAGE\nBLEEDING BEFORE IT DRAINS.\n\nKEEP FOOD AND WATER ABOVE ZERO.\nA WATER PUMP REFILLS BOTTLES.\n\nRAIN AND NIGHT LOWER WARMTH.\nCLOTHING, SHELTER AND FIRE HELP.\n\nRAW MEAT CAN MAKE YOU SICK.\nCOOK IT BESIDE A CAMPFIRE.",
        "OPEN THE INVENTORY WITH I.\nARROWS SELECT A SLOT.\nENTER OPENS ITEM ACTIONS.\nSPACE EQUIPS. Q DROPS ONE.\nX SWITCHES TO EQUIPMENT.\nE ALSO OPENS ITEM ACTIONS.\n\nBETTER CLOTHES ADD STORAGE.\nREPAIR WORN CLOTHES AND GUNS.\n\nC: CRAFT WITH FOUND MATERIALS.",
        "SOUND ATTRACTS THE INFECTED.\nMOVE QUIETLY TO AVOID A FIGHT.\nGUNSHOTS REACH MUCH FARTHER.\n\nSTAND STILL TO AIM BETTER.\nWATCH THE MAGAZINE AND RELOAD.\n\nSOLDIERS, RUNNERS AND HEAVIES\nNEED DIFFERENT TACTICS.\n\nBANDITS USE GUNS. SURVIVORS\nMAY TRADE OR OFFER A MISSION.",
        "SEARCH TOWNS FOR SUPPLIES.\nMILITARY SITES HOLD GOOD GEAR.\n\nBUILD A CAMP WITH A FIRE AND\nTENT. DROPS BESIDE TENTS STAY.\nPLANT SEEDS AND HUNT FOR FOOD.\n\nFIND THE BOAT TO TRAVEL ON.\nIT MAY NEED WOOD, TAPE OR FUEL.\n\nGAIN EXPERIENCE TO UNLOCK\nSURVIVAL PERKS WITH P."};
    panel(d,"SURVIVAL GUIDE");cdz_text(d,12,41,pages[u->selection%5u],7);
    cdz_text(d,12,d->h-23,"LEFT / RIGHT: PAGE",5);number(d,d->w-38,d->h-23,u->selection+1u,11);cdz_text(d,d->w-30,d->h-23,"/5",5);
    cdz_text(d,12,d->h-12,"ESC: RETURN",5);
}
static CDZ_NOINLINE void options(const CdzUi*u,const CdDraw*d){
    static const char*labels[]={"COMPACT HUD","HIGH CONTRAST LOOT","CONTROL HINTS","NEW GAME DIFFICULTY"};
    const char*values[]={u->compact_hud?"ON":"OFF",u->high_contrast?"ON":"OFF",u->show_help?"ON":"OFF",difficulty_name(u->difficulty)};
    int i;panel(d,"OPTIONS");for(i=0;i<4;i++){int y=47+i*27;menu_row(d,15,y,d->w-30,labels[i],u->selection==i,true);cdz_text(d,d->w-75,y,values[i],11);}
    cdz_text(d,15,d->h-23,"ENTER / LEFT / RIGHT: CHANGE",5);cdz_text(d,15,d->h-12,"ESC: RETURN",5);
}
static CDZ_NOINLINE void records(const CdzGame*g,const CdDraw*d){
    panel(d,"SURVIVOR RECORDS");cdz_text(d,18,48,"BEST SURVIVAL: MINUTES",6);number(d,210,48,g->best_ticks/(CDZ_TICK_HZ*60u),11);
    cdz_text(d,18,70,"TOTAL KILLS",6);number(d,210,70,g->total_kills,8);cdz_text(d,18,92,"DEATHS",6);number(d,210,92,g->deaths,8);
    cdz_text(d,18,125,"CURRENT RUN",5);cdz_text(d,18,145,"INFECTED",6);number(d,130,145,g->player.kills,8);
    cdz_text(d,18,160,"BANDITS",6);number(d,130,160,g->player.bandit_kills,8);cdz_text(d,18,175,"ANIMALS",6);number(d,130,175,g->player.animal_kills,8);
    cdz_text(d,18,d->h-16,"ESC: RETURN",5);
}
static CDZ_NOINLINE void death(const CdzGame*g,const CdDraw*d){
    static const char*causes[]={"THE WASTELAND","THE INFECTED","A BANDIT","A WOLF","STARVATION","DEHYDRATION","THE COLD","BLOOD LOSS","DISEASE","AN EXPLOSION"};
    panel(d,"YOU DIED");centered(d,55,"YOUR STORY ENDS HERE",10);centered(d,77,causes[g->death_cause<10?g->death_cause:0],6);
    cdz_text(d,55,110,"MINUTES SURVIVED",6);number(d,190,110,g->ticks/(CDZ_TICK_HZ*60u),8);
    cdz_text(d,55,128,"INFECTED KILLED",6);number(d,190,128,g->player.kills,8);
    cdz_text(d,55,146,"ISLAND REACHED",6);number(d,190,146,g->island+1u,8);
    centered(d,d->h-36,"ENTER: A NEW SURVIVOR",11);centered(d,d->h-19,"ESC: RETURN",5);
}
void cdz_render(const CdzGame*g,const CdzUi*u,const CdDraw*d,const CdzAssets*a){
    int i;if(!g||!u||!d||!d->fill||!d->span||d->w<128||d->h<128)return;
    if(!a||!a->ready){panel(d,"CALCDAYZ");centered(d,60,"ORIGINAL ART PACK REQUIRED",11);centered(d,83,"INSTALL CALCDAYZ.CDZA",7);centered(d,106,"SEE THE INSTALL GUIDE",5);return;}
    switch(u->screen){
        case CDZ_SCREEN_TITLE:title(g,u,d,a);break;
        case CDZ_SCREEN_PLAY:world(g,u,d,a);hud(g,u,d,a);break;
        case CDZ_SCREEN_INVENTORY:inventory(g,u,d,a);break;
        case CDZ_SCREEN_ITEM_ACTIONS:item_actions(g,u,d,a);break;
        case CDZ_SCREEN_CRAFT:craft(g,u,d,a);break;
        case CDZ_SCREEN_PERKS:perks(g,u,d,a);break;
        case CDZ_SCREEN_MAP:map_screen(g,d);break;
        case CDZ_SCREEN_CHARACTER:character(g,u,d,a);break;
        case CDZ_SCREEN_OPTIONS:options(u,d);break;
        case CDZ_SCREEN_HELP:help(u,d);break;
        case CDZ_SCREEN_ACHIEVEMENTS:records(g,d);break;
        case CDZ_SCREEN_DEATH:death(g,d);break;
        case CDZ_SCREEN_CREDITS:
            panel(d,"CREDITS");cdz_text(d,18,47,"CALCDAYZ\nNATIVE C11 CALCULATOR EDITION\n\nORIGINAL MINI DAYZ\nBOHEMIA INTERACTIVE\n\nARTWORK AND GAME NAMES REMAIN\nPROPERTY OF THEIR CREATORS.\n\nINDEPENDENT NATIVE ENGINE.\nNO CONSTRUCT RUNTIME.\n\nESC: RETURN",7);break;
        case CDZ_SCREEN_PAUSE:{
            static const char*rows[]={"RESUME","SAVE GAME","LOAD GAME","OPTIONS","SURVIVAL GUIDE","MAIN MENU","QUIT"};
            panel(d,"PAUSED");for(i=0;i<7;i++)menu_row(d,45,44+i*18,d->w-90,rows[i],i==u->selection,i!=2||u->has_save);break;}
        default:panel(d,"CALCDAYZ");break;
    }
    if(u->screen!=CDZ_SCREEN_PLAY&&u->event_timer&&u->event){const char*s=u->result?cdz_result_text((CdzResult)u->result):cdz_event_text((CdzEvent)u->event);rect(d,5,d->h-39,d->w-10,13,1);centered(d,d->h-36,s,11);}
}
