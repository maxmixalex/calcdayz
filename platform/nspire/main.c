#include <libndls.h>
#include "cdz/platform.h"
#include "../common/rgb565.h"
#include "../common/stdio_storage.h"
#include <stdlib.h>
#include <string.h>

static CdzRgb565 surface;
static uint8_t *asset_bytes;
static uint32_t asset_size;
/* The CX's second SP804 channel is used only while CalcDayZ is active. */
static volatile uint32_t *const timer2 = (volatile uint32_t *)0x900D0020;
static uint32_t old_timer_load, old_timer_control;
static bool started;
/* Stock newlib 4.5 calls the optional ELF finalizer; this C-only program has no
 * .fini body. Ndless owns startup, atexit and display restoration. */
void _fini(void) __attribute__((weak));
void _fini(void) { }
static bool asset_read(void *ctx, uint32_t offset, void *data, uint16_t n)
{
    (void)ctx;
    if (offset > asset_size || n > asset_size - offset) return false;
    memcpy(data, asset_bytes + offset, n); return true;
}
bool cdz_platform_init(CdDraw *draw, CdzAssets *assets)
{
    if (!has_colors) { show_msgbox("CalcDayZ", "This build requires a TI-Nspire CX."); return false; }
    FILE *f = fopen("calcdayz.cdza.tns", "rb");
    if (!f) f = fopen("calcdayz.cdza", "rb");
    if (!f) { show_msgbox("CalcDayZ", "Put calcdayz.cdza.tns beside CalcDayZ.tns."); return false; }
    if (fseek(f, 0, SEEK_END) || ftell(f) < 16) { fclose(f); return false; }
    asset_size = (uint32_t)ftell(f); rewind(f);
    asset_bytes = malloc(asset_size);
    surface.pixels = malloc(320u * 240u * sizeof(uint16_t));
    if (!asset_bytes || !surface.pixels || fread(asset_bytes, 1, asset_size, f) != asset_size) {
        fclose(f); free(asset_bytes); free(surface.pixels); return false;
    }
    fclose(f);
    if (!cdz_assets_init(assets, asset_read, NULL) || !lcd_init(SCR_320x240_565)) {
        free(asset_bytes); free(surface.pixels); return false;
    }
    surface.stride = surface.width = 320; surface.height = 240;
    draw->ctx = &surface; draw->w = 320; draw->h = 240;
    draw->fill = cdz_rgb_fill; draw->span = cdz_rgb_span;
    old_timer_load = timer2[0]; old_timer_control = timer2[2];
    timer2[2] = 0; timer2[0] = UINT32_MAX; timer2[2] = 0xC2u;
    started = true;
    return true;
}
void cdz_platform_shutdown(void)
{
    if (started) {
        timer2[2] = 0; timer2[0] = old_timer_load; timer2[2] = old_timer_control;
        lcd_init(SCR_TYPE_INVALID);
    }
    free(surface.pixels); free(asset_bytes);
    surface.pixels = NULL; asset_bytes = NULL; started = false;
}
uint32_t cdz_platform_millis(void)
{
    uint32_t t = UINT32_MAX - timer2[1];
    return (t >> 15) * 1000u + (((t & 32767u) * 1000u) >> 15);
}
void cdz_platform_sleep(uint32_t ms) { msleep(ms); }
void cdz_platform_present(void) { lcd_blit(surface.pixels, SCR_320x240_565); }
uint32_t cdz_platform_keys(CdzUi *ui)
{
    (void)ui;
    uint32_t k = 0;
#define MAP(key, action) if (isKeyPressed(KEY_NSPIRE_##key)) k |= CDZ_KEY_##action
    MAP(UP, UP); MAP(DOWN, DOWN); MAP(LEFT, LEFT); MAP(RIGHT, RIGHT);
    MAP(SPACE, FIRE); MAP(ENTER, CONFIRM); MAP(ENTER, INTERACT); MAP(E, INTERACT);
    MAP(SHIFT, RUN); MAP(CTRL, SNEAK); MAP(R, RELOAD); MAP(I, INVENTORY);
    MAP(C, CRAFT); MAP(M, MAP); MAP(P, PERKS); MAP(ESC, BACK); MAP(F, MELEE);
    MAP(Q, DROP); MAP(X, SWITCH); MAP(H, HELP); MAP(S, SAVE); MAP(L, LOAD);
#undef MAP
    if (isKeyPressed(KEY_NSPIRE_CTRL) && isKeyPressed(KEY_NSPIRE_ESC)) k |= CDZ_KEY_EXIT;
    return k;
}
bool cdz_platform_has_save(void) { return cdz_file_exists("calcdayz.sav.tns") || cdz_file_exists("calcdayz.bak.tns"); }
CdzResult cdz_platform_save(const CdzGame *g) { return cdz_file_save(g, "calcdayz.sav.tns", "calcdayz.tmp.tns", "calcdayz.bak.tns"); }
CdzResult cdz_platform_load(CdzGame *g) { return cdz_file_load_backup(g, "calcdayz.sav.tns", "calcdayz.bak.tns"); }
int main(int argc, char **argv)
{
    (void)argc;
    enable_relative_paths(argv);
    return cdz_run(141u);
}
