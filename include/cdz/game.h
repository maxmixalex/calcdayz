#ifndef CDZ_GAME_H
#define CDZ_GAME_H

/* CalcDayZ: portable deterministic 20 Hz game model. No heap, float or OS APIs. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CDZ_VERSION_MAJOR 1u
#define CDZ_TICK_HZ 20u
#define CDZ_TILE_SHIFT 6u
#define CDZ_TILE_UNIT 64u
#define CDZ_MAP_W 512u
#define CDZ_MAP_H 512u
#define CDZ_MAP_CELLS ((uint32_t)CDZ_MAP_W * CDZ_MAP_H)
#define CDZ_COARSE_W 128u
#define CDZ_COARSE_CELLS (CDZ_COARSE_W * CDZ_COARSE_W)
#define CDZ_LOCATION_W 16u
#define CDZ_LOCATION_TILES 32u
#define CDZ_LOCATION_CAP 256u
#define CDZ_BUILDING_CAP 255u
#define CDZ_ENTITY_CAP 96u
#define CDZ_PROJECTILE_CAP 64u
#define CDZ_LOOT_CAP 128u
#define CDZ_STRUCTURE_CAP 48u
#define CDZ_INVENTORY_CAP 24u
#define CDZ_DAY_TICKS (CDZ_TICK_HZ * 60u * 16u)
#define CDZ_SAVE_MAX 32768u
#define CDZ_NO_ENTITY 255u

typedef enum {
    CDZ_TILE_WATER, CDZ_TILE_SAND, CDZ_TILE_GRASS, CDZ_TILE_FOREST,
    CDZ_TILE_TREE, CDZ_TILE_ROAD, CDZ_TILE_WALL, CDZ_TILE_FLOOR,
    CDZ_TILE_DOOR, CDZ_TILE_WINDOW, CDZ_TILE_WELL, CDZ_TILE_CAR,
    CDZ_TILE_BOAT, CDZ_TILE_MILITARY, CDZ_TILE_HOSPITAL, CDZ_TILE_FARM,
    CDZ_TILE_BERRY, CDZ_TILE_ROCK, CDZ_TILE_BUNKER, CDZ_TILE_WRECK,
    CDZ_TILE_COUNT
} CdzTile;

/* Stable source item identifiers; sparse IDs deliberately match the reference. */
typedef enum {
    CDZ_ITEM_NONE=0, CDZ_ITEM_BEANS=1, CDZ_ITEM_TUNA=2, CDZ_ITEM_BACON=3,
    CDZ_ITEM_RICE=4, CDZ_ITEM_TOMATO=5, CDZ_ITEM_APPLE=6, CDZ_ITEM_BANANA=7,
    CDZ_ITEM_PIPSI=8, CDZ_ITEM_SPITE=9, CDZ_ITEM_KVAS=10,
    CDZ_ITEM_AMMO556=11, CDZ_ITEM_AMMO45=12, CDZ_ITEM_AMMO762=13,
    CDZ_ITEM_AMMO76239=14, CDZ_ITEM_AMMO545=15, CDZ_ITEM_AMMO357=16,
    CDZ_ITEM_AMMO12=17, CDZ_ITEM_BANDAGE=18, CDZ_ITEM_BLOOD_BAG=19,
    CDZ_ITEM_FLARE=20, CDZ_ITEM_GRENADE=21, CDZ_ITEM_BATTERY=22,
    CDZ_ITEM_CAMPFIRE_KIT=23, CDZ_ITEM_MATCHES=24, CDZ_ITEM_WHISKEY=25,
    CDZ_ITEM_RAGS=26, CDZ_ITEM_CRANBERRY=27, CDZ_ITEM_SALINE=28,
    CDZ_ITEM_VITAMINS=29, CDZ_ITEM_COLA=30, CDZ_ITEM_ZUCCHINI=31,
    CDZ_ITEM_PEPPER=32, CDZ_ITEM_ORANGE=33, CDZ_ITEM_HEATPACK=34,
    CDZ_ITEM_SEWING_KIT=35, CDZ_ITEM_CLEANING_KIT=36,
    CDZ_ITEM_ASHWOOD=37, CDZ_ITEM_STICKS=38, CDZ_ITEM_DUCT_TAPE=39,
    CDZ_ITEM_BURLAP=40, CDZ_ITEM_ROPE=41, CDZ_ITEM_HUNTER_KNIFE=42,
    CDZ_ITEM_ARMY_KNIFE=43, CDZ_ITEM_BUTCHER_KNIFE=44, CDZ_ITEM_MORPHINE=45,
    CDZ_ITEM_TETRACYCLINE=46, CDZ_ITEM_TOMATO_SEEDS=47,
    CDZ_ITEM_PEPPER_SEEDS=48, CDZ_ITEM_PAPER=49, CDZ_ITEM_WOOD=50,
    CDZ_ITEM_ARROWS=51, CDZ_ITEM_COMPOSITE_ARROW=52, CDZ_ITEM_GASOLINE=53,
    CDZ_ITEM_WATER_BOTTLE=54, CDZ_ITEM_CANTEEN=55, CDZ_ITEM_LANDMINE=56,
    CDZ_ITEM_BEAR_TRAP=57, CDZ_ITEM_AMMO22=58, CDZ_ITEM_TOOLBOX=59,
    CDZ_ITEM_RAW_STEAK=60, CDZ_ITEM_COOKED_STEAK=61, CDZ_ITEM_NUKO=62,
    CDZ_ITEM_ENERGY_DRINK=63, CDZ_ITEM_ZUCCHINI_SEEDS=68, CDZ_ITEM_AMMO9=69,
    CDZ_ITEM_BARBED_WIRE=70, CDZ_ITEM_RABBIT_MEAT=71,
    CDZ_ITEM_COOKED_RABBIT=72, CDZ_ITEM_CLOUDBERRY=73, CDZ_ITEM_BILBERRY=74,
    CDZ_ITEM_RADIO=75, CDZ_ITEM_RDS=76, CDZ_ITEM_PU=77, CDZ_ITEM_PSO=78,
    CDZ_ITEM_ACOG=79, CDZ_ITEM_SILENCER545=80, CDZ_ITEM_SILENCER556=81,
    CDZ_ITEM_HACKSAW=82, CDZ_ITEM_BANDOLIER=83,
    CDZ_ITEM_MRE=85, CDZ_ITEM_SPINNING_ROD=86, CDZ_ITEM_FISHING_ROD=87,
    CDZ_ITEM_CASE=88, CDZ_ITEM_MAGPULL=89, CDZ_ITEM_CHOKE=90,
    CDZ_ITEM_HERRING=91, CDZ_ITEM_SALMON=92, CDZ_ITEM_RUFFE=93,
    CDZ_ITEM_PERCH=94, CDZ_ITEM_SMALL_FILLET=95, CDZ_ITEM_BIG_FILLET=96,
    CDZ_ITEM_LONG_SCOPE=98, CDZ_ITEM_CLAYMORE=99,
    CDZ_ITEM_AMMO918=100, CDZ_ITEM_AMMO939=101, CDZ_ITEM_MOLOTOV=102,
    CDZ_ITEM_FNX=151, CDZ_ITEM_COLT=152, CDZ_ITEM_MAGNUM=153,
    CDZ_ITEM_IZH=154, CDZ_ITEM_REMINGTON=155, CDZ_ITEM_MOSIN=156,
    CDZ_ITEM_SKS=157, CDZ_ITEM_M4=158, CDZ_ITEM_AKM=159, CDZ_ITEM_AK74=160,
    CDZ_ITEM_AKS74U=161, CDZ_ITEM_L85=162, CDZ_ITEM_BOW=163,
    CDZ_ITEM_CROSSBOW=164, CDZ_ITEM_AMPHIBIA=165, CDZ_ITEM_SPORTER=166,
    CDZ_ITEM_REPEATER=167, CDZ_ITEM_SVD=168, CDZ_ITEM_MP5=169,
    CDZ_ITEM_GLOCK=170, CDZ_ITEM_SAWED_IZH=171, CDZ_ITEM_SAWED_MOSIN=172,
    CDZ_ITEM_UMP=173, CDZ_ITEM_RPK=174, CDZ_ITEM_FNCAL=175,
    CDZ_ITEM_ENGRAVED_COLT=176, CDZ_ITEM_AUG=177, CDZ_ITEM_SAIGA=178,
    CDZ_ITEM_MAC10=179, CDZ_ITEM_MARES_LEG=180, CDZ_ITEM_PM=181,
    CDZ_ITEM_PB=182, CDZ_ITEM_BIZON=183, CDZ_ITEM_GROZA=184,
    CDZ_ITEM_VSS=185, CDZ_ITEM_SV98=186, CDZ_ITEM_MADSEN=187,
    CDZ_ITEM_PIPEWRENCH=200, CDZ_ITEM_SHOVEL=201, CDZ_ITEM_HATCHET=202,
    CDZ_ITEM_BAT=203, CDZ_ITEM_FIRE_AXE=204, CDZ_ITEM_CROWBAR=205,
    CDZ_ITEM_PICKAXE=206, CDZ_ITEM_PITCHFORK=207, CDZ_ITEM_SLEDGEHAMMER=208,
    CDZ_ITEM_SWORD=209, CDZ_ITEM_PAN=210,
    CDZ_ITEM_GASMASK=250, CDZ_ITEM_ARMY_HELMET=251,
    CDZ_ITEM_MOTO_HELMET=252, CDZ_ITEM_MOTO_HELMET2=253,
    CDZ_ITEM_WARM_HAT=254, CDZ_ITEM_BERET=255, CDZ_ITEM_CAP=256,
    CDZ_ITEM_BALACLAVA=257, CDZ_ITEM_USHANKA=258, CDZ_ITEM_HARD_HAT=259,
    CDZ_ITEM_HEADLAMP=260, CDZ_ITEM_COWBOY_HAT=261, CDZ_ITEM_WELDING_MASK=262,
    CDZ_ITEM_GORKA_HELMET=263, CDZ_ITEM_POLICE_HAT=264, CDZ_ITEM_NVG=265,
    CDZ_ITEM_BANDANA=266, CDZ_ITEM_HELM=267,
    CDZ_ITEM_JEANS=300, CDZ_ITEM_WORKER_PANTS=301, CDZ_ITEM_TRACK_PANTS=302,
    CDZ_ITEM_GORKA_PANTS=303, CDZ_ITEM_OREL_PANTS=304,
    CDZ_ITEM_PARAMEDIC_PANTS=305, CDZ_ITEM_HUNTER_PANTS=306,
    CDZ_ITEM_TSHIRT=350, CDZ_ITEM_SHIRT=351, CDZ_ITEM_SHIRT2=352,
    CDZ_ITEM_RAINCOAT=353, CDZ_ITEM_JACKET=354, CDZ_ITEM_GORKA_JACKET=355,
    CDZ_ITEM_HOODIE=356, CDZ_ITEM_HOODIE2=357, CDZ_ITEM_CLOAK=358,
    CDZ_ITEM_PARAMEDIC_JACKET=359, CDZ_ITEM_OREL_JACKET=360,
    CDZ_ITEM_TRACK_JACKET=361, CDZ_ITEM_DRESS=362, CDZ_ITEM_DOWN_JACKET=363,
    CDZ_ITEM_HUNTER_JACKET=364, CDZ_ITEM_SWEATER=365,
    CDZ_ITEM_BULLETPROOF_VEST=400, CDZ_ITEM_PRESS_VEST=401,
    CDZ_ITEM_ASSAULT_VEST=402, CDZ_ITEM_HIGHCAP_VEST=403, CDZ_ITEM_KEVLAR=404,
    CDZ_ITEM_SOVIET_VEST=405,
    CDZ_ITEM_TALOON=450, CDZ_ITEM_HUNTING_PACK=451, CDZ_ITEM_MOUNTAIN_PACK=452,
    CDZ_ITEM_SCHOOL_PACK=453, CDZ_ITEM_IMPROVISED_BAG=454,
    CDZ_ITEM_IMPROVISED_PACK=455, CDZ_ITEM_TENT=456, CDZ_ITEM_TORTILLA=457
} CdzItemId;

