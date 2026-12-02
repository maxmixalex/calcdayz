#include "internal.h"

/* Integer ballistic motion. At Q6 a source pixel occupies two units, hence a
 * 20 Hz velocity is source pixels/second divided by ten. Swept collision
 * prevents fast bullets tunnelling through actors or one-cell walls. */
static uint16_t root32(uint32_t value) {
    uint32_t result=0,bit=1UL<<30;
    while(bit>value)bit>>=2;
    while(bit) {
        if(value>=result+bit){value-=result+bit;result=(result>>1)+bit;}
        else result>>=1;
        bit>>=2;
    }
    return(uint16_t)result;
}
static int sine(unsigned quarter) {
    static const uint16_t table[]={
        0,572,1144,1715,2286,2856,3425,3993,4560,5126,5690,6252,6813,
        7371,7927,8481,9032,9580,10126,10668,11207,11743,12275,12803,13328,13848,
        14364,14876,15383,15886,16383,16876,17364,17846,18323,18794,19260,19720,20173,
        20621,21062,21497,21925,22347,22762,23170,23571,23964,24351,24730,25101,25465,
        25821,26169,26509,26841,27165,27481,27788,28087,28377,28659,28932,29196,29451,
        29697,29934,30162,30381,30591,30791,30982,31163,31335,31498,31650,31794,31927,
        32051,32165,32269,32364,32448,32523,32587,32642,32687,32722,32747,32762,32767,
    };
    unsigned degree=quarter/4u,part=quarter%4u;
    if(degree>=90)return 32767;
    return(int)(table[degree]+((unsigned)(table[degree+1]-table[degree])*part)/4u);
}
int cdz_projectile_launch(CdzGame *g,uint16_t x,uint16_t y,int tx,int ty,
    uint16_t weapon,uint16_t damage,uint8_t spread,uint8_t owner,uint8_t flags) {
    const CdzBallisticDef *definition=cdz_ballistic_def(weapon);
    int vx=tx-(int)x,vy=ty-(int)y,error,ss,cs,rx,ry;
    uint16_t length,speed;unsigned i;
    if(!definition||!definition->life)return 0;
    for(i=0;i<CDZ_PROJECTILE_CAP;i++)if(!g->projectiles[i].life)break;
    if(i==CDZ_PROJECTILE_CAP)return 0;
    length=root32((uint32_t)((int32_t)vx*vx)+(uint32_t)((int32_t)vy*vy));
    if(!length){vx=1;vy=0;length=1;}
    speed=(uint16_t)((definition->speed+5u)/10u);
    vx=(int)((int32_t)vx*speed/length);vy=(int)((int32_t)vy*speed/length);
    error=(int)cdz_random(g,(uint16_t)(spread*2u+1u))-spread;
    ss=sine((unsigned)(error<0?-error:error));
    if(error<0)ss=-ss;
    cs=sine(360u-(unsigned)(error<0?-error:error));
    rx=(int)(((int32_t)vx*cs-(int32_t)vy*ss)/32767);
    ry=(int)(((int32_t)vx*ss+(int32_t)vy*cs)/32767);
    g->projectiles[i]=(CdzProjectile){x,y,(int16_t)rx,(int16_t)ry,damage,weapon,definition->life,(uint16_t)(definition->range*2u),owner,flags};
    return 1;
}
static int segment_hit(int x,int y,int nx,int ny,int cx,int cy,unsigned radius,unsigned *fraction) {
    int minx=x<nx?x:nx,maxx=x>nx?x:nx,miny=y<ny?y:ny,maxy=y>ny?y:ny;
    int dx=nx-x,dy=ny-y,px,py;int32_t dot,length;
    if(cx<minx-(int)radius||cx>maxx+(int)radius||cy<miny-(int)radius||cy>maxy+(int)radius)return 0;
    length=(int32_t)dx*dx+(int32_t)dy*dy;
    dot=(int32_t)(cx-x)*dx+(int32_t)(cy-y)*dy;
    if(dot<0)dot=0;
    if(dot>length)dot=length;
    *fraction=length?(unsigned)(dot*256/length):0;
    px=x+(int)((int32_t)dx*(int32_t)(*fraction)/256)-cx;
    py=y+(int)((int32_t)dy*(int32_t)(*fraction)/256)-cy;
    return (uint32_t)((int32_t)px*px+(int32_t)py*py)<=radius*radius;
}
static void impact(CdzGame *g,CdzProjectile *bullet,uint8_t index) {
    CdzEntity *e=&g->entities[index];uint8_t before=e->type;
    uint16_t damage=bullet->damage;const CdzItemDef *d=cdz_item_def(bullet->weapon);
    int player=bullet->owner==CDZ_NO_ENTITY;
    if(player) {
        const CdzBallisticDef *bd=cdz_ballistic_def(bullet->weapon);
        unsigned travelled=bd?(unsigned)bd->range*2u-bullet->remaining:720u;
        unsigned chance=travelled<200u?20u:travelled<440u?10u:5u;
        static const uint8_t bonus[]={0,5,10,15,20,25,30,40};
        unsigned variance=damage/4u;
        if(CDZ_HAS_PERK(g,CDZ_PERK_SHARPSHOOTER))chance+=10;
        chance+=bonus[(bullet->flags&CDZ_PF_BONUS_MASK)>>4];
        /* Only fully aimed non-shotgun projectiles qualify. Source rounding
           leaves a half-percent endpoint below the integer threshold. */
        int critical=(bullet->flags&CDZ_PF_AIMED)&&cdz_random(g,200)<chance*2u-1u;
        damage=(uint16_t)(damage-variance+cdz_random(g,(uint16_t)(variance*2u+1u)));
        if(critical){damage=(uint16_t)(damage*3u);bullet->flags|=CDZ_PF_HEADSHOT;}
    }
    if(before==CDZ_ENTITY_SOLDIER_INFECTED)damage=(uint16_t)(damage*3u/4u);
    cdz_entity_damage(g,index,damage,player);
    if(player&&before<=CDZ_ENTITY_HEAVY_INFECTED&&e->type==CDZ_ENTITY_CORPSE) {
        uint16_t weapon=bullet->weapon;
        if(d&&d->ammo==CDZ_ITEM_AMMO12)++g->shotgun_kills;
        if((bullet->flags&CDZ_PF_HEADSHOT)&&(weapon==CDZ_ITEM_MOSIN||weapon==CDZ_ITEM_SKS||weapon==CDZ_ITEM_SVD||weapon==CDZ_ITEM_REPEATER||weapon==CDZ_ITEM_SV98)) {
            ++g->headshots;
            if(g->difficulty==CDZ_VETERAN&&g->scenario==CDZ_SCENARIO_SURVIVAL&&g->total_rifle_headshots<65535)++g->total_rifle_headshots;
        }
        if(g->difficulty>=CDZ_REGULAR&&g->scenario==CDZ_SCENARIO_SURVIVAL&&d) {
            if(d->equip==CDZ_EQUIP_SIDEARM&&g->total_pistol_kills<65535)++g->total_pistol_kills;
            if(d->ammo==CDZ_ITEM_AMMO12&&g->total_shotgun_kills<65535)++g->total_shotgun_kills;
            if(((weapon>=158&&weapon<=162)||weapon==169||(weapon>=173&&weapon<=175)||
                (weapon>=177&&weapon<=179)||(weapon>=183&&weapon<=185)||weapon==187)&&g->total_auto_kills<65535)++g->total_auto_kills;
        }
    }
    if(player){cdz_event(g,CDZ_EVENT_HIT,bullet->weapon,damage);cdz_check_unlocks(g);}
}
void cdz_projectile_tick(CdzGame *g) {
    unsigned i,j;
    for(i=0;i<CDZ_PROJECTILE_CAP;i++) {
        CdzProjectile *b=&g->projectiles[i];unsigned stop=257,hit=CDZ_NO_ENTITY,step,steps,player_hit=0;
        int nx,ny,ax,ay,dx,dy,ended=0,prev_x,prev_y;unsigned speed;
        if(!b->life)continue;
        dx=b->dx;dy=b->dy;
        speed=root32((uint32_t)((int32_t)dx*dx)+(uint32_t)((int32_t)dy*dy));
        if(speed>b->remaining&&speed){dx=(int)((int32_t)dx*b->remaining/(int32_t)speed);dy=(int)((int32_t)dy*b->remaining/(int32_t)speed);speed=b->remaining;}
        nx=(int)b->x+dx;ny=(int)b->y+dy;
        ax=dx<0?-dx:dx;ay=dy<0?-dy:dy;
        prev_x=b->x>>CDZ_TILE_SHIFT;prev_y=b->y>>CDZ_TILE_SHIFT;
        steps=(unsigned)((ax>ay?ax:ay)/32+1);
        for(step=1;step<=steps;step++) {
            int x=(int)b->x+(int)((int32_t)dx*(int32_t)step/(int32_t)steps);
            int y=(int)b->y+(int)((int32_t)dy*(int32_t)step/(int32_t)steps);
            int tile_x=x>>CDZ_TILE_SHIFT,tile_y=y>>CDZ_TILE_SHIFT;
            uint8_t tile=cdz_tile(g,tile_x,tile_y);
            int block=x<0||y<0||x>=32768||y>=32768||tile==CDZ_TILE_WALL||tile==CDZ_TILE_TREE||tile==CDZ_TILE_ROCK||tile==CDZ_TILE_CAR||tile==CDZ_TILE_WRECK;
            if(tile==CDZ_TILE_TREE||(tile==CDZ_TILE_WALL&&g->bunker)) {
                const CdzBallisticDef *d=cdz_ballistic_def(b->weapon);
                unsigned travelled=d?(unsigned)d->range*2u-b->remaining+speed*step/steps:720;
                if(tile_x==prev_x&&tile_y==prev_y)block=0;
                else block=travelled>=440u||(travelled>=200u&&cdz_random(g,2)==0);
            }
            prev_x=tile_x;prev_y=tile_y;
            if(block){stop=step*256u/steps;ended=1;break;}

        }
        for(j=0;j<CDZ_ENTITY_CAP;j++) {
            CdzEntity *e=&g->entities[j];unsigned fraction;
            if(!e->type||e->type==CDZ_ENTITY_CORPSE||e->type>=CDZ_ENTITY_CAR||j==b->owner)continue;
            if(b->owner!=CDZ_NO_ENTITY) {
                if(b->flags&CDZ_PF_HOSTILE) {if(e->type==CDZ_ENTITY_BANDIT)continue;}
                else if(e->type==CDZ_ENTITY_NEUTRAL||e->type==CDZ_ENTITY_FRIENDLY)continue;
            }
            if(segment_hit(b->x,b->y,nx,ny,e->x,e->y,24,&fraction)&&fraction<stop){stop=fraction;hit=j;ended=1;}
        }
        if((b->flags&CDZ_PF_HOSTILE)&&b->owner!=CDZ_NO_ENTITY) {
            unsigned fraction;
            if(segment_hit(b->x,b->y,nx,ny,g->player.x,g->player.y,24,&fraction)&&fraction<stop){stop=fraction;hit=CDZ_NO_ENTITY;player_hit=1;ended=1;}
        }
        if(ended){nx=(int)b->x+(int)((int32_t)dx*(int32_t)stop/256);ny=(int)b->y+(int)((int32_t)dy*(int32_t)stop/256);}
        if(nx<0)nx=0;
        if(nx>=32768)nx=32767;
        if(ny<0)ny=0;
        if(ny>=32768)ny=32767;
        b->x=(uint16_t)nx;b->y=(uint16_t)ny;
        unsigned moved=ended?speed*stop/256u:speed;
        b->remaining=(uint16_t)(b->remaining>moved?b->remaining-moved:0);
        if(hit!=CDZ_NO_ENTITY)impact(g,b,(uint8_t)hit);
        if(player_hit)cdz_player_damage(g,b->damage,CDZ_DEATH_BANDIT,2);
        if(!--b->life||!b->remaining)ended=1;
        if(ended) {
            if(b->flags&CDZ_PF_ARROW)(void)cdz_loot_spawn(g,cdz_make_item((b->flags&CDZ_PF_COMPOSITE)?CDZ_ITEM_COMPOSITE_ARROW:CDZ_ITEM_ARROWS,1,100),b->x,b->y,1);
            memset(b,0,sizeof(*b));
        }
    }
}
