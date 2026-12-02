#define _POSIX_C_SOURCE 200809L
#include "cdz/platform.h"
#include "../common/rgb565.h"
#include "../common/stdio_storage.h"
#include <SDL.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static CdzRgb565 surface;
static FILE *asset_file;
static int viewport_w = 320, viewport_h = 240, headless;
static const char *asset_path = "assets/calcdayz.cdza";
static const char *save_path = "calcdayz.sav";
static char temp_path[1024], backup_path[1024];
static uint32_t held, touch_keys;

static uint32_t key_action(SDL_Scancode key)
{
    switch (key) {
    case SDL_SCANCODE_UP: case SDL_SCANCODE_W: return CDZ_KEY_UP;
    case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: return CDZ_KEY_DOWN;
    case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: return CDZ_KEY_LEFT;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: return CDZ_KEY_RIGHT;
    case SDL_SCANCODE_SPACE: return CDZ_KEY_FIRE;
    case SDL_SCANCODE_E: return CDZ_KEY_INTERACT;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return CDZ_KEY_RUN;
    case SDL_SCANCODE_R: return CDZ_KEY_RELOAD;
    case SDL_SCANCODE_I: case SDL_SCANCODE_TAB: return CDZ_KEY_INVENTORY;
    case SDL_SCANCODE_C: return CDZ_KEY_CRAFT;
    case SDL_SCANCODE_M: return CDZ_KEY_MAP;
    case SDL_SCANCODE_P: return CDZ_KEY_PERKS;
    case SDL_SCANCODE_ESCAPE: return CDZ_KEY_BACK;
    case SDL_SCANCODE_RETURN: return CDZ_KEY_CONFIRM;
    case SDL_SCANCODE_F5: return CDZ_KEY_SAVE;
    case SDL_SCANCODE_F9: return CDZ_KEY_LOAD;
    case SDL_SCANCODE_F: return CDZ_KEY_MELEE;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return CDZ_KEY_SNEAK;
    case SDL_SCANCODE_Q: return CDZ_KEY_DROP;
    case SDL_SCANCODE_X: return CDZ_KEY_SWITCH;
    case SDL_SCANCODE_H: case SDL_SCANCODE_F1: return CDZ_KEY_HELP;
    default: return 0;
    }
}

bool cdz_platform_init(CdDraw *draw, CdzAssets *assets)
{
    if (SDL_Init(headless ? SDL_INIT_TIMER : SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL initialization: %s\n", SDL_GetError()); return false;
    }
    surface.width = viewport_w; surface.height = viewport_h; surface.stride = viewport_w;
    surface.pixels = calloc((size_t)viewport_w * viewport_h, sizeof(uint16_t));
    if (!surface.pixels) { SDL_Quit(); return false; }
    if (!headless) {
        window = SDL_CreateWindow("CalcDayZ", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                  viewport_w * 2, viewport_h * 2, SDL_WINDOW_RESIZABLE);
        if (window) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
        if (window && !renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        if (renderer) texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
                                                   SDL_TEXTUREACCESS_STREAMING, viewport_w, viewport_h);
        if (!texture) { fprintf(stderr, "SDL display: %s\n", SDL_GetError()); cdz_platform_shutdown(); return false; }
        SDL_RenderSetLogicalSize(renderer, viewport_w, viewport_h);
    }
    draw->ctx = &surface; draw->w = (int16_t)viewport_w; draw->h = (int16_t)viewport_h;
    draw->fill = cdz_rgb_fill; draw->span = cdz_rgb_span;
    asset_file = fopen(asset_path, "rb");
    if (!asset_file || !cdz_assets_init(assets, cdz_file_asset, asset_file)) {
        fprintf(stderr, "Cannot load CalcDayZ asset pack: %s\n", asset_path);
        cdz_platform_shutdown(); return false;
    }
    return true;
}
void cdz_platform_shutdown(void)
{
    if (asset_file) fclose(asset_file);
    asset_file = NULL;
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    texture = NULL; renderer = NULL; window = NULL;
    free(surface.pixels); surface.pixels = NULL;
    SDL_Quit();
}
uint32_t cdz_platform_millis(void) { return SDL_GetTicks(); }
void cdz_platform_sleep(uint32_t ms) { SDL_Delay(ms); }
void cdz_platform_present(void)
{
    if (headless) return;
    SDL_UpdateTexture(texture, NULL, surface.pixels, surface.stride * (int)sizeof(uint16_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}
uint32_t cdz_platform_keys(CdzUi *ui)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) return held | CDZ_KEY_EXIT;
        if (e.type == SDL_KEYDOWN && !e.key.repeat) held |= key_action(e.key.keysym.scancode);
        if (e.type == SDL_KEYUP) held &= ~key_action(e.key.keysym.scancode);
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            held = touch_keys = 0;
        if (e.type == SDL_MOUSEBUTTONDOWN ||
            (e.type == SDL_MOUSEMOTION && e.motion.state & SDL_BUTTON_LMASK)) {
            int x = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x;
            int y = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
            float lx, ly;
            SDL_RenderWindowToLogical(renderer, x, y, &lx, &ly);
            touch_keys = cdz_ui_touch(ui, (int)lx, (int)ly, viewport_w, viewport_h);
        }
        if (e.type == SDL_MOUSEBUTTONUP) touch_keys = 0;
    }
    return held | touch_keys;
}
static bool save_paths(void)
{
    return snprintf(temp_path, sizeof temp_path, "%s.tmp", save_path) < (int)sizeof temp_path &&
           snprintf(backup_path, sizeof backup_path, "%s.bak", save_path) < (int)sizeof backup_path;
}
bool cdz_platform_has_save(void) { return save_paths() && (cdz_file_exists(save_path) || cdz_file_exists(backup_path)); }
CdzResult cdz_platform_save(const CdzGame *g)
{
    if (!save_paths()) return CDZ_ERR_IO;
    return cdz_file_save(g, save_path, temp_path, backup_path);
}
CdzResult cdz_platform_load(CdzGame *g) { return save_paths() ? cdz_file_load_backup(g, save_path, backup_path) : CDZ_ERR_IO; }