typedef enum { CDZ_EQUIP_SHIRT, CDZ_EQUIP_PANTS, CDZ_EQUIP_PACK,
    CDZ_EQUIP_HEAD, CDZ_EQUIP_VEST, CDZ_EQUIP_MELEE, CDZ_EQUIP_GUN,
    CDZ_EQUIP_SIDEARM,
    CDZ_EQUIP_COUNT, CDZ_EQUIP_NONE=255 } CdzEquip;

enum { CDZ_IF_FOOD=1u, CDZ_IF_DRINK=2u, CDZ_IF_AMMO=4u,
    CDZ_IF_MEDICAL=8u, CDZ_IF_CLOTHING=16u, CDZ_IF_MELEE=32u,
    CDZ_IF_GUN=64u, CDZ_IF_TOOL=128u, CDZ_IF_MATERIAL=256u,
    CDZ_IF_DEPLOY=512u, CDZ_IF_ATTACHMENT=1024u };

typedef struct { uint16_t id; uint8_t quantity, condition, loaded, attachment; } CdzItem;
typedef struct {
    const char *name;
    uint16_t id, flags, ammo;
    /* damage/food/water use percent; range uses tiles; delay uses centiseconds. */
    uint8_t equip, stack, damage, range, capacity, warmth, armor, delay;
    int8_t food, water;
} CdzItemDef;

