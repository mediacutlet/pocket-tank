/* backlight_map.h - THE BIG SCREENS' BACKLIGHT FLOOR (0.4.4, 11-28): level -> LED PWM duty.
 *
 * Why: the keeper's level (brightness.c: slider 5..100 -> 12..255, x0.6 with the tank's light off) was squared
 * straight into the 10-bit duty, so the slider's low end and the light-off dimming reached duties the LED drivers
 * do not light at all: slider 20 = duty 40/1023 (the 8 inch is black, #help 11-27), slider 25 with the light off
 * = 22, slider 5 with the light off = 0 - dark on every big screen, the Tab5 too. A keeper there cannot see the
 * slider to get back. Now any level above 0 lands at or above the board's floor, the slider's whole range spread
 * between the floor and full; only 0 (a real sleep: display_port_sleep) turns the LED off. The floor lives here,
 * in the duty, so every saved level (0.4.3's included) is visible from the first frame after the update: nothing
 * to rewrite in NVS.
 *
 * The floors are one constant a board (THE FLOORS below: 0.4.4's guesses and 0.4.5's measured values side by side).
 * The 7 inch's panel controller (0x45, register 0x96, 0..255) gets its own floor the same way.
 * Pure arithmetic, no ESP-IDF: firmware/host_test/backlight_host.c checks it on the Mac. */
#ifndef BACKLIGHT_MAP_H
#define BACKLIGHT_MAP_H
#include <stdint.h>
#include <stdbool.h>

#define BL_DUTY_MAX      1023u      /* LEDC 10 bit */

/* THE FLOORS (0.4.5, 12-01): a measured value replaces a guess. Two sets, side by side; BL_FLOORS_044=1 builds 0.4.4's.
 * Measured with the director's `bldty N` (raw duty, no floor), light on and off. Strato chooses the set. */
#define BL_FLOOR_P4_101_044    64u  /* 0.4.4: a first guess, unmeasured */
#define BL_FLOOR_P4_BETA_044   96u  /* 0.4.4: kept at 96 after the 8 inch was measured (traced in docs/release-0.4.5.md) */
#define BL_FLOOR_TAB5_044      64u  /* 0.4.4: a first guess, unmeasured */
#define BL_FLOOR_LCD7_MCU_044  48u  /* 0.4.4: the 7 inch's 0x96 (0..255), assumed alongside the 96 */
#define BL_FLOOR_P4_101_MEAS   32u  /* the 10.1 (Strato's): black at 19, barely visible at 25 -> 32, a little over the edge */
#define BL_FLOOR_P4_BETA_MEAS  40u  /* the 8 inch (Bananna 11-29 / 12-01): blank at 25, visible from 30, her 2nd night pick 40; her 0.4.3 "black at slider 20%" (~40 by the old formula) is why not 30. The 7 inch takes it (Strato: "the same numbers for the 7-inch") */
#define BL_FLOOR_TAB5_MEAS     64u  /* the Tab5: unchanged, no measurement yet */
#define BL_FLOOR_LCD7_MCU_MEAS 20u  /* the 7 inch's 0x96: 48 scaled as its PWM floor moved (96 -> 40); no unit here, unmeasured */

#if defined(BL_FLOORS_044) && BL_FLOORS_044
#define BL_FLOOR_P4_101   BL_FLOOR_P4_101_044
#define BL_FLOOR_P4_BETA  BL_FLOOR_P4_BETA_044
#define BL_FLOOR_TAB5     BL_FLOOR_TAB5_044
#define BL_FLOOR_LCD7_MCU BL_FLOOR_LCD7_MCU_044
#else
#define BL_FLOOR_P4_101   BL_FLOOR_P4_101_MEAS
#define BL_FLOOR_P4_BETA  BL_FLOOR_P4_BETA_MEAS
#define BL_FLOOR_TAB5     BL_FLOOR_TAB5_MEAS
#define BL_FLOOR_LCD7_MCU BL_FLOOR_LCD7_MCU_MEAS
#endif

/* the PWM frequency (0.4.4, 11-28 on Strato's Tab5): the Tab5's GPIO 22 drives its ME2212 boost converter's ENABLE,
 * not a dimming input - at 5 kHz (and 1 or 20 kHz) the converter cannot follow and duties 20..1023 all look alike; at
 * 200 Hz full vs the floor read as ~80% vs ~40%, no flicker, and 100 Hz dims no further. Untested: a slow backlight
 * rate can band on a phone camera at low brightness - revisit only if a keeper reports it. Every other board stays
 * at 5 kHz. */
#define BL_FREQ_TAB5    200u
#define BL_FREQ_P4     5000u

#if defined(TANK_TAB5_HW)
#define BL_FREQ  BL_FREQ_TAB5
#else
#define BL_FREQ  BL_FREQ_P4
#endif

