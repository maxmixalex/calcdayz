#include "cdz/platform.h"
#include "../common/rgb565.h"
#include <sdk/calc/calc.hpp>
#include <sdk/os/file.hpp>
#include <sdk/os/input.hpp>
#include <sdk/os/mem.hpp>
#include <sdk/os/debug.hpp>
#include <appdef.hpp>

APP_NAME("CalcDayZ")
APP_DESCRIPTION("MiniDayZ survival")
APP_AUTHOR("CalcDayZ contributors")
APP_VERSION("1.0.0")

static CdzRgb565 surface;
static uint16_t *screen_backup;
static uint8_t *asset_bytes;
static uint32_t asset_size, epoch, touch_keys;
static const char save_name[] = "\\\\fls0\\calcdayz.sav";
static const char backup_name[] = "\\\\fls0\\calcdayz.bak";
static const char temp_name[] = "\\\\fls0\\calcdayz.tmp";

static unsigned bcd(uint8_t x) { return (x >> 4) * 10u + (x & 15u); }
static uint32_t rtc_ticks(void)
{
    /* SH7305 RTC, read without changing OS interrupt/timer configuration. */
    volatile const uint8_t *r = reinterpret_cast<volatile const uint8_t *>(0xA413FEC0);
    uint8_t sec, sub, minute, hour;
    do { sec = r[2]; minute = r[4]; hour = r[6]; sub = r[0]; } while (sec != r[2]);
    return ((bcd(hour) * 60u + bcd(minute)) * 60u + bcd(sec)) * 128u + sub;
}
static bool asset_read(void *, uint32_t off, void *data, uint16_t n)
{
    if (off > asset_size || n > asset_size - off) return false;
    memcpy(data, asset_bytes + off, n); return true;
}
bool cdz_platform_init(CdDraw *draw, CdzAssets *assets)
{
    /* The code image occupies the OS VRAM-backup area. Keep our own backup;
     * LCD_VRAMBackup()/calcInit() would overwrite executable instructions. */
    vram = LCD_GetVRAMAddress();
    LCD_GetSize(&width, &height);
    screen_backup = static_cast<uint16_t *>(malloc((size_t)width * height * 2u));
    if (!screen_backup) return false;
    memcpy(screen_backup, vram, (size_t)width * height * 2u);
    int f = open("\\\\fls0\\calcdayz.cdza", OPEN_READ);
    if (f < 0) { Debug_Printf(0, 0, false, 0, "Missing calcdayz.cdza"); LCD_Refresh(); cdz_platform_shutdown(); return false; }
    int length = lseek(f, 0, SEEK_END);
    if (length < 16 || lseek(f, 0, SEEK_SET) < 0) { close(f); cdz_platform_shutdown(); return false; }
    asset_size = (uint32_t)length;
    asset_bytes = static_cast<uint8_t *>(malloc(asset_size));
    if (!asset_bytes || read(f, asset_bytes, length) != length) {
        close(f); cdz_platform_shutdown(); return false;
    }
    close(f);
    if (!cdz_assets_init(assets, asset_read, NULL)) { cdz_platform_shutdown(); return false; }
    surface.pixels = vram; surface.width = 320; surface.height = 528; surface.stride = width;
    draw->ctx = &surface; draw->w = 320; draw->h = 528;
    draw->fill = cdz_rgb_fill; draw->span = cdz_rgb_span;
    epoch = rtc_ticks();
    return true;
}
void cdz_platform_shutdown(void)
{
    free(asset_bytes); asset_bytes = NULL;
    if (screen_backup) {
        memcpy(vram, screen_backup, (size_t)width * height * 2u);
        LCD_Refresh(); free(screen_backup); screen_backup = NULL;
    }
}
uint32_t cdz_platform_millis(void)
{
    uint32_t now = rtc_ticks();
    uint32_t t = now >= epoch ? now - epoch : now + 86400u * 128u - epoch;
    return (t >> 7) * 1000u + (((t & 127u) * 1000u) >> 7);
}
void cdz_platform_sleep(uint32_t ms)
{
    uint32_t start = cdz_platform_millis();
    while ((uint32_t)(cdz_platform_millis() - start) < ms) __asm__ volatile("nop");
}
void cdz_platform_present(void) { LCD_Refresh(); }
uint32_t cdz_platform_keys(CdzUi *ui)
{
    uint32_t a, b, k = 0;
    getKey(&a, &b);
#define MAP(key, action) if (testKey(a, b, KEY_##key)) k |= CDZ_KEY_##action
    MAP(UP, UP); MAP(DOWN, DOWN); MAP(LEFT, LEFT); MAP(RIGHT, RIGHT);
    MAP(EXE, CONFIRM); MAP(EXE, INTERACT); MAP(Z, FIRE); MAP(SHIFT, RUN);
    MAP(X, MELEE); MAP(Y, RELOAD); MAP(KEYBOARD, INVENTORY); MAP(1, CRAFT);
    MAP(2, MAP); MAP(3, PERKS); MAP(4, SAVE); MAP(5, LOAD); MAP(6, HELP);
    MAP(0, SWITCH); MAP(7, SNEAK); MAP(BACKSPACE, DROP); MAP(CLEAR, BACK);
#undef MAP
    if (testKey(a,b,KEY_CLEAR) && testKey(a,b,KEY_SHIFT)) k |= CDZ_KEY_EXIT;
    InputEvent event = {};
    GetInput(&event, 0xFFFFFFFFu, 0x10u);
    if (event.type == EVENT_TOUCH) {
        if (event.data.touch_single.direction == TOUCH_UP) touch_keys = 0;
        else touch_keys = cdz_ui_touch(ui, event.data.touch_single.p1_x,
                                       event.data.touch_single.p1_y, 320, 528);
    }
    return k | touch_keys;
}
static size_t save_write(void *ctx, const void *data, size_t n)
{ int r = write(*static_cast<int *>(ctx), data, (int)n); return r < 0 ? 0u : (size_t)r; }
static size_t save_read(void *ctx, void *data, size_t n)
{ int r = read(*static_cast<int *>(ctx), data, (int)n); return r < 0 ? 0u : (size_t)r; }
static int save_seek(void *ctx, uint32_t offset)
{ return lseek(*static_cast<int *>(ctx), (int)offset, SEEK_SET) < 0 ? -1 : 0; }
bool cdz_platform_has_save(void)
{
    int f = open(save_name, OPEN_READ);
    if (f < 0) f = open(backup_name, OPEN_READ);
    if (f >= 0) close(f);
    return f >= 0;
}
CdzResult cdz_platform_load(CdzGame *g)
{
    int f = open(save_name, OPEN_READ);
    CdzResult r = f >= 0 ? cdz_load(g, save_read, save_seek, &f) : CDZ_ERR_IO;
    if (f >= 0) close(f);
    if (r != CDZ_OK) {
        f = open(backup_name, OPEN_READ);
        if (f >= 0) { r = cdz_load(g, save_read, save_seek, &f); close(f); }
    }
    return r;
}
CdzResult cdz_platform_save(const CdzGame *g)
{
    remove(temp_name);
    int f = open(temp_name, OPEN_CREATE | OPEN_WRITE);
    if (f < 0) return CDZ_ERR_IO;
    CdzResult r = cdz_save(g, save_write, &f);
    if (close(f) < 0) r = CDZ_ERR_IO;
    if (r == CDZ_OK) {
        f = open(save_name, OPEN_READ);
        if (f >= 0) { close(f); remove(backup_name); if (rename(save_name, backup_name) < 0) r = CDZ_ERR_IO; }
        if (r == CDZ_OK && rename(temp_name, save_name) < 0) {
            rename(backup_name, save_name); r = CDZ_ERR_IO;
        }
    }
    if (r != CDZ_OK) remove(temp_name);
    return r;
}

extern "C" unsigned char bss_start[], bss_end[];
extern "C" void cdz_entry(void)
{
    /* .bin loading does not initialize ELF NOBITS sections. */
    for (unsigned char *p = bss_start; p != bss_end; ++p) *p = 0;
    cdz_run(141u);
}