typedef struct { uint16_t id; uint8_t mask,value,spread_reduction; } CdzAttachmentDef;
typedef struct { uint8_t reload_ticks,belt_reload_ticks,belt_required,max_spread_q4,
    base_spread_q4,decay_q4,shot_spread_q4,run_spread_q4; } CdzWeaponDef;
typedef struct { uint16_t speed,life,noise,silenced_noise,range; } CdzBallisticDef;
const CdzBallisticDef *cdz_ballistic_def(uint16_t weapon);
const CdzAttachmentDef *cdz_attachment_def(uint16_t id);
int cdz_attachment_allowed(uint16_t weapon,uint16_t attachment);
const CdzWeaponDef *cdz_weapon_def(uint16_t weapon);
uint8_t cdz_weapon_reload_ticks(uint16_t weapon,uint8_t attachment);

typedef enum { CDZ_PERK_SHARPSHOOTER, CDZ_PERK_SCOUT, CDZ_PERK_SPRINTER,
    CDZ_PERK_CAMEL, CDZ_PERK_HAMSTER, CDZ_PERK_SNOWBORN,
    CDZ_PERK_BULLET_FARMER, CDZ_PERK_SURVIVALIST, CDZ_PERK_BLOCKER,
    CDZ_PERK_PUNCHER, CDZ_PERK_TRUNK_DIGGER, CDZ_PERK_HUNTER,
    CDZ_PERK_SWEET_HOME, CDZ_PERK_RED_PLUS, CDZ_PERK_NIGHTCRAWLER,
    CDZ_PERK_AGRONOMIST, CDZ_PERK_COUNT } CdzPerk;

