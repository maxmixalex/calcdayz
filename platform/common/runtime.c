#include "cdz/platform.h"

CdzApp cdz_app;

bool cdz_app_start(uint32_t seed)
{
    if (!cdz_platform_init(&cdz_app.draw, &cdz_app.assets)) return false;
    cdz_ui_init(&cdz_app.ui, seed, cdz_platform_has_save());
    cdz_app.running = 1;
    cdz_app.frames = 0;
    cdz_app.next_tick = cdz_platform_millis();
    return true;
}

void cdz_app_step(uint32_t keys)
{
    uint8_t requests;
    cdz_ui_input(&cdz_app.ui, &cdz_app.game, keys);
    requests = cdz_app.ui.requests;
    cdz_app.ui.requests = 0;
    if (requests & CDZ_UI_SAVE) {
        CdzResult r = cdz_platform_save(&cdz_app.game);
        cdz_ui_io_result(&cdz_app.ui, &cdz_app.game, CDZ_UI_SAVE, r);
    }
    if (requests & CDZ_UI_LOAD) {
        CdzResult r = cdz_platform_load(&cdz_app.game);
        cdz_ui_io_result(&cdz_app.ui, &cdz_app.game, CDZ_UI_LOAD, r);
    }
    if (requests & CDZ_UI_QUIT) cdz_app.running = 0;
}

void cdz_app_draw(void)
{
    cdz_render(&cdz_app.game, &cdz_app.ui, &cdz_app.draw, &cdz_app.assets);
    cdz_platform_present();
    ++cdz_app.frames;
}

void cdz_app_stop(void)
{
    cdz_platform_shutdown();
    cdz_app.running = 0;
}

int cdz_run(uint32_t seed)
{
    uint32_t pending = 0;
    if (!cdz_app_start(seed)) return 1;
    while (cdz_app.running) {
        uint32_t now = cdz_platform_millis();
        uint32_t keys = cdz_platform_keys(&cdz_app.ui);
        pending |= keys;
        if ((int32_t)(now - cdz_app.next_tick) >= 0) {
            unsigned catchup = 0;
            do {
                cdz_app_step(catchup ? keys : pending);
                cdz_app.next_tick += 1000u / CDZ_TICK_HZ;
                ++catchup;
            } while (cdz_app.running && catchup < 5u &&
                     (int32_t)(now - cdz_app.next_tick) >= 0);
            pending = 0;
            /* Suspend gaps and a blocking save must not fast-forward survival. */
            if (catchup == 5u ||
                (int32_t)(cdz_platform_millis() - cdz_app.next_tick) > 250)
                cdz_app.next_tick = cdz_platform_millis() + 1000u / CDZ_TICK_HZ;
            cdz_app_draw();
        } else cdz_platform_sleep(1);
    }
    cdz_app_stop();
    return 0;
}
