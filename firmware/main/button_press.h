/* GPIO press tracking shared by BOOT and the square's user key. A key held
 * at boot/wake must first be released. Actions happen on release; callers
 * keep their existing short/double/long-press policy. */
#ifndef BUTTON_PRESS_H
#define BUTTON_PRESS_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool armed, used;
    int64_t down_since;
} button_press_t;

/* -1: no released press. A blocked interval consumes the entire press, even
 * if the dialog that blocked it closes before the key is released. */
static inline int64_t button_press_poll(button_press_t *p, bool down, bool allowed, int64_t now) {
    if (down) {
        if (p->armed && !p->down_since) p->down_since = now;
        if (!allowed) p->used = true;
        return -1;
    }
    int64_t held = p->armed && p->down_since && !p->used && allowed ? now - p->down_since : -1;
    *p = (button_press_t){ .armed = true };
    return held;
}
#endif
