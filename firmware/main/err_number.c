/* err_number.c - THE ERROR NAMES' NUMBERS (0.4.5, app room move 2b: docs app-space-0.4.5.md).
 *
 * Every image is built without ESP-IDF's error-name table (CONFIG_ESP_ERR_TO_NAME_LOOKUP off, ~8 KB), where
 * esp_err_to_name() says only "UNKNOWN ERROR". So every call to it - ours and ESP-IDF's own - is wrapped at link
 * (main/CMakeLists.txt, -Wl,--wrap=esp_err_to_name) and answers "ESP error 0x<code>" instead: the cause stays in the
 * log (esp_err.h and the components' headers name each code). With the table on, the name as ever. */
#include <stdio.h>
#include "esp_err.h"
#include "sdkconfig.h"

const char *__real_esp_err_to_name(esp_err_t code);
const char *__wrap_esp_err_to_name(esp_err_t code) {
#ifdef CONFIG_ESP_ERR_TO_NAME_LOOKUP
    return __real_esp_err_to_name(code);
#else
    static char buf[4][24];                      /* (a few in one log line, or two tasks at once: four turns) */
    static unsigned turn;
    char *b = buf[turn++ & 3];
    snprintf(b, sizeof buf[0], "ESP error 0x%x", (unsigned)code);
    return b;
#endif
}
