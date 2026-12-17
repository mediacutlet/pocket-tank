#include "brightness.h"
#include "display_port.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#ifdef TANK_P4
#include "backlight_map.h"
#include "render.h"
#include "esp_timer.h"
#endif

static const char *TAG = "brightness";
static int s_pct = 100, s_applied = -1;
static int s_saved = 100;   /* the level last read from or written to NVS (brightness_restore) */

static bool level_ok(int pct) { return pct >= 5 && pct <= 100 && pct % 5 == 0; }   /* the slider's steps (0.3.9; 30 / 60 / 100 before) */

void brightness_init(void) {
    nvs_handle_t h; uint8_t v;
    if (nvs_open("tank", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_u8(h, "bright", &v) == ESP_OK && level_ok(v)) s_pct = v;
    nvs_close(h);
    s_saved = s_pct;
}
void brightness_save(void) {
    s_saved = s_pct;
    nvs_handle_t h;
    if (nvs_open("tank", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "bright", (uint8_t)s_pct); nvs_commit(h); nvs_close(h);
}
int brightness_level(void) { return s_pct; }
bool brightness_set_level(int pct) {
    if (!level_ok(pct)) return false;
    s_pct = pct; brightness_save(); s_applied = -1;
    ESP_LOGI(TAG, "level %d%%", s_pct);
    return true;
}
void brightness_preview(int pct) { if (level_ok(pct)) { s_pct = pct; s_applied = -1; } }
void brightness_restore(void) { s_pct = s_saved; s_applied = -1; }   /* a preview undone: the saved level back, nothing written */
void brightness_cycle(void) { brightness_set_level(s_pct == 100 ? 60 : s_pct == 60 ? 30 : 100); }
#ifdef TANK_P4
static bl_k_settle_t s_ks;                 /* the picture's k, held still while the slider moves (backlight_map.h) */
static bool s_raw;                         /* the director wrote the panel itself: the picture undimmed until the next level */
void brightness_director_raw(void) { s_raw = true; }
#endif
void brightness_apply(bool night) {
#ifdef TANK_P4
    const int target = bl_level(s_pct, night);   /* (backlight_map.h: the same arithmetic as before, in one place with k's) */
#else
    int target = s_pct * 255 / 100;
    if (night) target = target * 6 / 10;
#endif
#ifdef TANK_P4
    if (target != s_applied) { display_port_set_brightness((uint8_t)target); s_applied = target; s_raw = false; }
#else
    if (target != s_applied) { display_port_set_brightness((uint8_t)target); s_applied = target; }
#endif
#ifdef TANK_P4
    /* THE LIGHT OFF ON THE BIG SCREENS (0.4.5, backlight_map.h): what the floor keeps the backlight from taking off,
       the picture takes off (render_set_night_k: the night's palette and every glow, x k; a new k bakes the scene again).
       The light-off share whatever the light is now: the render takes it on night frames only, so the frame the light
       goes off in has it already (review finding 1: tank_tick flips the night after this call) */
    render_set_night_k(s_raw ? 256 : bl_k_settle(&s_ks, (int)bl_light_off_k256(s_pct, BL_FLOOR), esp_timer_get_time(), night));
       /* (the director's `bright` / `bldty`: the picture as the floors were measured against, undimmed - review note 7) */
#endif
}