typedef enum { CDZ_ENTITY_NONE, CDZ_ENTITY_INFECTED, CDZ_ENTITY_FAST_INFECTED,
    CDZ_ENTITY_SOLDIER_INFECTED, CDZ_ENTITY_CRAWLER, CDZ_ENTITY_HEAVY_INFECTED,
    CDZ_ENTITY_WOLF, CDZ_ENTITY_DEER, CDZ_ENTITY_RABBIT,
    CDZ_ENTITY_BANDIT, CDZ_ENTITY_NEUTRAL, CDZ_ENTITY_FRIENDLY,
    CDZ_ENTITY_CORPSE, CDZ_ENTITY_CAR, CDZ_ENTITY_HUMVEE,
    CDZ_ENTITY_TRUCK, CDZ_ENTITY_COUNT } CdzEntityType;
enum { CDZ_EF_ALERT=1u, CDZ_EF_LOOTED=2u, CDZ_EF_SKINNED=4u,
    CDZ_EF_QUEST=8u, CDZ_EF_FOLLOW=16u };
typedef struct {
    uint16_t x, y, home_x, home_y;
    int16_t health;
    uint16_t timer, weapon;
    uint8_t type, state, flags, cooldown, direction, ammo, target, aux;
} CdzEntity;

enum { CDZ_PF_HEADSHOT=1u, CDZ_PF_ARROW=2u, CDZ_PF_COMPOSITE=4u,
    CDZ_PF_HOSTILE=8u, CDZ_PF_BONUS_MASK=112u, CDZ_PF_AIMED=128u };
