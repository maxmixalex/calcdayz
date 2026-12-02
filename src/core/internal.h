#ifndef CDZ_INTERNAL_H
#define CDZ_INTERNAL_H
#include "cdz/game.h"
#include <string.h>
#define CDZ_BIT_GET(a,i) (((a)[(i)>>3] >> ((i)&7)) & 1u)
#define CDZ_BIT_SET(a,i) ((a)[(i)>>3] |= (uint8_t)(1u << ((i)&7)))
#define CDZ_CELL_INDEX(x,y) (((unsigned)(y)>>2)*CDZ_COARSE_W+((unsigned)(x)>>2))
#define CDZ_SOURCE_PX(n) ((n)*2)
#define CDZ_INTERACT_RANGE CDZ_SOURCE_PX(70)
#define CDZ_CENTER(x) ((uint16_t)((x)*CDZ_TILE_UNIT+CDZ_TILE_UNIT/2))
#define CDZ_HAS_PERK(g,p) (((g)->player.perks >> (p)) & 1u)
uint32_t cdz_rng(CdzGame *g);
uint16_t cdz_random(CdzGame *g, uint16_t limit);
void cdz_event(CdzGame *g, CdzEvent event, uint16_t item, uint16_t value);
void cdz_world_generate(CdzGame *g);
int cdz_line_clear(const CdzGame *g, int x0,int y0,int x1,int y1);
int cdz_position_free(const CdzGame *g, int x, int y);
int cdz_nearest_free(const CdzGame *g,uint16_t *x,uint16_t *y);
void cdz_move(CdzGame *g, uint16_t *x,uint16_t *y,int dx,int dy);
int cdz_distance(uint16_t ax,uint16_t ay,uint16_t bx,uint16_t by);
uint8_t cdz_spawn(CdzGame *g,uint8_t type,uint16_t x,uint16_t y);
int cdz_loot_spawn(CdzGame *g,CdzItem item,uint16_t x,uint16_t y,uint8_t flags);
CdzItem cdz_make_item(uint16_t id,uint8_t quantity,uint8_t condition);
uint16_t cdz_pick_loot(CdzGame *g,uint8_t group);
int cdz_take(CdzGame *g,uint16_t id,uint8_t quantity);
int cdz_has_tool(const CdzGame *g,uint16_t id);
void cdz_compact_inventory(CdzGame *g);
void cdz_player_damage(CdzGame *g,uint16_t damage,CdzDeath cause,int bleed);
void cdz_entity_damage(CdzGame *g,uint8_t index,uint16_t damage,int player_hit);
void cdz_ai_tick(CdzGame *g);
int cdz_projectile_launch(CdzGame *g,uint16_t x,uint16_t y,int tx,int ty,
    uint16_t weapon,uint16_t damage,uint8_t spread,uint8_t owner,uint8_t flags);
void cdz_projectile_tick(CdzGame *g);
void cdz_combat(CdzGame *g,const CdzInput *input);
void cdz_environment(CdzGame *g);
void cdz_add_xp(CdzGame *g,uint16_t xp);
void cdz_check_unlocks(CdzGame *g);
void cdz_reveal(CdzGame *g);
int cdz_near_fire(const CdzGame *g);
void cdz_structure_tick(CdzGame *g);
int cdz_deploy(CdzGame *g,uint8_t type,uint16_t item,uint16_t timer);
void cdz_check_capacity(CdzGame *g);
void cdz_finish_use(CdzGame *g);
CdzResult cdz_interact_now(CdzGame *g,int schedule_actions);
void cdz_stream_location(CdzGame *g);
uint8_t cdz_wildlife(CdzGame *g);
void cdz_scenario_init(CdzGame *g);
void cdz_scenario_tick(CdzGame *g);
void cdz_scenario_second(CdzGame *g);
int cdz_scenario_respawn(CdzGame *g);
#endif
