#ifndef CDZ_RENDER_H
#define CDZ_RENDER_H
#include "cdz/game.h"
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The model and renderer own no framebuffer. A backend supplies clipped spans. */
typedef struct {
    void *ctx;
    int16_t w, h;
    void (*fill)(void *ctx, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t rgb565);
    void (*span)(void *ctx, int16_t x, int16_t y, const uint8_t *indices,
                 uint16_t count, const uint16_t *palette);
} CdDraw;
typedef CdDraw CdzDraw;
typedef bool (*CdzAssetRead)(void *ctx, uint32_t offset, void *data, uint16_t size);
typedef struct {
    void *ctx;
    CdzAssetRead read;
    uint32_t size, directory, metadata[3];
    uint16_t count;
    uint8_t ready, error;
} CdzAssets;
typedef CdzAssets CdAssets;
extern const uint16_t cdz_palette[256];

enum {
    CDZ_KEY_UP=1UL<<0, CDZ_KEY_DOWN=1UL<<1,
    CDZ_KEY_LEFT=1UL<<2, CDZ_KEY_RIGHT=1UL<<3,
    CDZ_KEY_FIRE=1UL<<4, CDZ_KEY_INTERACT=1UL<<5,
    CDZ_KEY_RUN=1UL<<6, CDZ_KEY_RELOAD=1UL<<7,
    CDZ_KEY_INVENTORY=1UL<<8, CDZ_KEY_CRAFT=1UL<<9,
    CDZ_KEY_MAP=1UL<<10, CDZ_KEY_PERKS=1UL<<11,
    CDZ_KEY_PAUSE=1UL<<12, CDZ_KEY_BACK=1UL<<13,
    CDZ_KEY_CONFIRM=1UL<<14, CDZ_KEY_SAVE=1UL<<15,
    CDZ_KEY_LOAD=1UL<<16, CDZ_KEY_MELEE=1UL<<17,
    CDZ_KEY_SNEAK=1UL<<18, CDZ_KEY_DROP=1UL<<19,
    CDZ_KEY_SWITCH=1UL<<20, CDZ_KEY_HELP=1UL<<21,
    CDZ_KEY_EXIT=1UL<<22
};
typedef enum {
    CDZ_SCREEN_TITLE, CDZ_SCREEN_PLAY, CDZ_SCREEN_PAUSE,
    CDZ_SCREEN_INVENTORY, CDZ_SCREEN_CRAFT, CDZ_SCREEN_PERKS,
    CDZ_SCREEN_MAP, CDZ_SCREEN_OPTIONS, CDZ_SCREEN_HELP,
    CDZ_SCREEN_CHARACTER, CDZ_SCREEN_DEATH, CDZ_SCREEN_CREDITS,
    CDZ_SCREEN_ACHIEVEMENTS, CDZ_SCREEN_ITEM_ACTIONS
} CdzScreen;
enum { CDZ_UI_SAVE=1u, CDZ_UI_LOAD=2u, CDZ_UI_QUIT=4u };
typedef struct {
    uint32_t last_keys, frame, seed;
    uint16_t event_timer;
    uint8_t screen, previous, selection, scroll, focus, difficulty, scenario;
    uint8_t requests, has_save, has_game, event_serial, event;
    uint8_t compact_hud, high_contrast, show_help, character, touch_active;
    uint8_t context_slot, context_gear, wave_ready, result;
    int16_t touch_x, touch_y;
} CdzUi;

bool cdz_assets_init(CdzAssets *assets, CdzAssetRead read, void *ctx);
void cdz_sprite(const CdzAssets *assets, const CdDraw *draw, uint16_t sprite,
                int x, int y);
void cdz_text(const CdDraw *draw, int x, int y, const char *text, uint8_t color);
void cdz_ui_init(CdzUi *ui, uint32_t seed, bool has_save);
/* Called exactly once per 20 Hz tick. This dispatches UI actions and advances
 * the game when appropriate; the runner must not call cdz_step a second time. */
void cdz_ui_input(CdzUi *ui, CdzGame *game, uint32_t keys);
/* Convert a touch to a key action. Hold/repeat is handled by the runner. */
uint32_t cdz_ui_touch(CdzUi *ui, int x, int y, int width, int height);
void cdz_ui_io_result(CdzUi *ui, CdzGame *game, uint8_t request, CdzResult result);
void cdz_render(const CdzGame *game, const CdzUi *ui, const CdDraw *draw,
                const CdzAssets *assets);
#ifdef __cplusplus
}
#endif
#endif