typedef struct {
    uint16_t x,y; int16_t dx,dy;
    uint16_t damage,weapon,life,remaining;
    uint8_t owner,flags;
} CdzProjectile;

typedef struct { CdzItem item; uint16_t x, y; uint16_t age; uint8_t flags, reserved; } CdzLoot;
typedef enum { CDZ_STRUCT_NONE, CDZ_STRUCT_CAMPFIRE, CDZ_STRUCT_TENT,
    CDZ_STRUCT_FENCE, CDZ_STRUCT_WIRE, CDZ_STRUCT_FARM,
    CDZ_STRUCT_BEAR_TRAP, CDZ_STRUCT_LANDMINE, CDZ_STRUCT_FLARE,
    CDZ_STRUCT_STASH, CDZ_STRUCT_COUNT } CdzStructureType;
typedef struct { uint16_t timer, item, x, y; uint8_t type, health, flags, quantity; } CdzStructure;
typedef enum { CDZ_WEATHER_CLEAR, CDZ_WEATHER_CLOUDY, CDZ_WEATHER_RAIN,
    CDZ_WEATHER_SNOW, CDZ_WEATHER_COUNT } CdzWeather;
typedef enum { CDZ_NOVICE, CDZ_REGULAR, CDZ_VETERAN } CdzDifficulty;
typedef enum { CDZ_ALIVE, CDZ_DEAD } CdzMode;
typedef enum { CDZ_SCENARIO_SURVIVAL, CDZ_SCENARIO_CASUAL,
    CDZ_SCENARIO_RADIATION, CDZ_SCENARIO_BATTLE_ROYALE,
    CDZ_SCENARIO_PUBLIC_ENEMY, CDZ_SCENARIO_SHOOTOUT,
    CDZ_SCENARIO_INVASION, CDZ_SCENARIO_WILDLIFE, CDZ_SCENARIO_BREACH,
    CDZ_SCENARIO_COUNT } CdzScenario;
typedef enum { CDZ_CHARACTER_SURVIVOR1, CDZ_CHARACTER_SURVIVOR2,
    CDZ_CHARACTER_SURVIVOR3, CDZ_CHARACTER_BILLY, CDZ_CHARACTER_EMILIO,
    CDZ_CHARACTER_DAVE, CDZ_CHARACTER_LEE, CDZ_CHARACTER_JOHN,
    CDZ_CHARACTER_SERGEY, CDZ_CHARACTER_GANZO, CDZ_CHARACTER_TOM,
    CDZ_CHARACTER_GARRY, CDZ_CHARACTER_KATE, CDZ_CHARACTER_JASMINE,
    CDZ_CHARACTER_AIKA, CDZ_CHARACTER_COUNT } CdzCharacter;
