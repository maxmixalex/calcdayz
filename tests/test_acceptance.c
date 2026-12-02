/* Integration tests for externally visible behavior and constrained-device risks. */
#include "cdz/game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

typedef struct {
    unsigned char bytes[CDZ_SAVE_MAX + 1024u];
    size_t size, position, capacity, maximum_call;
} MemoryFile;

static CdzGame first, second, before;
static MemoryFile saved, scratch;

static size_t write_memory(void *context, const void *data, size_t size) {
    MemoryFile *file = context;
    size_t available = file->capacity - file->position;
    if (size > file->maximum_call) file->maximum_call = size;
    if (size > available) size = available;
    memcpy(file->bytes + file->position, data, size);
    file->position += size;
    if (file->position > file->size) file->size = file->position;
    return size;
}

static size_t read_memory(void *context, void *data, size_t size) {
    MemoryFile *file = context;
    size_t available = file->size - file->position;
    if (size > file->maximum_call) file->maximum_call = size;
    if (size > available) size = available;
    memcpy(data, file->bytes + file->position, size);
    file->position += size;
    return size;
}

static int seek_memory(void *context, uint32_t offset) {
    MemoryFile *file = context;
    if (offset > file->size) return -1;
    file->position = offset;
    return 0;
}

static uint32_t random_word(uint32_t *state) {
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static void test_catalog(void) {
    unsigned count = 0, id, recipe;
    for (id = 1; id < 512; ++id) {
        const CdzItemDef *item = cdz_item_def((uint16_t)id);
        if (!item) continue;
        ++count;
        CHECK(item->id == id && item->name && item->name[0]);
        CHECK(item->stack > 0 && item->flags != 0);
        if (item->flags & CDZ_IF_GUN) {
            CHECK(item->damage > 0 && item->capacity > 0 && item->range > 0);
            CHECK(cdz_item_def(item->ammo) != NULL);
            CHECK(cdz_item_def(item->ammo)->flags & CDZ_IF_AMMO);
        }
    }
    CHECK(count == 199);
    CHECK(cdz_item_def(97) == NULL);
    CHECK(cdz_item_def(0) == NULL && cdz_item_def(65535) == NULL);
    CHECK(cdz_item_def(CDZ_ITEM_BEANS)->food == 30);
    CHECK(cdz_item_def(CDZ_ITEM_MOSIN)->damage == 90);
    CHECK(cdz_item_def(CDZ_ITEM_M4)->capacity == 30);
    CHECK(cdz_item_def(CDZ_ITEM_COOKED_STEAK)->food == 50);
    for (recipe = 0; recipe < CDZ_RECIPE_COUNT; ++recipe) {
        const CdzRecipeDef *r = cdz_recipe_def((CdzRecipe)recipe);
        CHECK(r && r->name[0] && cdz_item_def(r->a));
        CHECK(!r->b_count || cdz_item_def(r->b));
        CHECK(recipe == CDZ_RECIPE_FENCE || cdz_item_def(r->result));
    }
    CHECK(cdz_recipe_def((CdzRecipe)255) == NULL);
    CHECK(cdz_attachment_allowed(CDZ_ITEM_M4, CDZ_ITEM_ACOG));
    CHECK(!cdz_attachment_allowed(CDZ_ITEM_M4, CDZ_ITEM_PU));
    CHECK(cdz_attachment_allowed(CDZ_ITEM_MOSIN, CDZ_ITEM_PU));
    CHECK(!cdz_attachment_allowed(CDZ_ITEM_MOSIN, CDZ_ITEM_RDS));
    CHECK(cdz_attachment_allowed(CDZ_ITEM_AK74, CDZ_ITEM_SILENCER545));
    CHECK(!cdz_attachment_allowed(CDZ_ITEM_AKM, CDZ_ITEM_SILENCER545));
    CHECK(cdz_attachment_allowed(CDZ_ITEM_REMINGTON, CDZ_ITEM_CHOKE));
    CHECK(!cdz_attachment_allowed(CDZ_ITEM_SAWED_IZH, CDZ_ITEM_CHOKE));
    CHECK(!cdz_attachment_allowed(0, CDZ_ITEM_RDS));
    CHECK(!cdz_attachment_allowed(CDZ_ITEM_M4, 65535));
    CHECK(cdz_weapon_reload_ticks(CDZ_ITEM_M4, 0) == 50);
    CHECK(cdz_weapon_reload_ticks(CDZ_ITEM_M4, cdz_attachment_def(CDZ_ITEM_MAGPULL)->value) == 35);
    CHECK(cdz_weapon_reload_ticks(CDZ_ITEM_MOSIN, 0) == 80);
    CHECK(cdz_weapon_reload_ticks(CDZ_ITEM_MOSIN, cdz_attachment_def(CDZ_ITEM_BANDOLIER)->value) == 56);
    CHECK(cdz_weapon_reload_ticks(CDZ_ITEM_RPK, cdz_attachment_def(CDZ_ITEM_MAGPULL)->value) == 45);
    CHECK(cdz_attachment_def(CDZ_ITEM_LONG_SCOPE)->spread_reduction == 3);
    CHECK(cdz_weapon_def(CDZ_ITEM_M4)->base_spread_q4 == 16);
    CHECK(cdz_ballistic_def(CDZ_ITEM_M4)->speed == 800);
    CHECK(cdz_ballistic_def(CDZ_ITEM_M4)->range == 360);
    CHECK(cdz_ballistic_def(CDZ_ITEM_M4)->noise == 350);
    CHECK(cdz_ballistic_def(CDZ_ITEM_M4)->silenced_noise == 0);
    CHECK(cdz_ballistic_def(CDZ_ITEM_MOSIN)->speed == 1000);
    CHECK(cdz_ballistic_def(CDZ_ITEM_MOSIN)->noise == 450);
    CHECK(cdz_ballistic_def(165)->noise == 0);
    CHECK(cdz_ballistic_def(185)->noise == 0);
    CHECK(cdz_ballistic_def(0) == NULL);
    for (id = 151; id <= 187; ++id) {
        const CdzWeaponDef *weapon = cdz_weapon_def((uint16_t)id);
        const CdzBallisticDef *bullet = cdz_ballistic_def((uint16_t)id);
        CHECK(weapon && weapon->reload_ticks > 0 && weapon->max_spread_q4 > 0);
        CHECK(weapon->base_spread_q4 <= weapon->max_spread_q4);
        CHECK(bullet && bullet->speed > 0 && bullet->range == 360);
        CHECK(bullet->life * bullet->speed >= bullet->range * CDZ_TICK_HZ);
    }
    printf("catalog: %u source items, %u crafting recipes\n", count, recipe);
}

static void test_world_connectivity(void) {
    static uint8_t seen[CDZ_MAP_CELLS];
    static uint32_t queue[CDZ_MAP_CELLS];
    unsigned seed;
    for (seed = 1; seed <= 128; ++seed) {
        size_t head = 0, tail = 0;
        unsigned reachable_wells = 0;
        int boat_reachable = 0;
        unsigned x, y;
        cdz_init(&first, seed * 2654435761u, CDZ_REGULAR);
        CHECK(cdz_validate(&first));
        memset(seen, 0, sizeof(seen));
        x = first.player.x >> CDZ_TILE_SHIFT;
        y = first.player.y >> CDZ_TILE_SHIFT;
        CHECK(cdz_walkable(&first, (int)x, (int)y));
        queue[tail++] = (uint32_t)(y * CDZ_MAP_W + x);
        seen[y * CDZ_MAP_W + x] = 1;
        while (head < tail) {
            static const int dx[] = {1, -1, 0, 0};
            static const int dy[] = {0, 0, 1, -1};
            unsigned location = queue[head++], direction;
            int px = (int)(location % CDZ_MAP_W), py = (int)(location / CDZ_MAP_W);
            if (abs(px - first.boat_x) + abs(py - first.boat_y) <= 1) boat_reachable = 1;
            if (cdz_tile(&first, px, py) == CDZ_TILE_WELL) ++reachable_wells;
            for (direction = 0; direction < 4; ++direction) {
                int nx = px + dx[direction], ny = py + dy[direction];
                unsigned next;
                if (nx < 0 || ny < 0 || nx >= (int)CDZ_MAP_W || ny >= (int)CDZ_MAP_H) continue;
                next = (unsigned)ny * CDZ_MAP_W + (unsigned)nx;
                if (seen[next] || !cdz_walkable(&first, nx, ny)) continue;
                seen[next] = 1;
                CHECK(tail < CDZ_MAP_CELLS);
                queue[tail++] = (uint32_t)next;
            }
        }
        if (!boat_reachable || !reachable_wells) {
            fprintf(stderr, "Unreachable survival resource: seed=%u cells=%zu boat=%d wells=%u\n",
                    seed, tail, boat_reachable, reachable_wells);
            exit(1);
        }
    }
    printf("world: 128 seeds have reachable water and island exits\n");
}

static uint8_t inventory_slot(const CdzGame *game, uint16_t id) {
    unsigned slot;
    for (slot = 0; slot < CDZ_INVENTORY_CAP; ++slot)
        if (game->player.inventory[slot].id == id) return (uint8_t)slot;
    return 255;
}

static void give_item(CdzGame *game, uint16_t id, uint8_t quantity) {
    CdzItem item = {id, quantity, 100, 0, 0};
    CHECK(cdz_give(game, item) == CDZ_OK);
}

static void empty_inventory_fixture(uint32_t seed) {
    cdz_init(&first, seed, CDZ_NOVICE);
    memset(first.player.inventory, 0, sizeof(first.player.inventory));
    memset(first.entities, 0, sizeof(first.entities));
    first.entity_count = 0;
    give_item(&first, CDZ_ITEM_MOUNTAIN_PACK, 1);
    CHECK(cdz_equip(&first, inventory_slot(&first, CDZ_ITEM_MOUNTAIN_PACK)) == CDZ_OK);
}

static void test_gun_behaviors(void) {
    unsigned id;
    CdzInput idle = {0, 0, 1, 0, 0};
    CdzInput fire = {0, 0, 1, 0, CDZ_BTN_FIRE};
    for (id = 151; id <= 187; ++id) {
        const CdzItemDef *definition = cdz_item_def((uint16_t)id);
        unsigned tick, duration = cdz_weapon_reload_ticks((uint16_t)id, 0);
        empty_inventory_fixture(42u + id);
        give_item(&first, (uint16_t)id, 1);
        give_item(&first, definition->ammo, definition->capacity);
        CHECK(cdz_equip(&first, inventory_slot(&first, (uint16_t)id)) == CDZ_OK);
        CHECK(cdz_active_weapon(&first)->id == id);
        CHECK(cdz_reload(&first) == CDZ_OK);
        CHECK(first.player.reload_ticks == duration);
        for (tick = 1; tick < duration; ++tick) cdz_step(&first, &idle);
        CHECK(cdz_active_weapon(&first)->loaded == 0);
        cdz_step(&first, &idle);
        CHECK(cdz_active_weapon(&first)->loaded == definition->capacity);
        CHECK(cdz_inventory_count(&first, definition->ammo) == 0);
        CHECK(cdz_eject(&first, (CdzEquip)definition->equip) == CDZ_OK);
        CHECK(cdz_inventory_count(&first, definition->ammo) == definition->capacity);
        CHECK(cdz_active_weapon(&first)->loaded == 0);
        CHECK(cdz_reload(&first) == CDZ_OK);
        for (tick = 0; tick < duration; ++tick) cdz_step(&first, &idle);
        cdz_step(&first, &fire);
        CHECK(cdz_active_weapon(&first)->loaded == definition->capacity - 1u);
        CHECK(cdz_eject(&first, (CdzEquip)definition->equip) ==
              (definition->capacity > 1 ? CDZ_OK : CDZ_ERR_MISSING));
        CHECK(cdz_inventory_count(&first, definition->ammo) == definition->capacity - 1u);
        CHECK(cdz_active_weapon(&first)->loaded == 0);
        CHECK(cdz_validate(&first));
    }

    empty_inventory_fixture(420);
    give_item(&first, CDZ_ITEM_M4, 1);
    CHECK(cdz_equip(&first, inventory_slot(&first, CDZ_ITEM_M4)) == CDZ_OK);
    give_item(&first, CDZ_ITEM_ACOG, 1);
    CHECK(cdz_use(&first, inventory_slot(&first, CDZ_ITEM_ACOG)) == CDZ_OK);
    give_item(&first, CDZ_ITEM_RDS, 1);
    CHECK(cdz_use(&first, inventory_slot(&first, CDZ_ITEM_RDS)) == CDZ_OK);
    CHECK(cdz_inventory_count(&first, CDZ_ITEM_ACOG) == 1);
    CHECK((cdz_active_weapon(&first)->attachment & 7u) == 1u);
    give_item(&first, CDZ_ITEM_PU, 1);
    CHECK(cdz_use(&first, inventory_slot(&first, CDZ_ITEM_PU)) != CDZ_OK);
    CHECK(cdz_inventory_count(&first, CDZ_ITEM_PU) == 1);
    give_item(&first, CDZ_ITEM_SILENCER556, 1);
    CHECK(cdz_use(&first, inventory_slot(&first, CDZ_ITEM_SILENCER556)) == CDZ_OK);
    give_item(&first, CDZ_ITEM_MAGPULL, 1);
    CHECK(cdz_use(&first, inventory_slot(&first, CDZ_ITEM_MAGPULL)) == CDZ_OK);
    CHECK(cdz_detach(&first, CDZ_EQUIP_GUN, 0) == CDZ_OK);
    CHECK(cdz_inventory_count(&first, CDZ_ITEM_RDS) == 1);
    CHECK(cdz_active_weapon(&first)->attachment == (uint8_t)(16u | 64u));
    CHECK(cdz_validate(&first));
    printf("weapons: all 37 reload/fire/eject paths; attachment replacement, compatibility and slot isolation\n");
}

static void test_persistence(void) {
    size_t index, full_size;
    CdzInput input = {1, 0, 1, 0, CDZ_BTN_RUN};
    cdz_init(&first, 0xcafebabeu, CDZ_VETERAN);
    for (index = 0; index < 100; ++index) cdz_step(&first, &input);
    memset(&saved, 0, sizeof(saved));
    saved.capacity = sizeof(saved.bytes);
    CHECK(cdz_save(&first, write_memory, &saved) == CDZ_OK);
    CHECK(saved.size == cdz_save_size() && saved.size <= CDZ_SAVE_MAX);
    CHECK(saved.maximum_call <= 1024u);
    full_size = saved.size;
    cdz_init(&second, 71, CDZ_NOVICE);
    CHECK(cdz_load(&second, read_memory, seek_memory, &saved) == CDZ_OK);
    CHECK(cdz_validate(&second));
    CHECK(first.seed == second.seed && first.ticks == second.ticks);
    CHECK(!memcmp(first.tiles, second.tiles, sizeof(first.tiles)));
    CHECK(!memcmp(&first.player, &second.player, sizeof(first.player)));
    CHECK(!memcmp(first.entities, second.entities, sizeof(first.entities)));
    CHECK(!memcmp(first.projectiles, second.projectiles, sizeof(first.projectiles)));
    CHECK(!memcmp(first.loot, second.loot, sizeof(first.loot)));
    CHECK(!memcmp(first.structures, second.structures, sizeof(first.structures)));
    CHECK(!memcmp(first.locations, second.locations, sizeof(first.locations)));
    CHECK(!memcmp(first.buildings, second.buildings, sizeof(first.buildings)));
    CHECK(!memcmp(first.explored, second.explored, sizeof(first.explored)));
    CHECK(!memcmp(first.looted, second.looted, sizeof(first.looted)));
    CHECK(first.boat_x == second.boat_x && first.boat_y == second.boat_y);
    CHECK(cdz_state_hash(&first) == cdz_state_hash(&second));
    before = second;

    /* A truncated file must never replace the user's running game. */
    for (index = 0; index < full_size; index += index < 32u ? 1u : 127u) {
        saved.size = index;
        saved.position = 0;
        CHECK(cdz_load(&second, read_memory, seek_memory, &saved) != CDZ_OK);
        CHECK(!memcmp(&before, &second, sizeof(before)));
    }
    saved.size = full_size;
    /* Damage across the header, map, inventory, entities and trailer is rejected. */
    for (index = 0; index < full_size; index += index < 32u ? 1u : 113u) {
        saved.bytes[index] ^= 0x80u;
        saved.position = 0;
        CHECK(cdz_load(&second, read_memory, seek_memory, &saved) != CDZ_OK);
        CHECK(!memcmp(&before, &second, sizeof(before)));
        saved.bytes[index] ^= 0x80u;
    }
    memset(&scratch, 0, sizeof(scratch));
    scratch.capacity = full_size / 2u;
    CHECK(cdz_save(&first, write_memory, &scratch) != CDZ_OK);
    printf("save: %zu bytes; round trip, truncation, corruption and short writes checked\n", full_size);
}

static void test_modes_and_endurance(void) {
    const uint32_t total_steps = 2u * 60u * 60u * CDZ_TICK_HZ;
    uint32_t step, state = 0xd02b6c91u, restarts = 0;
    unsigned scenario;
    for (scenario = 0; scenario < CDZ_SCENARIO_COUNT; ++scenario) {
        cdz_init(&first, 42, CDZ_REGULAR);
        CHECK(cdz_start(&first, 42, CDZ_REGULAR, (CdzScenario)scenario, CDZ_CHARACTER_SURVIVOR1) == CDZ_OK);
        CHECK(first.scenario == scenario && cdz_validate(&first));
    }
    cdz_init(&first, 982451653u, CDZ_REGULAR);
    second = first;
    for (step = 0; step < total_steps; ++step) {
        uint32_t word = random_word(&state);
        CdzInput in = {(int8_t)((int)(word % 3u)-1), (int8_t)((int)((word >> 2) % 3u)-1),
                       1, 0, (uint16_t)((word >> 8) & 63u)};
        if (first.mode == CDZ_DEAD) {
            ++restarts;
            cdz_restart(&first, word, CDZ_REGULAR);
            cdz_restart(&second, word, CDZ_REGULAR);
        }
        cdz_step(&first, &in);
        cdz_step(&second, &in);
        if ((step & 63u) == 0) {
            CHECK(cdz_validate(&first) && cdz_validate(&second));
            CHECK(cdz_state_hash(&first) == cdz_state_hash(&second));
        }
        if ((step & 1023u) == 0) {
            unsigned slot = (unsigned)(word % CDZ_INVENTORY_CAP);
            CdzResult a = cdz_use(&first, (uint8_t)slot);
            CdzResult b = cdz_use(&second, (uint8_t)slot);
            CHECK(a == b);
        }
    }
    CHECK(cdz_validate(&first));
    printf("endurance: %u deterministic simulated ticks (2 hours), %u death/restart cycles, %u scenarios\n",
           total_steps, restarts, scenario);
    /* This is CPU-independent simulation time, never a claim of hardware FPS. */
}

static void test_continuous_world(void) {
    const uint32_t total_steps = 2u * 60u * 60u * CDZ_TICK_HZ;
    CdzInput idle = {0, 0, 0, 0, 0};
    uint32_t tick;
    unsigned index, checkpoints = 0;
    cdz_init(&first, 701, CDZ_NOVICE);
    memset(first.entities, 0, sizeof(first.entities));
    for (index = 0; index < CDZ_ENTITY_CAP; ++index) {
        CdzEntity *entity = &first.entities[index];
        entity->type = CDZ_ENTITY_DEER;
        entity->x = entity->home_x = first.player.x;
        entity->y = entity->home_y = first.player.y;
        entity->health = 1000;
        entity->target = CDZ_NO_ENTITY;
        entity->direction = (uint8_t)(index & 7u);
    }
    first.entity_count = CDZ_ENTITY_CAP;
    CHECK(cdz_validate(&first));
    for (tick = 0; tick < total_steps; ++tick) {
        /* Sustain resources in the harness so day/weather/AI state advances
         * through one uninterrupted world instead of restarting on starvation. */
        if (tick % CDZ_TICK_HZ == 0) {
            first.player.blood = first.player.food = first.player.water = 1000;
            first.player.warmth = 1000;
        }
        cdz_step(&first, &idle);
        CHECK(first.mode == CDZ_ALIVE);
        if ((tick + 1u) % (3u * 60u * CDZ_TICK_HZ) == 0) {
            CHECK(cdz_validate(&first));
            memset(&saved, 0, sizeof(saved));
            saved.capacity = sizeof(saved.bytes);
            CHECK(cdz_save(&first, write_memory, &saved) == CDZ_OK);
            CHECK(cdz_load(&second, read_memory, seek_memory, &saved) == CDZ_OK);
            CHECK(cdz_state_hash(&first) == cdz_state_hash(&second));
            ++checkpoints;
        }
    }
    CHECK(first.ticks == total_steps && first.day >= 7);
    CHECK(cdz_validate(&first));
    printf("continuous world: %u ticks without restart, day %u, %u save checkpoints, %u entity slots\n",
           total_steps, first.day, checkpoints, CDZ_ENTITY_CAP);
}

int main(void) {
    CHECK(CDZ_ENTITY_CAP >= 64u);
    CHECK(sizeof(CdzGame) <= 48u * 1024u);
    test_catalog();
    test_gun_behaviors();
    test_world_connectivity();
    test_persistence();
    test_modes_and_endurance();
    test_continuous_world();
    printf("acceptance: PASS; game state %zu bytes\n", sizeof(CdzGame));
    return 0;
}
