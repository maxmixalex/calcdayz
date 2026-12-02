#include "cdz/platform.h"
#include "resources.h"
#include <fileioc.h>
#include <graphx.h>
#include <keypadc.h>
#include <sys/timers.h>
#include <ti/screen.h>
#include <string.h>

static uint16_t saved_timer_control;
static uint32_t saved_timer_count;
static uint8_t graphics_started;
static uint16_t color_cache[32];
static uint8_t index_cache[32], cache_next;

static void graphics_begin(void)
{
    gfx_Begin();
    for (unsigned i = 0; i < 256; ++i) {
        uint16_t c = cdz_palette[i];
        gfx_palette[i] = gfx_RGBTo1555((c >> 11) << 3, ((c >> 5) & 63) << 2, (c & 31) << 3);
    }
    gfx_SetDrawBuffer();
    graphics_started = 1;
}
static void graphics_end(void) { if (graphics_started) gfx_End(); graphics_started = 0; }
static uint8_t color_index(uint16_t c)
{
    for (unsigned i = 0; i < 32; ++i) if (color_cache[i] == c) return index_cache[i];
    uint8_t best = 0;
    uint32_t distance = UINT32_MAX;
    for (unsigned i = 0; i < 256; ++i) {
        if (cdz_palette[i] == c) { best = (uint8_t)i; break; }
        int r = (c >> 11) - (cdz_palette[i] >> 11);
        int g = ((c >> 5) & 63) - ((cdz_palette[i] >> 5) & 63);
        int b = (c & 31) - (cdz_palette[i] & 31);
        uint32_t d = (uint32_t)(r*r + g*g + b*b);
        if (d < distance) { distance = d; best = (uint8_t)i; }
    }
    color_cache[cache_next] = c; index_cache[cache_next] = best;
    cache_next = (cache_next + 1u) & 31u;
    return best;
}
static void fill(void *ctx, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c)
{
    (void)ctx;
    if (w <= 0 || h <= 0) return;
    gfx_SetColor(color_index(c));
    gfx_FillRectangle(x, y, (unsigned)w, (uint8_t)h);
}
static void span(void *ctx, int16_t x, int16_t y, const uint8_t *p, uint16_t n, const uint16_t *palette)
{
    (void)ctx; (void)palette;
    if (y < 0 || y >= 240) return;
    if (x < 0) { unsigned skip = (unsigned)-x; if (skip >= n) return; p += skip; n -= skip; x = 0; }
    if (x >= 320) return;
    if (n > 320u - (unsigned)x) n = 320u - (unsigned)x;
    /* The renderer emits only opaque runs, already clipped in normal use. */
    memcpy(&gfx_vbuffer[y][x], p, n);
}
bool cdz_platform_init(CdDraw *draw, CdzAssets *assets)
{
    if (!cdz_ce_resources_init(assets)) {
        os_ClrHome(); os_PutStrFull("Missing CDZDATA/CDZA AppVars"); return false;
    }
    draw->ctx = NULL; draw->w = 320; draw->h = 240; draw->fill = fill; draw->span = span;
    graphics_begin();
    ti_SetGCBehavior(graphics_end, graphics_begin);
    saved_timer_control = timer_Control;
    saved_timer_count = timer_Get(3);
    timer_Disable(3); timer_Set(3, 0);
    timer_Enable(3, TIMER_32K, TIMER_NOINT, TIMER_UP);
    return true;
}
void cdz_platform_shutdown(void)
{
    timer_Disable(3); timer_Set(3, saved_timer_count);
    timer_Control = saved_timer_control;
    ti_SetGCBehavior(NULL, NULL);
    graphics_end();
}
uint32_t cdz_platform_millis(void)
{
    uint32_t ticks = timer_Get(3);
    return (ticks >> 15) * 1000UL + (((ticks & 32767UL) * 1000UL) >> 15);
}
void cdz_platform_sleep(uint32_t ms) { delay((unsigned int)ms); }
void cdz_platform_present(void) { gfx_SwapDraw(); }
uint32_t cdz_platform_keys(CdzUi *ui)
{
    (void)ui;
    kb_Scan();
    uint32_t k = 0;
    if (kb_Data[7] & kb_Up) k |= CDZ_KEY_UP;
    if (kb_Data[7] & kb_Down) k |= CDZ_KEY_DOWN;
    if (kb_Data[7] & kb_Left) k |= CDZ_KEY_LEFT;
    if (kb_Data[7] & kb_Right) k |= CDZ_KEY_RIGHT;
    if (kb_Data[1] & kb_2nd) k |= CDZ_KEY_FIRE;
    if (kb_Data[6] & kb_Enter) k |= CDZ_KEY_CONFIRM | CDZ_KEY_INTERACT;
    if (kb_Data[2] & kb_Alpha) k |= CDZ_KEY_RUN;
    if (kb_Data[3] & kb_7) k |= CDZ_KEY_SNEAK;
    if (kb_Data[3] & kb_4) k |= CDZ_KEY_MELEE;
    if (kb_Data[4] & kb_5) k |= CDZ_KEY_RELOAD;
    if (kb_Data[1] & kb_Yequ) k |= CDZ_KEY_INVENTORY;
    if (kb_Data[1] & kb_Window) k |= CDZ_KEY_CRAFT;
    if (kb_Data[1] & kb_Zoom) k |= CDZ_KEY_MAP;
    if (kb_Data[1] & kb_Trace) k |= CDZ_KEY_PERKS;
    if (kb_Data[1] & kb_Graph) k |= CDZ_KEY_SAVE;
    if (kb_Data[1] & kb_Mode) k |= CDZ_KEY_HELP;
    if (kb_Data[1] & kb_Del) k |= CDZ_KEY_DROP;
    if (kb_Data[6] & kb_Clear) k |= CDZ_KEY_BACK;
    if (kb_Data[3] & kb_0) k |= CDZ_KEY_SWITCH;
    if ((kb_Data[6] & kb_Clear) && (kb_Data[1] & kb_2nd)) k |= CDZ_KEY_EXIT;
    return k;
}
int cdz_ce_main(void) { return cdz_run(141u); }
