#ifndef CDZ_EXTERNAL_ITEMS_H
#define CDZ_EXTERNAL_ITEMS_H
#include "cdz/game.h"

/* Optional platform-provided catalog. The simulation still reads ordinary C
 * records; loading and archive pointer refresh belong to the platform. */
#define CDZ_EXTERNAL_ITEM_COUNT 199u
extern CdzItemDef cdz_external_items[CDZ_EXTERNAL_ITEM_COUNT];
int cdz_external_items_decode(const uint8_t *data,size_t size);
#endif