typedef enum { CDZ_DEATH_NONE, CDZ_DEATH_INFECTED, CDZ_DEATH_BANDIT,
    CDZ_DEATH_WOLF, CDZ_DEATH_HUNGER, CDZ_DEATH_THIRST,
    CDZ_DEATH_COLD, CDZ_DEATH_BLEEDING, CDZ_DEATH_DISEASE,
    CDZ_DEATH_EXPLOSION } CdzDeath;
enum { CDZ_STATUS_BLEEDING=1u, CDZ_STATUS_SICK=2u, CDZ_STATUS_FRACTURE=4u,
    CDZ_STATUS_WET=8u, CDZ_STATUS_REGENERATING=16u, CDZ_STATUS_SHELTERED=32u };

typedef struct {
    uint16_t x, y, blood, food, water, warmth;
    uint16_t status, illness, pain, energy_ticks, vitamin_ticks, reload_ticks;
    uint16_t action_ticks, action_total, action_id;
    uint16_t melee_ticks, gun_ticks, xp, kills, bandit_kills, animal_kills;
    uint32_t perks, distance;
    int16_t karma;
    uint8_t level, perk_points, facing, bleeding, aim, selected, character;
    uint8_t active_weapon, action_slot, spread_q4, spread_phase;
    CdzItem inventory[CDZ_INVENTORY_CAP];
    CdzItem equipment[CDZ_EQUIP_COUNT];
} CdzPlayer;

typedef enum { CDZ_EVENT_NONE, CDZ_EVENT_PICKUP, CDZ_EVENT_FULL,
    CDZ_EVENT_USED, CDZ_EVENT_EQUIPPED, CDZ_EVENT_CRAFTED,
    CDZ_EVENT_NO_MATERIALS, CDZ_EVENT_NO_TARGET, CDZ_EVENT_NO_AMMO,
    CDZ_EVENT_RELOADING, CDZ_EVENT_HIT, CDZ_EVENT_KILL, CDZ_EVENT_BLEEDING,
    CDZ_EVENT_SICK, CDZ_EVENT_LEVEL_UP, CDZ_EVENT_PERK,
    CDZ_EVENT_TRAVEL_NEED_WOOD, CDZ_EVENT_TRAVEL_NEED_TAPE,
    CDZ_EVENT_TRAVEL_NEED_FUEL, CDZ_EVENT_TRAVELLED, CDZ_EVENT_DRANK,
    CDZ_EVENT_CHOPPED, CDZ_EVENT_PLANTED, CDZ_EVENT_HARVESTED,
    CDZ_EVENT_REPAIRED, CDZ_EVENT_TRADE, CDZ_EVENT_QUEST,
    CDZ_EVENT_DEATH, CDZ_EVENT_SAVED, CDZ_EVENT_LOADED,
    CDZ_EVENT_INVALID, CDZ_EVENT_USING, CDZ_EVENT_MAX } CdzEvent;
typedef enum { CDZ_OK, CDZ_ERR_ARGUMENT, CDZ_ERR_FULL, CDZ_ERR_MISSING,
    CDZ_ERR_RANGE, CDZ_ERR_BLOCKED, CDZ_ERR_DEAD, CDZ_ERR_IO,
    CDZ_ERR_FORMAT, CDZ_ERR_CHECKSUM, CDZ_ERR_VERSION } CdzResult;

