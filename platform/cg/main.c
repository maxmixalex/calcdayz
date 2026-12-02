#include "cdz/platform.h"
#include "../common/rgb565.h"
#include "../common/stdio_storage.h"
#include <gint/display.h>
#include <gint/keyboard.h>
#include <gint/clock.h>
#include <gint/rtc.h>
#include <string.h>

static CdzRgb565 surface;
static FILE *asset_file;
static uint32_t epoch, asset_size;
static uint8_t cache[4][1024];
static uint32_t cache_tag[4];
static uint16_t cache_size[4];
static bool asset_read(void *ctx, uint32_t offset, void *data, uint16_t n)
{
    (void)ctx;
    uint8_t *out = data;
    if (offset > asset_size || n > asset_size - offset) return false;
    while (n) {
        uint32_t block = offset >> 10;
        unsigned slot = block & 3u, pos = offset & 1023u;
        if (cache_tag[slot] != block) {
            if (fseek(asset_file, (long)(block << 10), SEEK_SET)) return false;
            cache_size[slot] = (uint16_t)fread(cache[slot], 1, 1024, asset_file);
            cache_tag[slot] = block;
        }
        if (pos >= cache_size[slot]) return false;
        unsigned count = cache_size[slot] - pos;
        if (count > n) count = n;
        memcpy(out, cache[slot] + pos, count);
        out += count; offset += count; n -= count;
    }
    return true;
}
bool cdz_platform_init(CdDraw *draw, CdzAssets *assets)
{
    asset_file = fopen("/calcdayz.cdza", "rb");
    if (!asset_file) asset_file = fopen("calcdayz.cdza", "rb");
    if (!asset_file) {
        dclear(C_WHITE); dtext(8, 8, C_BLACK, "Missing calcdayz.cdza in storage root"); dupdate(); getkey(); return false;
    }
    if (fseek(asset_file, 0, SEEK_END)) { fclose(asset_file); return false; }
    long length = ftell(asset_file);
    if (length < 16) { fclose(asset_file); return false; }
    asset_size = (uint32_t)length;
    for (unsigned i = 0; i < 4; ++i) cache_tag[i] = UINT32_MAX;
    if (!cdz_assets_init(assets, asset_read, NULL)) { fclose(asset_file); return false; }
    dclear(C_BLACK);
    /* CG10/20/50 hardware is 396x224; the specified 384x216 game view is centred. */
    surface.pixels = gint_vram + 4 * DWIDTH + 6;
    surface.stride = DWIDTH; surface.width = 384; surface.height = 216;
    draw->ctx = &surface; draw->w = 384; draw->h = 216;
    draw->fill = cdz_rgb_fill; draw->span = cdz_rgb_span;
    epoch = rtc_ticks();
    return true;
}
void cdz_platform_shutdown(void) { if (asset_file) fclose(asset_file); asset_file = NULL; }
uint32_t cdz_platform_millis(void)
{
    uint32_t now = rtc_ticks();
    uint32_t t = now >= epoch ? now - epoch : now + 86400u * 128u - epoch;
    return (t >> 7) * 1000u + (((t & 127u) * 1000u) >> 7);
}
void cdz_platform_sleep(uint32_t ms) { sleep_us(ms * 1000u); }
void cdz_platform_present(void) { dupdate(); }
uint32_t cdz_platform_keys(CdzUi *ui)
{
    (void)ui;
    uint32_t k = 0;
    clearevents();
#define MAP(key, action) if (keydown(KEY_##key)) k |= CDZ_KEY_##action
    MAP(UP, UP); MAP(DOWN, DOWN); MAP(LEFT, LEFT); MAP(RIGHT, RIGHT);
    MAP(SHIFT, FIRE); MAP(EXE, CONFIRM); MAP(EXE, INTERACT); MAP(ALPHA, RUN);
    MAP(7, SNEAK); MAP(4, MELEE); MAP(5, RELOAD); MAP(F1, INVENTORY);
    MAP(F2, CRAFT); MAP(F3, MAP); MAP(F4, PERKS); MAP(F5, SAVE);
    MAP(F6, HELP); MAP(DEL, DROP); MAP(EXIT, BACK); MAP(0, SWITCH);
#undef MAP
    if (keydown(KEY_SHIFT) && keydown(KEY_EXIT)) k |= CDZ_KEY_EXIT;
    return k;
}
bool cdz_platform_has_save(void) { return cdz_file_exists("/calcdayz.sav") || cdz_file_exists("/calcdayz.bak"); }
CdzResult cdz_platform_save(const CdzGame *g) { return cdz_file_save(g, "/calcdayz.sav", "/calcdayz.tmp", "/calcdayz.bak"); }
CdzResult cdz_platform_load(CdzGame *g) { return cdz_file_load_backup(g, "/calcdayz.sav", "/calcdayz.bak"); }
int main(void) { return cdz_run(141u); }