static int screenshot(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", viewport_w, viewport_h);
    for (int y = 0; y < viewport_h; ++y) for (int x = 0; x < viewport_w; ++x) {
        unsigned c = surface.pixels[y * surface.stride + x];
        unsigned char p[3] = { (unsigned char)(((c >> 11) * 255u) / 31u),
            (unsigned char)((((c >> 5) & 63u) * 255u) / 63u),
            (unsigned char)(((c & 31u) * 255u) / 31u) };
        if (fwrite(p, 1, 3, f) != 3) { fclose(f); return 0; }
    }
    return fclose(f) == 0;
}
static int parse_screen(const char *name)
{
    static const char *const names[] = {"title", "play", "pause", "inventory", "craft", "perks", "map", "options", "help", "character", "death", "credits", "achievements"};
    for (unsigned i = 0; i < sizeof names / sizeof *names; ++i) if (!strcmp(name, names[i])) return (int)i;
    return -1;
}
int main(int argc, char **argv)
{
    uint32_t seed = 141u, ticks = 0;
    const char *shot = NULL;
    int screen = -1, benchmark = 0, save_after = 0, load_first = 0, script = 0;
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (!strcmp(a, "--headless")) headless = 1;
        else if (!strcmp(a, "--benchmark")) benchmark = headless = 1;
        else if (!strcmp(a, "--save")) save_after = 1;
        else if (!strcmp(a, "--load")) load_first = 1;
        else if (!strcmp(a, "--script")) script = 1;
        else if (i + 1 < argc && !strcmp(a, "--width")) viewport_w = atoi(argv[++i]);
        else if (i + 1 < argc && !strcmp(a, "--height")) viewport_h = atoi(argv[++i]);
        else if (i + 1 < argc && !strcmp(a, "--seed")) seed = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (i + 1 < argc && !strcmp(a, "--ticks")) ticks = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (i + 1 < argc && !strcmp(a, "--assets")) asset_path = argv[++i];
        else if (i + 1 < argc && !strcmp(a, "--save-path")) save_path = argv[++i];
        else if (i + 1 < argc && !strcmp(a, "--screenshot")) shot = argv[++i];
        else if (i + 1 < argc && !strcmp(a, "--screen")) { screen = parse_screen(argv[++i]); if (screen < 0) return 2; }
        else {
            fprintf(stderr, "Usage: %s [--headless] [--width 320 --height 240] [--assets FILE]\n"
                "  [--ticks N] [--benchmark] [--script] [--screen title|play|inventory|craft|map|...]\n"
                "  [--seed N] [--screenshot image.ppm] [--save|--load] [--save-path FILE]\n", argv[0]);
            return !strcmp(a, "--help") ? 0 : 2;
        }
    }
    if (viewport_w < 160 || viewport_w > 1024 || viewport_h < 160 || viewport_h > 1024) return 2;
    if (!headless && !shot && !ticks && screen < 0) return cdz_run(seed);
    headless = 1;
    if (!cdz_app_start(seed)) return 1;
    if (screen != CDZ_SCREEN_TITLE || ticks || load_first) {
        cdz_init(&cdz_app.game, seed, CDZ_NOVICE);
        cdz_app.ui.has_game = 1;
        cdz_app.ui.screen = CDZ_SCREEN_PLAY;
    }
    if (load_first && cdz_platform_load(&cdz_app.game) != CDZ_OK) { cdz_app_stop(); return 3; }
    uint64_t begin = SDL_GetPerformanceCounter();
    for (uint32_t i = 0; i < ticks; ++i) {
        uint32_t keys = 0;
        if (script) {
            static const uint32_t directions[] = {CDZ_KEY_RIGHT, CDZ_KEY_DOWN, CDZ_KEY_LEFT, CDZ_KEY_UP};
            keys = directions[(i / 160u) & 3u];
            if (i % 11u == 0) keys |= CDZ_KEY_INTERACT;
            if (i % 7u == 0) keys |= CDZ_KEY_MELEE;
        }
        cdz_app_step(keys);
        cdz_app_draw();
    }
    double seconds = (double)(SDL_GetPerformanceCounter() - begin) / (double)SDL_GetPerformanceFrequency();
    if (screen >= 0) cdz_app.ui.screen = (uint8_t)screen;
    cdz_app_draw();
    int ok = !shot || screenshot(shot);
    if (save_after) ok &= cdz_platform_save(&cdz_app.game) == CDZ_OK;
    if (benchmark || ticks) printf("{\"backend\":\"desktop-sdl2\",\"width\":%d,\"height\":%d,\"frames\":%u,\"seconds\":%.6f,\"fps\":%.3f,\"game_bytes\":%zu,\"app_bytes\":%zu,\"ticks\":%u,\"hash\":%u,\"valid\":%d}\n",
        viewport_w, viewport_h, (unsigned)ticks, seconds, seconds > 0 ? ticks / seconds : 0.0,
        sizeof(CdzGame), sizeof(CdzApp), (unsigned)cdz_app.game.ticks,
        (unsigned)cdz_state_hash(&cdz_app.game), cdz_validate(&cdz_app.game));
    cdz_app_stop();
    return ok ? 0 : 4;
}