typedef enum { CDZ_LOCATION_OCEAN, CDZ_LOCATION_COAST, CDZ_LOCATION_FOREST,
    CDZ_LOCATION_FIELD, CDZ_LOCATION_VILLAGE, CDZ_LOCATION_CITY,
    CDZ_LOCATION_FARM, CDZ_LOCATION_HOSPITAL, CDZ_LOCATION_NATO,
    CDZ_LOCATION_EAST, CDZ_LOCATION_AIRFIELD, CDZ_LOCATION_CRASH,
    CDZ_LOCATION_CAMP, CDZ_LOCATION_BUNKER, CDZ_LOCATION_FACTORY,
    CDZ_LOCATION_GAS, CDZ_LOCATION_CASTLE, CDZ_LOCATION_LAKE,
    CDZ_LOCATION_HUNTING, CDZ_LOCATION_COUNT } CdzLocationType;
typedef enum { CDZ_BUILDING_CIVILIAN, CDZ_BUILDING_FARM, CDZ_BUILDING_HOSPITAL,
    CDZ_BUILDING_MILITARY, CDZ_BUILDING_FACTORY, CDZ_BUILDING_GAS,
    CDZ_BUILDING_CASTLE, CDZ_BUILDING_SHED, CDZ_BUILDING_CHURCH,
    CDZ_BUILDING_POLICE, CDZ_BUILDING_FIRESTATION, CDZ_BUILDING_SCHOOL,
    CDZ_BUILDING_COUNT } CdzBuildingType;
typedef struct { uint16_t x,y; uint8_t w,h,type,variant; } CdzBuilding;
typedef struct { uint8_t type,first,count,flags; } CdzLocation;
typedef struct { uint16_t x,y,radius,target_x,target_y,target_radius,
    start_x,start_y,start_radius,timer; uint8_t stage,phase; } CdzZone;
typedef struct {
    uint32_t seed, rng, ticks;
    uint32_t best_ticks, total_kills, deaths, unlocks;
    CdzPlayer player;
    CdzEntity entities[CDZ_ENTITY_CAP];
    CdzProjectile projectiles[CDZ_PROJECTILE_CAP];
    CdzLoot loot[CDZ_LOOT_CAP];
    CdzStructure structures[CDZ_STRUCTURE_CAP];
    CdzZone zone;
    CdzLocation locations[CDZ_LOCATION_CAP];
    CdzBuilding buildings[CDZ_BUILDING_CAP];
    uint8_t tiles[CDZ_COARSE_CELLS];
    uint8_t explored[CDZ_COARSE_CELLS / 8u];
    uint8_t looted[CDZ_COARSE_CELLS / 8u];
    uint16_t time_of_day, day, weather_timer, encounter_timer, last_buttons;
    uint16_t event_item, event_value, quest_item, quest_timer;
    uint16_t shotgun_kills, fist_kills, bandages_used, quests_done;
    uint16_t total_pistol_kills,total_shotgun_kills,total_auto_kills,total_rifle_headshots;
    uint16_t headshots, crashes_seen, wave, wave_timer, wave_pending;
    uint16_t bunker_return_x, bunker_return_y, boat_x, boat_y, radiation_x, radiation_y;
    uint8_t island, difficulty, weather, mode, death_cause;
    uint8_t event, event_serial, quest, boat_repaired, building_count;
    uint8_t entity_count, loot_count, structure_count, scenario;
    uint8_t vehicle, bunker, radiation, run_flags, wave_ready;
} CdzGame;

enum { CDZ_BTN_FIRE=1u, CDZ_BTN_INTERACT=2u, CDZ_BTN_RUN=4u,
    CDZ_BTN_RELOAD=8u, CDZ_BTN_SNEAK=16u, CDZ_BTN_MELEE=32u };
typedef struct { int8_t move_x, move_y, aim_x, aim_y; uint16_t buttons; } CdzInput;
typedef enum { CDZ_RECIPE_BAG, CDZ_RECIPE_BACKPACK, CDZ_RECIPE_BOW,
    CDZ_RECIPE_ARROWS, CDZ_RECIPE_FIREPLACE, CDZ_RECIPE_FENCE,
    CDZ_RECIPE_RAGS, CDZ_RECIPE_COOK_STEAK, CDZ_RECIPE_COOK_RABBIT,
    CDZ_RECIPE_SAWED_IZH, CDZ_RECIPE_SAWED_MOSIN, CDZ_RECIPE_FISHING_ROD,
    CDZ_RECIPE_COUNT } CdzRecipe;