#if defined(TANK_TAB5_HW)
#define BL_FLOOR BL_FLOOR_TAB5
#elif defined(TANK_P4_LCD7) || defined(TANK_P4_LCD8)
#define BL_FLOOR BL_FLOOR_P4_BETA
#else
#define BL_FLOOR BL_FLOOR_P4_101
#endif

/* level 0 = off; 1..255 -> floor .. max, squared above the floor (a backlight is linear in light) */
static inline uint32_t bl_duty(uint8_t level, uint32_t floor, uint32_t max) {
    if (!level) return 0;
    return floor + (uint32_t)level * level * (max - floor) / (255u * 255u);
}
/* THE LIGHT OFF ON THE BIG SCREENS (0.4.5, 12-01, Bananna's 8 inch): light off is level x0.6 on every board
 * (brightness.c). With no floor that was a duty share of 0.36 here (0.6 squared), as dark as the pocket boards look;
 * the floor sits under every level, so at a low slider the backlight barely moves (slider 5: 98 -> 96 at floor 96)
 * and the glows (drawn undimmed on purpose: only the backlight dimmed them) stayed as bright as with the light on.
 * The backlight keeps its floor; what it cannot take off, the PICTURE takes off: the frame at light off is drawn
 * x k (the night's palette dim, and every glow's own light; render_set_night_k), so
 *     duty(off) * k <= BL_NIGHT_SHARE * duty(on)     at every slider setting, on every big screen.
 * k in 256ths, rounded down (never brighter than the share); 256 = nothing to take off. k >= the share itself, as
 * duty(off) <= duty(on): at worst the picture is drawn at 0.36, never darker. */
#define BL_NIGHT_SHARE_NUM 36u      /* the share light off keeps of light on: 0.36 = 0.6 squared, 0.4.3's on these screens */
#define BL_NIGHT_SHARE_DEN 100u
static inline uint32_t bl_night_k256(uint32_t duty_on, uint32_t duty_off) {
    if (!duty_off || !duty_on) return 256u;
    uint32_t k = BL_NIGHT_SHARE_NUM * 256u * duty_on / (BL_NIGHT_SHARE_DEN * duty_off);
    return k > 256u ? 256u : k;
}
/* THE POLICY, one place (0.4.5 review finding 1, 12-02): brightness_apply's level and the picture's light-off share,
 * from the slider and the light. k is the LIGHT-OFF share whatever the light is now: the render takes it only on a
 * night frame (render.c: k256 = t->night ? k : 256). So the frame where tank_tick turns the light off (it runs after
 * brightness_apply in main.c's loop) already has its k: ONE scene bake at a light-off, never an undimmed night frame
 * and a second bake on the next (88a02e47 handed 256 to every frame before the flip). The host test and the sim's
 * --selftest-nightk call this, not a copy of it. */
static inline int bl_level(int pct, int night) {            /* the panel level 0..255: x0.6 with the light off */
    const int lit = pct * 255 / 100;
    return night ? lit * 6 / 10 : lit;
}
static inline uint32_t bl_light_off_k256(int pct, uint32_t floor) {
    return bl_night_k256(bl_duty((uint8_t)bl_level(pct, 0), floor, BL_DUTY_MAX), bl_duty((uint8_t)bl_level(pct, 1), floor, BL_DUTY_MAX));
}
/* THE SLIDER AT NIGHT (0.4.5 review note 8, 12-02): a new k rebakes the whole scene (its palettes, every piece, the lights'
 * tables, LOW's and MEDIUM's grass loop) - in the sim 5 ms a step against 0.2 for a steady frame, many times that on the P4.
 * A drag with the light off steps the slider every few frames, so the picture's k waits for the level to hold still
 * BL_K_SETTLE_US; the backlight follows the finger at once (brightness_apply). The first k, and a k that has not moved,
 * go through at once - the light going off does not move k (it is the light-off share whatever the light), so the
 * light-off frame keeps its one bake. Only the night holds k (hold): a day frame draws at the full share, so by day k
 * follows the level at once and costs nothing - a slider moved by day then the light off within the wait goes off at the
 * new k, one bake (the second review's note, 12-02). */
#define BL_K_SETTLE_US 250000
typedef struct { int k_now, k_want; int64_t since; } bl_k_settle_t;   /* (zeroed: nothing handed yet) */
static inline int bl_k_settle(bl_k_settle_t *s, int k, int64_t now_us, bool hold) {
    if (!s->k_now || !hold) { s->k_now = s->k_want = k; return k; }
    if (k != s->k_want) { s->k_want = k; s->since = now_us; }
    if (s->k_want != s->k_now && now_us - s->since >= BL_K_SETTLE_US) s->k_now = s->k_want;
    return s->k_now;
}
/* the 7 inch's panel controller: linear 0..255 above its floor */
static inline uint8_t bl_mcu(uint8_t level, uint32_t floor) {
    if (!level) return 0;
    return (uint8_t)(floor + (uint32_t)level * (255u - floor) / 255u);
}

void display_port_backlight_raw(int duty);   /* director `bldty N`: N/1023 straight to the LED, no floor (until the next level change) */
#endif
