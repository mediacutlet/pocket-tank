/* cc -std=c11 -Wall -Wextra -Werror -o /tmp/button_press_host button_press_host.c && /tmp/button_press_host */
#include <assert.h>
#include <stdio.h>
#include "../main/button_press.h"

int main(void) {
    button_press_t boot = {0}, menu = {0};
    /* A key already held when booting or waking is never a new press. */
    assert(button_press_poll(&menu, true, true, 100000) == -1);
    assert(button_press_poll(&menu, false, true, 200000) == -1);
    assert(button_press_poll(&menu, true, true, 300000) == -1);
    assert(button_press_poll(&menu, true, true, 340000) == -1);
    assert(button_press_poll(&menu, false, true, 400000) == 100000);
    assert(button_press_poll(&menu, false, true, 450000) == -1);
    /* The caller can distinguish a bounce, a short press and a hold. */
    button_press_poll(&menu, true, true, 500000);
    assert(button_press_poll(&menu, false, true, 510000) == 10000);
    button_press_poll(&menu, true, true, 600000);
    assert(button_press_poll(&menu, false, true, 6000000) == 5400000);
    /* A dialog seen during a hold consumes it, even if it then closes. */
    button_press_poll(&menu, true, true, 6100000);
    button_press_poll(&menu, true, false, 6150000);
    assert(button_press_poll(&menu, false, true, 6200000) == -1);
    button_press_poll(&menu, true, false, 6300000);
    assert(button_press_poll(&menu, false, true, 6400000) == -1);
    button_press_poll(&menu, true, true, 6500000);
    assert(button_press_poll(&menu, false, false, 6600000) == -1);
    /* BOOT's chord can mark the press used: release must not also sleep. */
    button_press_poll(&boot, false, true, 100000);
    button_press_poll(&boot, true, true, 200000);
    assert(boot.down_since == 200000 && boot.armed);
    button_press_poll(&boot, true, true, 5200000);
    boot.used = true;
    assert(button_press_poll(&boot, false, true, 5300000) == -1);
    /* The two keys have independent state; BOOT's double-click timing
     * still recovers each press's start from release minus duration. */
    button_press_poll(&boot, true, true, 5400000);
    button_press_poll(&menu, true, true, 5410000);
    assert(button_press_poll(&boot, false, true, 5500000) == 100000);
    assert(menu.down_since == 5410000);
    assert(button_press_poll(&menu, false, true, 5510000) == 100000);
    button_press_poll(&boot, true, true, 5800000);
    int64_t held = button_press_poll(&boot, false, true, 5900000);
    assert(5900000 - held - 5500000 == 300000);
    menu = (button_press_t){0};
    button_press_poll(&menu, true, true, 6000000);
    assert(button_press_poll(&menu, false, true, 6100000) == -1);
    puts("button press: boot/wake, bounce, hold, modal cancellation and independent keys passed");
    return 0;
}