typedef struct { const char *name; uint16_t a,b,result; uint8_t a_count,b_count,result_count; } CdzRecipeDef;

typedef size_t (*CdzReadFn)(void *user, void *data, size_t size);
typedef size_t (*CdzWriteFn)(void *user, const void *data, size_t size);
typedef int (*CdzSeekFn)(void *user, uint32_t offset);

void cdz_init(CdzGame *g, uint32_t seed, CdzDifficulty difficulty);
void cdz_restart(CdzGame *g, uint32_t seed, CdzDifficulty difficulty);
CdzResult cdz_start(CdzGame *g, uint32_t seed, CdzDifficulty difficulty,
                    CdzScenario scenario, CdzCharacter character);
void cdz_step(CdzGame *g, const CdzInput *input);
CdzResult cdz_interact(CdzGame *g);
CdzResult cdz_use(CdzGame *g, uint8_t slot);
CdzResult cdz_equip(CdzGame *g, uint8_t slot);
CdzResult cdz_unequip(CdzGame *g, CdzEquip slot);
CdzResult cdz_drop(CdzGame *g, uint8_t slot, uint8_t quantity);
CdzResult cdz_craft(CdzGame *g, CdzRecipe recipe);
CdzResult cdz_learn_perk(CdzGame *g, CdzPerk perk);
CdzResult cdz_travel(CdzGame *g);
CdzResult cdz_reload(CdzGame *g);
CdzResult cdz_switch_weapon(CdzGame *g);
const CdzItem *cdz_active_weapon(const CdzGame *g);
CdzResult cdz_eject(CdzGame *g, CdzEquip weapon);
CdzResult cdz_toggle_device(CdzGame *g);
CdzResult cdz_use_equipped(CdzGame *game,CdzEquip slot);
CdzResult cdz_start_wave(CdzGame *g);
/* attachment_slot: 0 scope, 1 muzzle, 2 belt. */
CdzResult cdz_detach(CdzGame *g, CdzEquip weapon, uint8_t attachment_slot);
CdzResult cdz_give(CdzGame *g, CdzItem item);
CdzResult cdz_save(const CdzGame *g, CdzWriteFn write_fn, void *user);
/* seek_fn must rewind the source; validation completes before g is modified. */
CdzResult cdz_load(CdzGame *g, CdzReadFn read_fn, CdzSeekFn seek_fn, void *user);
const CdzItemDef *cdz_item_def(uint16_t id);
const CdzRecipeDef *cdz_recipe_def(CdzRecipe recipe);
const char *cdz_perk_name(CdzPerk perk);
const char *cdz_scenario_name(CdzScenario scenario);
const char *cdz_character_name(CdzCharacter character);
const char *cdz_event_text(CdzEvent event);
const char *cdz_result_text(CdzResult result);
uint8_t cdz_inventory_capacity(const CdzGame *g);
uint16_t cdz_inventory_count(const CdzGame *g, uint16_t item_id);
uint8_t cdz_tile(const CdzGame *g, int x, int y);
int cdz_walkable(const CdzGame *g, int x, int y);
int cdz_visible(const CdzGame *g, int x, int y);
int cdz_explored(const CdzGame *g, int x, int y);
int cdz_entity_visible(const CdzGame *game,uint8_t index);
int cdz_entity_spotted(const CdzGame *game,uint8_t index);
uint8_t cdz_light(const CdzGame *g);
uint32_t cdz_state_hash(const CdzGame *g);
int cdz_validate(const CdzGame *g);
size_t cdz_save_size(void);

#ifdef __cplusplus
}
#endif
#endif
