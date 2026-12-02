#include "cdz/game.h"

#ifdef CDZ_EXTERNAL_ITEMS
#include "cdz/external_items.h"
#define items cdz_external_items
#else
static const CdzItemDef items[] = {
#include "items.inc"
};
#endif

typedef struct {
    CdzAttachmentDef definition;
    uint8_t weapons[5];
} AttachmentEntry;

static const AttachmentEntry attachments[] = {
#include "attachments.inc"
};

static const CdzWeaponDef weapons[] = {
#include "weapons.inc"
};

static const CdzBallisticDef ballistics[] = {
#include "ballistics.inc"
};

const CdzBallisticDef *cdz_ballistic_def(uint16_t id) {
    return id >= 151u && id <= 187u ? &ballistics[id - 151u] : NULL;
}

const CdzAttachmentDef *cdz_attachment_def(uint16_t id) {
    unsigned i;
    for (i = 0; i < sizeof(attachments) / sizeof(attachments[0]); ++i)
        if (attachments[i].definition.id == id) return &attachments[i].definition;
    return NULL;
}

int cdz_attachment_allowed(uint16_t weapon, uint16_t attachment) {
    unsigned i, index;
    if (weapon < 151u || weapon > 187u) return 0;
    index = weapon - 151u;
    for (i = 0; i < sizeof(attachments) / sizeof(attachments[0]); ++i)
        if (attachments[i].definition.id == attachment)
            return (attachments[i].weapons[index / 8u] >> (index % 8u)) & 1u;
    return 0;
}

const CdzWeaponDef *cdz_weapon_def(uint16_t id) {
    return id >= 151u && id <= 187u ? &weapons[id - 151u] : NULL;
}

uint8_t cdz_weapon_reload_ticks(uint16_t id, uint8_t attachment) {
    const CdzWeaponDef *weapon = cdz_weapon_def(id);
    if (!weapon) return 0;
    return weapon->belt_required && ((attachment >> 5u) & 3u) == weapon->belt_required
        ? weapon->belt_reload_ticks : weapon->reload_ticks;
}

static const CdzRecipeDef recipes[CDZ_RECIPE_COUNT] = {
    {"Improvised bag", CDZ_ITEM_BURLAP, CDZ_ITEM_ROPE, CDZ_ITEM_IMPROVISED_BAG, 1, 1, 1},
    {"Improvised backpack", CDZ_ITEM_IMPROVISED_BAG, CDZ_ITEM_STICKS, CDZ_ITEM_IMPROVISED_PACK, 1, 3, 1},
    {"Improvised bow", CDZ_ITEM_ASHWOOD, CDZ_ITEM_ROPE, CDZ_ITEM_BOW, 1, 1, 1},
    {"Crafted arrows", CDZ_ITEM_STICKS, CDZ_ITEM_HUNTER_KNIFE, CDZ_ITEM_ARROWS, 1, 1, 1},
    {"Campfire kit", CDZ_ITEM_WOOD, CDZ_ITEM_RAGS, CDZ_ITEM_CAMPFIRE_KIT, 1, 1, 1},
    {"Wooden fence", CDZ_ITEM_WOOD, CDZ_ITEM_STICKS, CDZ_ITEM_NONE, 1, 5, 1},
    {"Tear shirt into rags", CDZ_ITEM_TSHIRT, CDZ_ITEM_NONE, CDZ_ITEM_RAGS, 1, 0, 1},
    {"Cook steak", CDZ_ITEM_RAW_STEAK, CDZ_ITEM_NONE, CDZ_ITEM_COOKED_STEAK, 1, 0, 1},
    {"Cook rabbit meat", CDZ_ITEM_RABBIT_MEAT, CDZ_ITEM_NONE, CDZ_ITEM_COOKED_RABBIT, 1, 0, 1},
    {"Saw off IZH-43", CDZ_ITEM_IZH, CDZ_ITEM_HACKSAW, CDZ_ITEM_SAWED_IZH, 1, 1, 1},
    {"Saw off Mosin", CDZ_ITEM_MOSIN, CDZ_ITEM_HACKSAW, CDZ_ITEM_SAWED_MOSIN, 1, 1, 1},
    {"Basic fishing rod", CDZ_ITEM_ASHWOOD, CDZ_ITEM_ROPE, CDZ_ITEM_FISHING_ROD, 1, 1, 1}
};

const CdzItemDef *cdz_item_def(uint16_t id) {
    size_t low = 0, high = sizeof(items) / sizeof(items[0]);
    while (low < high) {
        size_t middle = low + (high - low) / 2u;
        if (items[middle].id < id) low = middle + 1u;
        else high = middle;
    }
    return low < sizeof(items) / sizeof(items[0]) && items[low].id == id ? &items[low] : NULL;
}

const CdzRecipeDef *cdz_recipe_def(CdzRecipe recipe) {
    return (unsigned)recipe < CDZ_RECIPE_COUNT ? &recipes[recipe] : NULL;
}

const char *cdz_perk_name(CdzPerk perk) {
    static const char *const names[] = {
        "Sharpshooter", "Scout", "Sprinter", "Camel", "Hamster", "Snowborn",
        "Bullet Farmer", "Survivalist", "Blocker", "Puncher", "Trunk Digger",
        "Hunter", "Sweet Home", "Red+", "Nightcrawler", "Agronomist"
    };
    return (unsigned)perk < sizeof(names) / sizeof(names[0]) ? names[perk] : "Unknown perk";
}

const char *cdz_event_text(CdzEvent event) {
    static const char *const messages[CDZ_EVENT_MAX] = {
        "", "Item picked up", "Inventory is full", "Item used", "Equipment changed",
        "Crafting complete", "Missing materials", "Nothing in reach", "No ammunition",
        "Reloading", "Hit", "Target down", "You are bleeding", "You feel sick",
        "Level up", "Perk learned", "The boat needs wood", "The boat needs duct tape",
        "The boat needs fuel", "Reached the next island", "Drank water", "Wood collected",
        "Seeds planted", "Crops harvested", "Repair complete", "Trade complete",
        "Survivor quest", "You died", "Game saved", "Game loaded", "Cannot do that here",
        "Using item"
    };
    return (unsigned)event < CDZ_EVENT_MAX && messages[event] ? messages[event] : "Unknown event";
}

const char *cdz_result_text(CdzResult result) {
    static const char *const messages[] = {
        "OK", "Invalid selection", "Not enough space", "Missing item", "Move closer",
        "The way is blocked", "You are dead", "Storage error", "Invalid save",
        "Damaged save", "Different save version"
    };
    return (unsigned)result < sizeof(messages) / sizeof(messages[0]) ? messages[result] : "Unknown error";
}
