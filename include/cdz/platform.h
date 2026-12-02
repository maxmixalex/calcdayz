#ifndef CDZ_PLATFORM_H
#define CDZ_PLATFORM_H
#include "cdz/render.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Implemented by exactly one native backend. Rendering never allocates in the
 * model. The platform owns display memory and nonvolatile storage. */
bool cdz_platform_init(CdDraw *draw, CdzAssets *assets);
void cdz_platform_shutdown(void);
uint32_t cdz_platform_millis(void);
void cdz_platform_sleep(uint32_t milliseconds);
uint32_t cdz_platform_keys(CdzUi *ui);
void cdz_platform_present(void);
bool cdz_platform_has_save(void);
CdzResult cdz_platform_save(const CdzGame *game);
CdzResult cdz_platform_load(CdzGame *game);

typedef struct {
    CdzGame game;
    CdzUi ui;
    CdDraw draw;
    CdzAssets assets;
    uint32_t next_tick, frames;
    uint8_t running;
} CdzApp;
extern CdzApp cdz_app;
bool cdz_app_start(uint32_t seed);
void cdz_app_step(uint32_t keys);
void cdz_app_draw(void);
void cdz_app_stop(void);
int cdz_run(uint32_t seed);

#ifdef __cplusplus
}
#endif
#endif
