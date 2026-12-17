/* net_port_esp.c - the update flow's net port on the tank (common/update.h,
 * docs/OTA.md): the credential store, the Wi-Fi station, the manifest fetch
 * and the signed download into the other app slot.
 *
 * Runs only in update mode, at boot, before the tank exists (update_mode.c),
 * so the driver has the whole internal heap. Every call from the flow
 * returns at once: a worker task does the blocking work and the flow polls
 * the state each frame. net_port_off tears the whole stack down on the way
 * out - the radio is off whenever the tank is running.
 *
 *   the store     NVS namespace "wifi": nets (0.4.2: the saved networks, up
 *                 to three, ONE blob - common/wifi_nets.h has the bytes, the
 *                 order and each one's learned channel), miss (the quick
 *                 look's count), url (the director's manifest override - the
 *                 test channel), code, crew. ssid / pass / chan are 0.4.1's
 *                 one network: whenever found they are added to nets and
 *                 then erased (nets_load). Its own namespace: the tank's
 *                 reset wipes "tank", never this.
 *   the manifest  OTA_MANIFEST_BASE + the board (a GitHub Release's "latest" asset), one
 *                 per board: latest-<board>.json. Small JSON: release,
 *                 board, build, min_from, app{url,size,sha256}, note,
 *                 needs_cable, model{version,size,url}. A manifest naming
 *                 another board is refused (common/update.c)
 *   the board     every image carries a board marker right after its app
 *                 descriptor (pt_board_marker below, PT_BOARD_MARKER_OFFSET):
 *                 the download reads it back from the slot at the first
 *                 sector and stops on another board's - all three boards
 *                 share the signing key, so the signature alone would let a
 *                 bowl install the 1.8's image (2026-10-02)
 *   the download  esp_https_ota into the other slot; the image must carry
 *                 the project's signature (SECURE_SIGNED_ON_UPDATE, verified
 *                 against the running image's own key) or it is refused
 *   transport     HTTPS with the IDF certificate bundle; redirects followed
 *                 (GitHub's release assets redirect to a second host) */
#include "update.h"
#include "wifi_nets.h"
#include "net_old_keys.h"
#include "version.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "nvs.h"
#include "net_time.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "cJSON.h"
#include "esp_mac.h"
#include "esp_attr.h"
#include "esp_random.h"
#include "mbedtls/sha256.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdlib.h>
/* THE BIG SCREENS (0.4.4, docs/home-wifi-0.4.4.md): this same port over the C6 (esp_wifi_remote through esp_hosted,
 * CONFIG_POCKET_TANK_RADIO_HOSTED). The store, the scan, the connect and the time are the pocket boards' code as it
 * stands; what differs is in NET_HOSTED blocks: the radio is radio_hosted.c's (never deinit, kept for the boot), the
 * station never runs while the tank link is up (common/home_net.h). The pocket boards compile none of the NET_HOSTED code.
 * (0.4.5, docs/home-wifi-0.4.4.md section 12) THE UPDATE OVER WI-FI on the big screens: the check and the download are the
 * pocket boards' own (NET_TLS), with two big-screen rules in do_install - the C6's stage in ota_1 is never written over
 * while the radio chip may still need it (home_net_stage), and only a radio image is taken (the marker's "hosted" tag).
 * The Hatchery Crew's board code and check stay off there, as in 0.4.4 (NET_CREW: nothing new on the UPDATES page). */
#ifdef CONFIG_POCKET_TANK_RADIO_HOSTED
#define NET_HOSTED 1
#define NET_TLS    1
#define NET_CREW   0
#include "radio_hosted.h"
#include "home_net.h"
#else
#define NET_HOSTED 0
#define NET_TLS    1
#define NET_CREW   1
#endif

static const char *TAG = "net";
#define WIFI_NVS_NS   "wifi"
/* the release channel: latest-<board>.json, the board this tank IS (0.3.9.3,
 * update_target_board: another board's version installed here fetches this
 * board's own) */
#define OTA_MANIFEST_BASE "https://github.com/mediacutlet/pocket-tank/releases/latest/download/latest-"
/* the Hatchery Crew check (docs/hatchery-crew.md, 0.4.1): asked before the
 * manifest; a crew board is pointed at the early builds' manifest. Any
 * answer but a clear one leaves the release channel alone. */
#define CREW_CHECK_URL    "https://pocketank.com/crew/check.php"
#define CREW_TIMEOUT_MS   6000
/* the board marker: in .rodata_custom_desc, which the linker places right
 * after esp_app_desc_t - a fixed offset in the image (PT_BOARD_MARKER_OFFSET;
 * tools/make_ota_manifest.py and make_installer.py read it back from the .bin) */
typedef struct { char magic[8]; char board[24]; } pt_board_marker_t;
#if NET_HOSTED
/* (0.4.5) a big screen's RADIO image says so after its board's name and the name's 0 (every reader - the tools, the
   install pages, an older tank - stops at that 0): a radio tank takes only a radio image over Wi-Fi. A build without the
   radio installed there would leave it with no Wi-Fi and no link, and no way back but the cable (HN_RADIO_TAG) */
const __attribute__((section(".rodata_custom_desc"), used)) pt_board_marker_t pt_board_marker = { PT_BOARD_MAGIC, PT_BOARD "\0" HN_RADIO_TAG };
#else
const __attribute__((section(".rodata_custom_desc"), used)) pt_board_marker_t pt_board_marker = { PT_BOARD_MAGIC, PT_BOARD };
#endif

/* ---- the store ---- */
static bool nvs_get_str_ns(const char *key, char *out, size_t cap) {
    nvs_handle_t h; if (nvs_open(WIFI_NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t n = cap; esp_err_t e = nvs_get_str(h, key, out, &n); nvs_close(h);
    if (e != ESP_OK) { out[0] = 0; return false; }
    return true;
}
/* THE SAVED NETWORKS (0.4.2, common/wifi_nets.h): up to three, one NVS blob "nets", read ONCE a boot (the UPDATES
 * page asks every frame) and written whole at every change - NVS replaces a blob in one step, so a power cut leaves
 * the old list or the new one. Names go to the log; a password never does.
 *
 * TWO TASKS READ IT (the glass's, and the radio's worker, which also moves a network to the front when it joins):
 * the list is NEVER CHANGED IN PLACE. There are two of them (2 x 299 bytes); a change is made on the one nobody is
 * reading, and one byte (s_cur) then makes it the list - a reader has the old one whole or the new one whole, and
 * pays nothing for it. Writers take turns (s_mx) through the change and its write to the flash. (A reader's pointer
 * is good until the change after next: nobody keeps one past the frame or the call it asked in.)
 *
 * 0.4.1'S KEYS (ssid / pass / chan), the rule in wifi_nets.h: found at a read, they are added to the list, the list
 * is written, and then they are erased - in that order, so a cut loses nothing and repeats harmlessly. A tank
 * rolled back to 0.4.1 BY HAND has no network; one saved there joins the list on the way back up. Every later write
 * erases them again (nets_flash) and FORGET ALL erases them before the list, so nothing forgotten comes back.
 * ONE EXCEPTION (0.4.2 audit r2, PW2-1; net_old_keys.h decides it): while this image still waits for its
 * confirmation after an update (any reset rolls back to 0.4.1, which reads only the old keys), the tank's OWN
 * writes - the move itself, a join's move to the front - leave the old keys be. They go at the next write once the
 * image is confirmed, at the latest the next boot's read (it finds them, adds them again, writes). A keeper's
 * SAVE or FORGET erases them even then. */
static wifi_nets_t s_nb[2]; static volatile uint8_t s_cur; static bool s_nets_ok;
static StaticSemaphore_t s_mx_buf; static SemaphoreHandle_t s_mx;
static void nets_lock(void) { if (!s_mx) s_mx = xSemaphoreCreateMutexStatic(&s_mx_buf); xSemaphoreTake(s_mx, portMAX_DELAY); }
static void nets_unlock(void) { xSemaphoreGive(s_mx); }
static bool image_pending(void) {                           /* asked of the partition itself: main.c's s_ota_pending is not set yet at the boot's first read */
    esp_ota_img_states_t st; const esp_partition_t *run = esp_ota_get_running_partition();
    return run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
}
static bool nets_flash(const wifi_nets_t *w, bool keys_out) {   /* (the lock held) the list, then 0.4.1's keys out (keys_out: net_old_keys.h) */
    nvs_handle_t h; if (nvs_open(WIFI_NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = nvs_set_blob(h, "nets", w, sizeof *w) == ESP_OK && nvs_commit(h) == ESP_OK;
    if (ok && keys_out) { nvs_erase_key(h, "ssid"); nvs_erase_key(h, "pass"); nvs_erase_key(h, "chan"); nvs_commit(h); }
    nvs_close(h);
    return ok;
}
static void nets_load(void) {                               /* (the lock held) from the flash, into the list nobody reads, then that is the list */
    if (s_nets_ok) return;
    wifi_nets_t *w = &s_nb[s_cur ^ 1];
    nvs_handle_t h; esp_err_t e = nvs_open(WIFI_NVS_NS, NVS_READONLY, &h);
    if (e != ESP_OK) {                                       /* no namespace yet = none saved; anything else: empty for now, asked again */
        wifi_nets_clear(w); s_cur ^= 1; s_nets_ok = e == ESP_ERR_NVS_NOT_FOUND; return;
    }
    size_t n = sizeof *w;
    if (nvs_get_blob(h, "nets", w, &n) != ESP_OK || !wifi_nets_from_bytes(w, w, n)) wifi_nets_clear(w);
    char ssid[NET_SSID_MAX + 1] = "", pass[NET_PASS_MAX + 1] = ""; uint8_t chan = 0; size_t sn = sizeof ssid, pn = sizeof pass;
    bool old = nvs_get_str(h, "ssid", ssid, &sn) == ESP_OK && ssid[0];
    if (old) { if (nvs_get_str(h, "pass", pass, &pn) != ESP_OK) pass[0] = 0; nvs_get_u8(h, "chan", &chan); }
    nvs_close(h);
    if (old) old = wifi_nets_take_old(w, ssid, pass, chan);
    memset(pass, 0, sizeof pass);
    s_cur ^= 1; s_nets_ok = true;
    if (old) {
        const bool out = net_old_keys_erase_now(NET_KEYS_MOVED, image_pending());
        bool kept = nets_flash(w, out);
        ESP_LOGI(TAG, "0.4.1's saved network %s is in the list of %d now (%s)", ssid, w->n, !kept ? "NOT written - the old keys stay, read again at the next boot"
                 : out ? "written, the old keys erased" : "written; the old keys stay until this update is confirmed");
    }
}
static const wifi_nets_t *nets_cache(void) {
    if (!s_nets_ok) { nets_lock(); nets_load(); nets_unlock(); }
    return &s_nb[s_cur];
}
const wifi_nets_t *net_port_nets(void) { return nets_cache(); }
/* ONE CHANGE to the list, on the copy nobody reads; if it changed anything the copy becomes the list and goes to the
   flash. true = changed and written (a write that failed: the list is read back from the flash at the next ask).
   chan: ED_ADD -1 = the radio is not on it now (else it is, on that channel, 0 = not known) */
enum { ED_ADD, ED_JOINED, ED_FORGET };
static bool nets_edit(int op, const char *ssid, const char *pass, int chan, char *gone) {
    nets_lock(); nets_load();
    wifi_nets_t *w = &s_nb[s_cur ^ 1]; *w = s_nb[s_cur];
    bool ch = op == ED_ADD ? wifi_nets_add(w, ssid, pass, gone) : op == ED_JOINED ? wifi_nets_joined(w, ssid, chan) : wifi_nets_forget_one(w, ssid);
    if (ch && op == ED_ADD && chan >= 0) wifi_nets_joined(w, ssid, chan);
    bool ok = false;
    const net_keys_why_t why = op == ED_ADD ? NET_KEYS_SAVED : op == ED_JOINED ? NET_KEYS_JOINED : NET_KEYS_FORGOT;
    if (ch) { s_cur ^= 1; ok = nets_flash(w, net_old_keys_erase_now(why, image_pending())); if (!ok) s_nets_ok = false; }
    nets_unlock();
    return ch && ok;
}
static void miss_put(int v);
static bool on_network(const char *ssid, int *chan);        /* the radio is on it now (the wizard and the installer save after they connect) */
bool net_port_creds_set(const char *ssid, const char *pass) {
    char gone[NET_SSID_MAX + 1] = ""; int chan = -1;
    const bool had = wifi_nets_find(nets_cache(), ssid) >= 0;
    if (!on_network(ssid, &chan)) chan = -1;
    bool ok = nets_edit(ED_ADD, ssid, pass, chan, gone);
    miss_put(0);                                            /* the boot's time check looks in full again (0.4.1, the quick look) */
    ESP_LOGI(TAG, "network %s: %s (%s), %d of %d%s%s%s", !ok ? "NOT saved" : had ? "saved again" : "saved", ssid, pass && pass[0] ? "with a password" : "open",
             nets_cache()->n, WIFI_NETS_MAX, ok && gone[0] ? " - it REPLACED " : "", ok ? gone : "", ok && gone[0] ? ", the one used longest ago" : "");
    return ok;
}
bool net_port_creds_forget_one(const char *ssid) {
    if (wifi_nets_find(nets_cache(), ssid) < 0) return false;
    bool ok = nets_edit(ED_FORGET, ssid, NULL, 0, NULL);
    miss_put(0);
    ESP_LOGI(TAG, "network %s: %s, %d of %d left", ok ? "forgotten" : "NOT forgotten", ssid, nets_cache()->n, WIFI_NETS_MAX);
    return ok;
}
static bool gone_ok(esp_err_t e) { return e == ESP_OK || e == ESP_ERR_NVS_NOT_FOUND; }
bool net_port_creds_forget(void) {                          /* EVERY saved network. false = the store would not open or take it
                                                               (ERASE EVERYTHING's ticked box is then owed, and tried again) */
    nets_lock();
    nvs_handle_t h; bool ok = true;
    esp_err_t o = nvs_open(WIFI_NVS_NS, NVS_READWRITE, &h);
    if (o == ESP_OK) {
        ok = gone_ok(nvs_erase_key(h, "ssid")) & gone_ok(nvs_erase_key(h, "pass"));
        nvs_erase_key(h, "chan"); ok = nvs_commit(h) == ESP_OK && ok;   /* 0.4.1's first (see above) */
        ok = gone_ok(nvs_erase_key(h, "nets")) && ok;
        nvs_erase_key(h, "miss"); ok = nvs_commit(h) == ESP_OK && ok; nvs_close(h);
    } else if (o != ESP_ERR_NVS_NOT_FOUND) ok = false;      /* (no namespace: never a network) */
    s_nets_ok = false; nets_load();                         /* (what the flash holds now: nothing, unless it would not open) */
    nets_unlock();
    ok = ok && nets_cache()->n == 0;
    if (ok) ESP_LOGI(TAG, "every saved network forgotten"); else ESP_LOGW(TAG, "the networks could not all be forgotten (the store refused; %d left)", nets_cache()->n);
    return ok;
}
const char *net_port_manifest_url(void) {                   /* the director's override, else the release channel */
    static char url[NET_URL_MAX + 1];
    if (nvs_get_str_ns("url", url, sizeof url) && url[0]) return url;
#ifdef OTA_MANIFEST_URL
    return OTA_MANIFEST_URL;
#else
    snprintf(url, sizeof url, OTA_MANIFEST_BASE "%s.json", update_target_board());
    return url;
#endif
}
bool net_port_set_manifest_url(const char *url) {           /* NULL / "" = back to the default */
    nvs_handle_t h; if (nvs_open(WIFI_NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = url && url[0] ? nvs_set_str(h, "url", url) == ESP_OK : (nvs_erase_key(h, "url"), true);
    ok = nvs_commit(h) == ESP_OK && ok; nvs_close(h);
    return ok;
}

/* ---- the Hatchery Crew: the board code and the last answer (update.h) ----
 * Made once, kept in the Wi-Fi namespace (never the save: a RESET keeps it).
 * The RNG is not guaranteed random before the radio has run, and the code is
 * made long before that (the UPDATES page shows it), so the MAC goes into the
 * hash too: every board's code is its own, and the hash keeps the MAC from
 * being read back out of it.
 * Read or made ONCE a boot (the UPDATES page asks every frame): a code the
 * flash would not keep is tried once, never shown - given to Turbo it would be
 * gone at the next boot - and the next boot tries again (0.4.1 audit F2: a
 * refused write was a new code, a SHA-256 and an NVS write every frame). */
#if NET_CREW
static char s_code[NET_CODE_LEN + 1];
static int8_t s_code_st;                                    /* 0 not yet, 1 read or kept, -1 made and NOT kept */
bool net_port_board_code(char out[NET_CODE_LEN + 1]) {
    if (s_code_st) { if (s_code_st < 0) return false; memcpy(out, s_code, sizeof s_code); return true; }
    if (nvs_get_str_ns("code", out, NET_CODE_LEN + 1) && strlen(out) == NET_CODE_LEN) { memcpy(s_code, out, sizeof s_code); s_code_st = 1; return true; }
    uint8_t seed[6 + 32 + 8] = { 0 }, h[32];
    esp_read_mac(seed, ESP_MAC_WIFI_STA);
    esp_fill_random(seed + 6, 32);
    int64_t t = esp_timer_get_time(); memcpy(seed + 38, &t, sizeof t);
    mbedtls_sha256(seed, sizeof seed, h, 0);
    static const char A[] = NET_CODE_ALPHABET;
    for (int i = 0, k = 0; i < NET_CODE_LEN; i++) out[i] = i == 4 ? '-' : A[h[k++] % (sizeof A - 1)];
    out[NET_CODE_LEN] = 0;
    nvs_handle_t nh; if (nvs_open(WIFI_NVS_NS, NVS_READWRITE, &nh) != ESP_OK) { s_code_st = -1; return false; }
    bool ok = nvs_set_str(nh, "code", out) == ESP_OK && nvs_commit(nh) == ESP_OK; nvs_close(nh);
    ESP_LOGI(TAG, "board code made (%s)", ok ? "kept" : "NOT kept - not shown, tried again at the next boot");
    if (ok) memcpy(s_code, out, sizeof s_code);
    s_code_st = ok ? 1 : -1;
    return ok;
}
int net_port_crew(void) {
    nvs_handle_t h; uint8_t v = 0;
    if (nvs_open(WIFI_NVS_NS, NVS_READONLY, &h) != ESP_OK) return 0;
    if (nvs_get_u8(h, "crew", &v) != ESP_OK) v = 0;
    nvs_close(h); return v == 1;
}
static void crew_set(int on) {
    nvs_handle_t h; if (nvs_open(WIFI_NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "crew", on ? 1 : 0); nvs_commit(h); nvs_close(h);
}
#else   /* (a big screen: no board code and no crew, as in 0.4.3 and 0.4.4 - the code is only for the crew check, docs/home-wifi-0.4.4.md 12) */
bool net_port_board_code(char out[NET_CODE_LEN + 1]) { out[0] = 0; return false; }
int net_port_crew(void) { return 0; }
#endif

/* ---- the radio ---- */
enum { OP_NONE, OP_SCAN, OP_CONNECT, OP_CHECK, OP_INSTALL };
static volatile int  s_op, s_state, s_err, s_percent;
static volatile bool s_abort;
static volatile bool s_finishing;          /* (0.4.5 audit) the install's bytes are all in, the image being checked and armed: a CANCEL is too late */
static portMUX_TYPE  s_fin_mux = portMUX_INITIALIZER_UNLOCKED;   /* (s_abort and s_finishing decided together: net_port_cancel_settled) */
static TaskHandle_t  s_task;
static EventGroupHandle_t s_ev;
#define EV_GOT_IP       (1 << 0)
#define EV_DISCONNECTED (1 << 1)
#if !NET_HOSTED
static esp_netif_t  *s_netif;                              /* (hosted: radio_hosted.c keeps it) */
#endif
static bool          s_up, s_connected;
#if NET_HOSTED
static home_net_sta_t s_hn;                                 /* (common/home_net.h) the station's off, fail closed */
static int           s_refuse = NET_ERR_RADIO;              /* why radio_up said no (the page's message) */
#endif
static int           s_disc_reason;
static char          s_ssid[NET_SSID_MAX + 1], s_pass[NET_PASS_MAX + 1];
static net_ap_t      s_aps[NET_SCAN_MAX]; static int s_n_aps;
static wifi_names_t  s_saw;                                 /* the saved networks the last scan heard, of ALL it heard - BY NAME (wifi_nets.h: the list reorders) */
static uint8_t       s_saw_chan[WIFI_NETS_MAX];             /* ... and the channel each answered on (the first of its records), beside its name */
static bool on_network(const char *ssid, int *chan) {
    if (!s_up || !s_connected || strncmp(s_ssid, ssid, NET_SSID_MAX)) return false;
    wifi_ap_record_t ap; *chan = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.primary : 0;
    return true;
}
static update_manifest_t s_m;
#if NET_TLS
static char s_app_url[NET_URL_MAX + 1];
static esp_https_ota_handle_t s_ota;
#endif

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *d = data;
        s_disc_reason = d->reason; s_connected = false;
        xEventGroupSetBits(s_ev, EV_DISCONNECTED);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_connected = true;
        xEventGroupSetBits(s_ev, EV_GOT_IP);
    }
}
static bool radio_up(void) {
    if (s_up) return true;
#if NET_HOSTED
    /* the C6's Wi-Fi, through radio_hosted.c: started once a boot, never deinit (common/home_net.h has the rules). Not while
       the radio update has business with the C6; the radio claimed (never while the link has it); the C6 asked its
       hosted version BEFORE any Wi-Fi request (a new board's factory firmware is not asked for a station). s_refuse:
       the page's reason. The C6 keeps no password in its flash: radio_hosted.c inits its Wi-Fi with nvs_enable 0
       (hosted 3.1's esp_wifi_set_storage does not reach the C6), and the off clears its station config. */
    home_net_c6_t c6;
    s_refuse = NET_ERR_RADIO;
    radio_lock_init();                                       /* (update mode and the boot's time check run before radio_hosted_boot) */
    if (radio_hosted_c6_flash(&c6) != HN_C6_MAY) { s_refuse = NET_ERR_RADIO_UPDATE; return false; }
    if (!radio_hosted_claim(HN_STATION)) { ESP_LOGW(TAG, "radio: %s has it - no station now", radio_hosted_owner() == HN_HANDOVER ? "the radio chip's update" : "the tank link"); return false; }
    ESP_LOGI(TAG, "radio up: internal heap %u KB, psram %u KB free before", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
    if (!radio_hosted_up()) { radio_hosted_release(HN_STATION); return false; }
    const int v = home_net_c6_hosted(&c6, radio_hosted_ver_said(), radio_hosted_ver().major);
    if (v != HN_C6_MAY) {
        ESP_LOGW(TAG, "radio: the C6 runs hosted %lu.x, not our relay's - no station (%s)", (unsigned long)radio_hosted_ver().major,
                 v == HN_C6_NEVER ? "its update will not come" : "its update is still to come");
        s_refuse = v == HN_C6_NEVER ? NET_ERR_RADIO : NET_ERR_RADIO_UPDATE; radio_hosted_release(HN_STATION); return false;
    }
    if (!radio_hosted_sta()) { radio_hosted_release(HN_STATION); return false; }
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL);
    s_up = s_hn.up = true;
    ESP_LOGI(TAG, "radio up: internal heap %u KB free after", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
    return true;
#else
    ESP_LOGI(TAG, "radio up: internal heap %u KB, psram %u KB free before", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
    if (esp_netif_init() != ESP_OK) return false;
    if (esp_event_loop_create_default() != ESP_OK) return false;
    s_netif = esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg) != ESP_OK) return false;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_ps(WIFI_PS_NONE);
    if (esp_wifi_start() != ESP_OK) return false;
    s_up = true;
    ESP_LOGI(TAG, "radio up: internal heap %u KB free after", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
    return true;
#endif
}

/* one scan, blocking (about two seconds): the list for the page (the strongest NET_SCAN_MAX names), and which of
   the SAVED networks answered - asked of EVERY record the driver kept, one at a time (esp_wifi_scan_get_ap_record:
   no table of them is held; until this review the strongest 40 were copied out and the rest dropped, so a weak
   saved network in a crowded building was "not in range"). A hidden network is never in a scan: it is joined only
   while it is the one used last. false = the radio would not scan */
static bool scan_once(void) {
    wifi_scan_config_t sc = { .show_hidden = false, .scan_type = WIFI_SCAN_TYPE_ACTIVE };
#if NET_HOSTED
    sc.scan_time.active.min = 0; sc.scan_time.active.max = 120;   /* (a bounded sweep, ~1.6 s: the boot's time check is capped) */
#endif
    wifi_names_clear(&s_saw); memset(s_saw_chan, 0, sizeof s_saw_chan);
    if (esp_wifi_scan_start(&sc, true) != ESP_OK) return false;
    const wifi_nets_t *w = nets_cache();
    wifi_ap_record_t rec; int heard = 0;
    s_n_aps = 0;
    while (esp_wifi_scan_get_ap_record(&rec) == ESP_OK) {    /* (each call hands one record over and frees it) */
        char name[NET_SSID_MAX + 1]; snprintf(name, sizeof name, "%.*s", NET_SSID_MAX, (const char *)rec.ssid);   /* (a 32-byte name has no 0 of its own) */
        heard++;
        if (!name[0]) continue;                              /* no hidden ones */
        { const int k = wifi_nets_heard(w, &s_saw, name); if (k >= 0) s_saw_chan[k] = rec.primary; }
        int at = -1;                                         /* the page's list: names unique, strongest first whatever order the records come in */
        for (int k = 0; k < s_n_aps; k++) if (!strcmp(s_aps[k].ssid, name)) { at = k; break; }
        if (at >= 0) { if (rec.rssi <= s_aps[at].rssi) continue; }
        else if (s_n_aps < NET_SCAN_MAX) at = s_n_aps++;
        else if (rec.rssi > s_aps[NET_SCAN_MAX - 1].rssi) at = NET_SCAN_MAX - 1;
        else continue;
        net_ap_t ap = { .rssi = rec.rssi, .secured = rec.authmode != WIFI_AUTH_OPEN }; snprintf(ap.ssid, sizeof ap.ssid, "%s", name);
        for (; at > 0 && s_aps[at - 1].rssi < ap.rssi; at--) s_aps[at] = s_aps[at - 1];
        s_aps[at] = ap;
    }
    esp_wifi_clear_ap_list();
    ESP_LOGI(TAG, "scan: %d networks (%d shown), %d of the %d saved in range", heard, s_n_aps, s_saw.n, w->n);
    return true;
}
static void do_scan(void) { if (scan_once()) s_state = NET_DONE; else { s_err = NET_ERR_RADIO; s_state = NET_FAILED; } }
int net_port_scan_saved(const wifi_names_t *tried, char *ssid, char *pass) {   /* the list as it is NOW against the names the scan heard */
    const wifi_nets_t *w = nets_cache(); const int i = wifi_nets_next(w, &s_saw, tried);
    if (i >= 0) { snprintf(ssid, NET_SSID_MAX + 1, "%s", w->net[i].ssid); snprintf(pass, NET_PASS_MAX + 1, "%s", w->net[i].pass); }
    return i;
}
static int saw_chan(const char *ssid) {                      /* the channel the scan heard it on, 0 = not heard */
    for (int k = 0; k < s_saw.n; k++) if (!strncmp(s_saw.ssid[k], ssid, NET_SSID_MAX)) return s_saw_chan[k];
    return 0;
}
/* the channel the network being joined last answered on (0 = not known): the boot's
 * first try goes straight there instead of sweeping all thirteen (0.3.9). Each saved
 * network has its own (0.4.2): net_time_sync sets this beside s_ssid */
static int s_boot_chan;
static int chan_get(void) { return s_boot_chan; }
/* THE QUICK LOOK (0.4.1): "miss" = the boot's time checks in a row that never saw the router (net_time_sync,
   main.c clock_gate.h). Any connect clears it - the boot's, the updates page's, the Wi-Fi setup's - and so does
   saving a network (net_port_creds_set) */
static int miss_get(void) {
    nvs_handle_t h; uint8_t v = 0;
    if (nvs_open(WIFI_NVS_NS, NVS_READONLY, &h) == ESP_OK) { nvs_get_u8(h, "miss", &v); nvs_close(h); }
    return v;
}
static void miss_put(int v) {
    nvs_handle_t h; if (nvs_open(WIFI_NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    if (v > 255) v = 252;                                     /* (on round: 252 looks in full, 253-255 quick - clock_gate.h CLOCK_FULL_EVERY) */
    if (v) nvs_set_u8(h, "miss", (uint8_t)v); else nvs_erase_key(h, "miss");
    nvs_commit(h); nvs_close(h);
}
int net_time_missed(void) { return miss_get(); }
static void chan_learn(void) {                               /* written only when it moved: the boot connects every morning */
    if (miss_get()) miss_put(0);                             /* (the router is there: the next time check looks in full) */
    wifi_ap_record_t ap; const int c = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.primary : 0;
    /* a SAVED one joined (0.4.2): it is the one tried first from now on, with its channel. Nothing is written when it
       was first already and its channel stands - one saved network writes as rarely as 0.4.1 did */
    if (nets_edit(ED_JOINED, s_ssid, NULL, c, NULL)) ESP_LOGI(TAG, "%s answers on channel %d: tried first from now on", s_ssid, c);
}
static int s_tries, s_last_reason; static bool s_last_timed_out;   /* the last connect, for net_time_why */
static bool s_seen;                                          /* the last connect saw the router: some try ended other than "not found" */
static void sta_config(int chan) {                           /* chan 0: sweep every channel, the strongest answer wins */
    wifi_config_t wc = { 0 };
    memcpy(wc.sta.ssid, s_ssid, sizeof wc.sta.ssid);             /* 32 bytes, NUL-padded or full (the driver takes both) */
    memcpy(wc.sta.password, s_pass, sizeof wc.sta.password);
    wc.sta.threshold.authmode = s_pass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    wc.sta.pmf_cfg.capable = true; wc.sta.pmf_cfg.required = false;
    wc.sta.channel = chan;                                       /* fast scan from there: the first answer on it is taken (a mesh's nearest node), */
    wc.sta.scan_method = chan ? WIFI_FAST_SCAN : WIFI_ALL_CHANNEL_SCAN;   /* and a router that moved is still found further on */
    wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    esp_wifi_set_config(WIFI_IF_STA, &wc);
}
/* boot: the morning time check (net_time_sync). A router not seen is tried
 * again rather than given up on (a cold radio's first sweep misses one now
 * and then - Bananna's pendant, 2026-10-23, two mornings running), the first
 * try uses the learned channel, and deadline_us bounds the whole thing. A
 * router still not seen after the tries is swept for until the deadline: an
 * empty sweep ends a try in ~2-4 s, so three were over in 12-15 s (Strato's
 * stopwatch, 2026-10-23) and the 30 s went unused. The page keeps its quick
 * NO SIGNAL. */
/* quick (0.4.1, a chip-board that owes time and did not see its router at the last boot: clock_gate.h): `quick`
 * tries while the router is still not seen, then the time check gives up; a router seen in them gets the
 * whole budget, tries and sweeps as ever. */
static void do_connect_n(int attempts, int wait_ms, int64_t deadline_us, bool boot, int quick) {
    int chan = boot ? chan_get() : 0;
    sta_config(chan);
    int err = NET_ERR_NO_SIGNAL;
    s_tries = 0; s_last_reason = 0; s_last_timed_out = false; s_seen = false;
    for (int attempt = 0; !s_abort; attempt++) {                  /* routers refuse first tries; the page's TRY AGAIN does five more */
#if NET_HOSTED
        if (!home_net_try_more(attempt, attempts, s_seen, s_last_reason == WIFI_REASON_NO_AP_FOUND, quick, boot && deadline_us)) break;   /* (home_net.h) */
#else
        if (quick && !s_seen && attempt >= quick) break;          /* the quick look: still nobody there */
        if (attempt >= attempts && !(boot && deadline_us && s_last_reason == WIFI_REASON_NO_AP_FOUND)) break;
#endif
        int wait = wait_ms;
        if (deadline_us) {
            int64_t left_ms = (deadline_us - esp_timer_get_time()) / 1000;
            if (left_ms < 2000) break;                           /* not worth a try: the glass has waited long enough */
            if (left_ms < wait) wait = (int)left_ms;
        }
        xEventGroupClearBits(s_ev, EV_GOT_IP | EV_DISCONNECTED);
        s_disc_reason = 0; s_tries = attempt + 1;
        if (esp_wifi_connect() != ESP_OK) { err = NET_ERR_RADIO; break; }
        EventBits_t b = xEventGroupWaitBits(s_ev, EV_GOT_IP | EV_DISCONNECTED, pdTRUE, pdFALSE, pdMS_TO_TICKS(wait));
        if (b & EV_GOT_IP) { ESP_LOGI(TAG, "connected to %s (attempt %d)", s_ssid, attempt + 1); s_seen = true; chan_learn(); s_state = NET_DONE; return; }
        int r = s_disc_reason;
        s_last_reason = r; s_last_timed_out = !(b & EV_DISCONNECTED);
        if (r != WIFI_REASON_NO_AP_FOUND) s_seen = true;          /* refused, silent, dropped: the router is there (a radio that would not start is not) */
        ESP_LOGW(TAG, "connect attempt %d%s: %s (reason %d)", attempt + 1, chan ? " (learned channel)" : "", b & EV_DISCONNECTED ? "disconnected" : "timed out", r);
        if (r == WIFI_REASON_NO_AP_FOUND && !boot) { err = NET_ERR_NO_SIGNAL; break; }
        if (r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_HANDSHAKE_TIMEOUT
            || r == WIFI_REASON_AUTH_EXPIRE || r == WIFI_REASON_ASSOC_EXPIRE || r == WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY
            || r == WIFI_REASON_CONNECTION_FAIL) err = NET_ERR_PASSWORD;
        else err = NET_ERR_NO_SIGNAL;
        if (chan) { esp_wifi_disconnect(); chan = 0; sta_config(0); }   /* the learned channel missed: sweep them all from here */
        int pause = 1000 + (attempt < attempts ? attempt : attempts - 1) * 500;   /* the sweeps past the tries keep the last pause */
        if (deadline_us && (deadline_us - esp_timer_get_time()) / 1000 < pause + 2000) break;
        vTaskDelay(pdMS_TO_TICKS(pause));
    }
    esp_wifi_disconnect();
    s_err = s_abort ? NET_ERR_ABORTED : err; s_state = NET_FAILED;
}
static int s_attempts = 5, s_wait_ms = 15000;
static void do_connect(void) { do_connect_n(s_attempts, s_wait_ms, 0, false, 0); }
/* provisioning at install (update_mode.c): the page waits 45 s for an answer */
void net_port_esp_connect_budget(int attempts, int wait_ms) { s_attempts = attempts; s_wait_ms = wait_ms; }

/* ---- the time (net_time.h, 2026-10-03) ----
 * Plain SNTP by hand: ESP-IDF's client waits a random 0-5 s before its first
 * question (LWIP_SNTP_STARTUP_DELAY) and sets the system clock itself - the
 * boot wants neither (the keeper is looking at a dark glass, and the first
 * sync must not move the clock before the save is loaded). One 48-byte
 * question, the server's transmit time back; three servers, 2 s each. */
#if !NET_HOSTED
static bool ntp_ask(const char *host, int64_t *unix_out) {
    struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_DGRAM }, *res = NULL;
    if (getaddrinfo(host, "123", &hints, &res) != 0 || !res) { ESP_LOGW(TAG, "time: %s did not resolve", host); return false; }
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    bool ok = false;
    if (s >= 0) {
        struct timeval tv = { .tv_sec = 2 };
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        uint8_t q[48] = { 0x23 }, r[48];                         /* LI 0, version 4, mode 3 = a client */
        if (sendto(s, q, sizeof q, 0, res->ai_addr, res->ai_addrlen) == (int)sizeof q
            && recv(s, r, sizeof r, 0) == (int)sizeof r && (r[0] & 7) == 4 && r[1] != 0) {   /* mode 4 = a server's answer, stratum 0 = a refusal */
            uint32_t secs = (uint32_t)r[40] << 24 | (uint32_t)r[41] << 16 | (uint32_t)r[42] << 8 | r[43];   /* the transmit stamp, seconds since 1900 */
            int64_t u = (int64_t)secs - 2208988800LL;
            if (u > 1700000000) { *unix_out = u; ok = true; }
        }
        close(s);
    }
    freeaddrinfo(res);
    if (!ok) ESP_LOGW(TAG, "time: no answer from %s", host);
    return ok;
}
#else
/* (0.4.4) THE TIME ON A BIG SCREEN: the same 48-byte question, through lwIP's own UDP and DNS calls instead of the socket
 * API - the sockets alone would bring lwIP's socket layer into the radio image (~12 KB: the 10.1's slot has not got them;
 * docs/home-wifi-0.4.4.md). Each call runs on lwIP's own thread (tcpip_callback); the answer comes back through a
 * semaphore. One host at a time; every ask has its number (s_nj.gen) and a late answer to an earlier one is dropped. The
 * name and the answer get 4 s together (the sockets: the name's lookup, then 2 s for the answer). */
#include "lwip/tcpip.h"
#include "lwip/udp.h"
#include "lwip/dns.h"
#include "lwip/pbuf.h"
enum { NJ_WAIT, NJ_GOT, NJ_NONAME, NJ_FAIL };
static struct { const char *host; struct udp_pcb *pcb; volatile int st; volatile uint32_t gen; uint8_t r[48]; } s_nj;
static SemaphoreHandle_t s_ntp_sem;
static void nj_done(uint32_t g, int st) { if (g != s_nj.gen || s_nj.st != NJ_WAIT) return; s_nj.st = st; xSemaphoreGive(s_ntp_sem); }   /* (an earlier ask's: dropped) */
static void nj_recv(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *a, u16_t port) {   /* (lwIP's thread) */
    (void)pcb; (void)a; (void)port;
    if (!p) return;
    const uint32_t g = (uint32_t)(uintptr_t)arg;
    if (g == s_nj.gen && s_nj.st == NJ_WAIT && p->tot_len >= sizeof s_nj.r) { pbuf_copy_partial(p, s_nj.r, sizeof s_nj.r, 0); nj_done(g, NJ_GOT); }
    pbuf_free(p);
}
static void nj_send(uint32_t g, const ip_addr_t *to) {      /* (lwIP's thread) */
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, 48, PBUF_RAM);
    if (!p || !s_nj.pcb || udp_connect(s_nj.pcb, to, 123) != ERR_OK) { if (p) pbuf_free(p); nj_done(g, NJ_FAIL); return; }   /* (connected: only
                                                                     the server asked is heard) */
    memset(p->payload, 0, 48); ((uint8_t *)p->payload)[0] = 0x23;   /* LI 0, version 4, mode 3 = a client */
    if (udp_send(s_nj.pcb, p) != ERR_OK) nj_done(g, NJ_FAIL);
    pbuf_free(p);
}
static void nj_named(const char *name, const ip_addr_t *ip, void *arg) {   /* (lwIP's thread) the name's answer */
    (void)name;
    const uint32_t g = (uint32_t)(uintptr_t)arg;
    if (g != s_nj.gen || s_nj.st != NJ_WAIT) return;          /* (an earlier ask's) */
    if (!ip) { nj_done(g, NJ_NONAME); return; }
    nj_send(g, ip);
}
static void nj_start(void *arg) {                           /* (lwIP's thread) */
    const uint32_t g = (uint32_t)(uintptr_t)arg;
    if (g != s_nj.gen) return;                               /* (its ask gave up before lwIP got to it) */
    if (!(s_nj.pcb = udp_new())) { nj_done(g, NJ_FAIL); return; }
    udp_recv(s_nj.pcb, nj_recv, arg);
    ip_addr_t ip; const err_t e = dns_gethostbyname(s_nj.host, &ip, nj_named, arg);
    if (e == ERR_OK) nj_send(g, &ip); else if (e != ERR_INPROGRESS) nj_done(g, NJ_NONAME);
}
static void nj_stop(void *arg) { (void)arg; if (s_nj.pcb) { udp_remove(s_nj.pcb); s_nj.pcb = NULL; } }   /* (lwIP's thread: before the next start) */
static bool ntp_ask(const char *host, int64_t *unix_out) {
    if (!s_ntp_sem && !(s_ntp_sem = xSemaphoreCreateBinary())) return false;
    xSemaphoreTake(s_ntp_sem, 0);
    s_nj.host = host; s_nj.st = NJ_WAIT; const uint32_t g = ++s_nj.gen;
    bool ok = false;
    if (tcpip_callback(nj_start, (void *)(uintptr_t)g) == ERR_OK) {
        if (xSemaphoreTake(s_ntp_sem, pdMS_TO_TICKS(4000)) == pdTRUE && s_nj.st == NJ_GOT)   /* the answer checked: home_net.h */
            ok = home_net_ntp_reply(s_nj.r, sizeof s_nj.r, HOME_NET_CEILING(__DATE__), unix_out);
        ++s_nj.gen;                                          /* (anything later is an earlier ask's) */
        tcpip_callback(nj_stop, NULL);
    }
    if (!ok) ESP_LOGW(TAG, "time: %s %s", host, s_nj.st == NJ_NONAME ? "did not resolve" : s_nj.st == NJ_GOT ? "answered, not believed" : "no answer");
    return ok;
}
#endif
/* ---- THE UPDATE HINT (0.4.5, common/upd_hint.h; Strato 12-02 "i like the dns hint idea") ----
 * Right after the boot's time is got, still joined: at most once a day, ONE TXT question to the network's own name
 * server (the one DHCP gave), one resend after 500 ms, 1 s in all (1.3 s on a big screen, its stop included); silent whatever happens.
 * Begun only with HINT_ROOM_US of the time check's budget left. The answer is a hint and
 * only a hint (upd_hint.h says what a forged one can do: a mark, nothing more). The keeping: NVS wifi/hint, 16 bytes.
 * Built only with the look (PT_UPD_HINT_SHOW): off, nothing would read the hint, so nothing is asked and nothing is
 * written - the question is never sent and NVS wifi/hint never touched (the privacy page: the tank goes online for
 * GitHub and the time, nothing else). The three net_port_hint_ calls then answer "no hint". */
#include "upd_hint.h"
#if PT_UPD_HINT_SHOW
#include "lwip/dns.h"
#define HINT_NVS_KEY "hint"
#define HINT_ROOM_US 2000000LL                              /* the ask is begun only with this much of the time check's budget left (its worst: 1.3 s) */
EXT_RAM_BSS_ATTR static uh_store_t s_hint; EXT_RAM_BSS_ATTR static bool s_hint_read;   /* (PSRAM: no internal RAM for the hint) */
static uh_store_t *hint_store(void) {                       /* read once a boot, settled against this version at every ask */
    if (!s_hint_read) {
        s_hint_read = true; memset(&s_hint, 0, sizeof s_hint);
        nvs_handle_t h; size_t n = sizeof s_hint;
        if (nvs_open(WIFI_NVS_NS, NVS_READONLY, &h) == ESP_OK) {
            if (nvs_get_blob(h, HINT_NVS_KEY, &s_hint, &n) != ESP_OK || n != sizeof s_hint) memset(&s_hint, 0, sizeof s_hint);
            nvs_close(h);
        }
    }
    return &s_hint;
}
static void hint_write(void) {
    nvs_handle_t h;
    if (nvs_open(WIFI_NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, HINT_NVS_KEY, &s_hint, sizeof s_hint) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}
static bool s_hint_settled;                                 /* (settled once a boot: the running version does not change in one) */
static uh_store_t *hint_settled(void) {
    uh_store_t *st = hint_store();
    if (!s_hint_settled) { s_hint_settled = true; if (uh_settle(st, PT_RELEASE_NUM)) hint_write(); }
    return st;
}
uint32_t net_port_hint_offer(void) { return uh_offer(hint_settled(), PT_RELEASE_NUM); }
void net_port_hint_decline(uint32_t rel) { uh_store_t *st = hint_settled(); const uint32_t no = st->no; uh_decline_to(st, rel); if (st->no != no) hint_write(); }
bool net_port_hint_boot_line(void) { const bool b = uh_boot_line(hint_settled(), PT_RELEASE_NUM); if (b) hint_write(); return b; }
#if !NET_HOSTED
/* the pocket boards: a socket, as the time's question is */
static int hint_ask(const uint8_t *q, size_t qn, uint8_t *r, bool *keep) {   /* the answer's length; 0 = none came */
    (void)keep;
    const ip_addr_t *ns = dns_getserver(0);
    if (!ns || ip_addr_isany(ns) || !IP_IS_V4(ns)) return 0;
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(53) };
    to.sin_addr.s_addr = ip4_addr_get_u32(ip_2_ip4(ns));
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP), n = 0;
    if (s < 0) return 0;
    struct timeval tv = { .tv_usec = UH_WAIT_MS * 1000 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    if (connect(s, (struct sockaddr *)&to, sizeof to) != 0) { close(s); return 0; }   /* (connected: only the name server is heard) */
    for (int k = 0; k < 2 && n <= 0; k++) {                 /* the question, and once more if 500 ms pass in silence */
        if (send(s, q, qn, 0) != (int)qn) break;
        n = recv(s, r, UH_MSG_MAX, 0);                      /* (a larger datagram comes cut to UH_MSG_MAX: refused as oversized) */
    }
    close(s);
    return n > 0 ? n : 0;
}
#else
/* the big screens: lwIP's raw UDP on its own thread, as the time's question is (no socket layer in the radio image) */
enum { HJ_WAIT, HJ_GOT, HJ_FAIL };
EXT_RAM_BSS_ATTR static struct { struct udp_pcb *pcb; volatile int st; volatile uint32_t gen; const uint8_t *q; size_t qn; uint8_t *r; volatile int n; volatile bool stopped; } s_hj;
static SemaphoreHandle_t s_hj_sem;
static void hj_done(uint32_t g, int st) { if (g != s_hj.gen || s_hj.st != HJ_WAIT) return; s_hj.st = st; xSemaphoreGive(s_hj_sem); }
static void hj_recv(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *a, u16_t port) {   /* (lwIP's thread) */
    (void)pcb; (void)a; (void)port;
    if (!p) return;
    const uint32_t g = (uint32_t)(uintptr_t)arg;
    if (g == s_hj.gen && s_hj.st == HJ_WAIT) {
        const int n = p->tot_len < UH_MSG_MAX ? p->tot_len : UH_MSG_MAX;   /* (larger: cut to UH_MSG_MAX, refused as oversized) */
        pbuf_copy_partial(p, s_hj.r, (u16_t)n, 0); s_hj.n = n; hj_done(g, HJ_GOT);
    }
    pbuf_free(p);
}
static void hj_send(void *arg) {                            /* (lwIP's thread) the question; again for the resend */
    const uint32_t g = (uint32_t)(uintptr_t)arg;
    if (g != s_hj.gen) return;
    const ip_addr_t *ns = dns_getserver(0);
    if (!ns || ip_addr_isany(ns) || !IP_IS_V4(ns)) { hj_done(g, HJ_FAIL); return; }
    if (!s_hj.pcb && !(s_hj.pcb = udp_new())) { hj_done(g, HJ_FAIL); return; }
    udp_recv(s_hj.pcb, hj_recv, arg);                        /* (at every send: a pcb an earlier ask could not stop answers to this one) */
    if (udp_connect(s_hj.pcb, ns, 53) != ERR_OK) { hj_done(g, HJ_FAIL); return; }   /* (connected: only the name server is heard) */
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)s_hj.qn, PBUF_RAM);
    if (!p) { hj_done(g, HJ_FAIL); return; }
    memcpy(p->payload, s_hj.q, s_hj.qn);
    if (udp_send(s_hj.pcb, p) != ERR_OK) hj_done(g, HJ_FAIL);
    pbuf_free(p);
}
static void hj_stop(void *arg) { (void)arg; if (s_hj.pcb) { udp_remove(s_hj.pcb); s_hj.pcb = NULL; } s_hj.stopped = true; xSemaphoreGive(s_hj_sem); }
/* the worst case: two 500 ms waits and 300 ms for the stop, 1.3 s (the pocket boards' socket: two 500 ms waits) */
static int hint_ask(const uint8_t *q, size_t qn, uint8_t *r, bool *keep) {
    if (!s_hj_sem && !(s_hj_sem = xSemaphoreCreateBinary())) return 0;
    xSemaphoreTake(s_hj_sem, 0);
    s_hj.q = q; s_hj.qn = qn; s_hj.r = r; s_hj.n = 0; s_hj.st = HJ_WAIT;
    const uint32_t g = ++s_hj.gen;
    for (int k = 0; k < 2 && s_hj.st == HJ_WAIT; k++) {
        if (tcpip_try_callback(hj_send, (void *)(uintptr_t)g) != ERR_OK) break;   /* (try: never waits on a full lwIP mailbox) */
        xSemaphoreTake(s_hj_sem, pdMS_TO_TICKS(UH_WAIT_MS));
    }
    const int n = s_hj.st == HJ_GOT ? s_hj.n : 0;
    ++s_hj.gen;                                              /* (anything later is this ask's: dropped) */
    s_hj.stopped = false;                                    /* the pcb gone ON lwIP's thread before r may go: no answer is mid-copy into it */
    bool queued = false;                                     /* the stop, tried again while lwIP's mailbox is full; 300 ms in all */
    for (int64_t t0 = esp_timer_get_time(), left; !s_hj.stopped && (left = 300000 - (esp_timer_get_time() - t0)) > 0; ) {
        if (!queued) queued = tcpip_try_callback(hj_stop, NULL) == ERR_OK;
        xSemaphoreTake(s_hj_sem, pdMS_TO_TICKS(left < 50000 ? (left + 999) / 1000 : 50));
    }
    if (!s_hj.stopped) *keep = true;                         /* (lwIP's thread did not get to it: r is left to it, never freed) */
    return n;
}
#endif
static void hint_after_time(int64_t now) {                  /* (the time just got, the network still joined) */
    uh_store_t *st = hint_settled();
    uint8_t mac[6] = { 0 }; esp_efuse_mac_get_default(mac);   /* (the base MAC: the P4 has no Wi-Fi MAC of its own) */
    if (!uh_due(st, now, uh_spread(mac))) return;
    char name[UH_NAME_MAX]; uint8_t q[UH_NAME_MAX + 18];
    const char *board = update_target_board();
    size_t qn = uh_name(board, name, sizeof name) ? uh_query(q, sizeof q, name, (uint16_t)esp_random()) : 0;
    uint8_t *r = qn ? heap_caps_malloc(UH_MSG_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;   /* (PSRAM: no internal RAM for it) */
    if (!r) return;
    const int64_t t0 = esp_timer_get_time();
    bool keep = false;
    const int n = hint_ask(q, qn, r, &keep);
    uint32_t rel = 0;
    const int got = n ? uh_answer(r, (size_t)n, q, qn, board, &rel) : UH_SILENT;
    if (!keep) free(r);
    uh_asked(st, now, got, rel);
    hint_write();
    char w[20] = ""; if (rel) uh_words(rel, w, sizeof w);
    ESP_LOGI(TAG, "hint: %s: %s %s in %d ms%s", name, got == UH_GOT ? "names" : got == UH_NONE ? "no hint in the answer" : "no answer",
             w, (int)((esp_timer_get_time() - t0) / 1000), got != UH_GOT ? "" : uh_offer(st, PT_RELEASE_NUM) ? " - newer: kept" : " - not newer");
}
#if NET_TLS
static void hint_real(uint32_t latest) { uh_store_t *st = hint_settled(); if (uh_real(st, latest)) hint_write(); }   /* (update mode's real check) */
#endif
#else   /* !PT_UPD_HINT_SHOW: no ask, no keeping */
uint32_t net_port_hint_offer(void) { return 0; }
void net_port_hint_decline(uint32_t rel) { (void)rel; }
bool net_port_hint_boot_line(void) { return false; }
#endif  /* PT_UPD_HINT_SHOW */
/* A dark glass is waiting: three tries of 10 s, all of it inside 30 s
 * (Strato, 2026-10-23; it was two of 8 s, and one when the first sweep
 * missed the router); a router not seen is swept for until the 30 s are
 * up (do_connect_n). The page's five stay the page's. */
#define SYNC_TRIES    3
#define SYNC_WAIT_MS  10000
#define SYNC_BUDGET_US 30000000LL
#define SYNC_QUICK_TRIES 2                                     /* the quick look (0.4.1): the learned channel, then one sweep of them all */
#define SYNC_LOOK_MIN_MS   4000                                /* several saved: a scan (about 2 s) is not begun with less than this left */
#define SYNC_LOOK_PAUSE_MS 1500                                /* ... and the pause between two of them (the sweeps' own) */
static char s_why[80] = "no sync yet";
const char *net_time_why(void) { return s_why; }
static void why_connect_failed(void) {
    const char *what = s_err == NET_ERR_RADIO ? "the radio would not start"
                     : s_last_reason == WIFI_REASON_NO_AP_FOUND ? "the router was not seen"
                     : s_err == NET_ERR_PASSWORD ? "the router refused (password?)"
                     : s_last_timed_out ? "no answer from the router" : "the router dropped it";
    snprintf(s_why, sizeof s_why, "%s, %d %s, reason %d", what, s_tries, s_tries == 1 ? "try" : "tries", s_last_reason);
}
static void use_net(const wifi_net_t *e) { snprintf(s_ssid, sizeof s_ssid, "%s", e->ssid); snprintf(s_pass, sizeof s_pass, "%s", e->pass); s_boot_chan = e->chan; }
/* THE TIME CHECK'S CONNECT (0.4.2, several saved networks; wifi_nets.h has the order and wifi_nets_next the
 * "which one next" - the host tests that; this is the radio's side of it).
 *  - ONE saved: 0.4.1 to the letter.
 *  - SEVERAL: the one used last gets the first try as ever - its learned channel, and the driver's sweep on from
 *    there - so the morning at home is not a millisecond slower. Seen in that try (refused, silent), it keeps its
 *    tries as ever. If it did not join, the radio SCANS (about 2 s) and the saved networks IN RANGE are tried in the
 *    tank's order, each ONCE: one that is in range and will not join (its password changed, a neighbor's network
 *    of the same name) is passed over for the next, and what is left of the budget is shared between the ones
 *    still to try (the last gets all of it). The one used last is among them again only if its first try did not
 *    see it (a cold radio's first sweep misses a router now and then).
 *    The quick look: the first try, ONE scan, one try at each in range, then it gives up.
 *    The full look: more scans, SYNC_LOOK_PAUSE_MS apart, while SYNC_LOOK_MIN_MS of the budget is left - it ends
 *    inside SYNC_BUDGET_US, as the sweeps for one network did, and never later.
 *  - "SEEN", for the quick-look rule (net_time_sync: not seen -> miss + 1 -> the next boot looks quick), is the FIRST
 *    try's alone, as it was with one network. A name the scan heard that would not join does NOT count: a tank with
 *    nothing it can join stays on the quick look instead of spending the whole budget at every wake.
 * s_looks: the scans made; s_cands: the networks tried after them (net_time_why) */
static int s_looks, s_cands;
#if NET_HOSTED
/* (0.4.4, home_net.h) the big screens' early give-up, the page's line and the check's ending */
static bool s_early;
static volatile bool s_joined;
static int s_end = HN_END_GOT;
void net_time_set_early(bool early) { s_early = early; }
void net_time_look_line(char *out, size_t cap) { const wifi_nets_t *w = nets_cache(); home_net_look_line(out, cap, w->n, w->n ? w->net[0].ssid : "", s_joined); }
int net_time_end(void) { return s_end; }
#define EARLY s_early
#else
#define EARLY false
#endif
static void sync_connect(int64_t deadline_us, bool quick) {
    const int n = nets_cache()->n;
    use_net(&nets_cache()->net[0]); s_looks = 0; s_cands = 0;
    if (n <= 1) { do_connect_n(SYNC_TRIES, SYNC_WAIT_MS, deadline_us, true, quick || EARLY ? SYNC_QUICK_TRIES : 0); return; }
    do_connect_n(SYNC_TRIES, SYNC_WAIT_MS, deadline_us, true, 1);
    if (s_state == NET_DONE || s_err == NET_ERR_RADIO || s_abort) return;
    const bool first_seen = s_seen;
    wifi_names_t tried; wifi_names_clear(&tried);
    if (first_seen) wifi_names_add(&tried, s_ssid);          /* (it was there and had its tries) */
    bool looked = false;
    while (!s_abort && (deadline_us - esp_timer_get_time()) / 1000 >= SYNC_LOOK_MIN_MS) {
        if (!looked) { s_looks++; looked = true; if (!scan_once()) wifi_names_clear(&s_saw); }
        const wifi_nets_t *w = nets_cache();
        const int i = wifi_nets_next(w, &s_saw, &tried), left = wifi_nets_left(w, &s_saw, &tried);
        if (i < 0) {                                         /* nobody (else) in range */
#if NET_HOSTED
            if (home_net_scan_stop(quick, s_early, (int)((deadline_us - esp_timer_get_time()) / 1000), SYNC_LOOK_PAUSE_MS, SYNC_LOOK_MIN_MS)) break;
#else
            if (quick || (deadline_us - esp_timer_get_time()) / 1000 < SYNC_LOOK_PAUSE_MS + SYNC_LOOK_MIN_MS) break;
#endif
            vTaskDelay(pdMS_TO_TICKS(SYNC_LOOK_PAUSE_MS)); looked = false;
            continue;
        }
        use_net(&w->net[i]); if (saw_chan(s_ssid)) s_boot_chan = saw_chan(s_ssid);
        wifi_names_add(&tried, s_ssid); s_cands++;
        const int64_t now = esp_timer_get_time(), share = now + (deadline_us - now) / (left > 0 ? left : 1);
        ESP_LOGI(TAG, "time: %s is in range (scan %d, channel %d), %d ms for it", s_ssid, s_looks, s_boot_chan, (int)((share - now) / 1000));
        s_state = NET_BUSY;
        do_connect_n(quick ? 1 : SYNC_TRIES, SYNC_WAIT_MS, share, true, quick ? 1 : 0);
        if (s_state == NET_DONE || s_err == NET_ERR_RADIO) return;
    }
    if (!s_cands && !first_seen) { s_last_reason = WIFI_REASON_NO_AP_FOUND; s_last_timed_out = false; s_err = NET_ERR_NO_SIGNAL; }
    if (s_abort) s_err = NET_ERR_ABORTED;
    s_seen = first_seen; s_state = NET_FAILED;
}
bool net_time_sync(int64_t *unix_out, int64_t *at_us, bool quick) {
    if (!nets_cache()->n) { snprintf(s_why, sizeof s_why, "no network saved"); return false; }
#if NET_HOSTED
    if (!home_net_may_start(&s_hn)) { snprintf(s_why, sizeof s_why, "the radio is still busy (an earlier op)"); return false; }
#endif
    int64_t t0 = esp_timer_get_time(), deadline = t0 + SYNC_BUDGET_US;
    if (!s_ev) s_ev = xEventGroupCreate();
    s_abort = false; s_state = NET_BUSY;
    bool ok = false;
#if NET_HOSTED
    s_joined = false; s_end = HN_END_RADIO;
    if (!radio_up()) snprintf(s_why, sizeof s_why, "%s", s_refuse == NET_ERR_RADIO_UPDATE ? "the radio chip's update is still to come" : "the radio would not start");
#else
    if (!radio_up()) snprintf(s_why, sizeof s_why, "the radio would not start");
#endif
    else {
        sync_connect(deadline, quick);
        if (s_state != NET_DONE) {
            why_connect_failed();
            if (s_looks && s_err != NET_ERR_RADIO)
                snprintf(s_why, sizeof s_why, "none of the %d saved joined: %d %s, %d in range tried, reason %d", nets_cache()->n, s_looks, s_looks == 1 ? "scan" : "scans", s_cands, s_last_reason);
            if (s_err != NET_ERR_RADIO && !s_seen) miss_put(miss_get() + 1);   /* nobody there: the next boot's check is a quick look */
            else if (s_seen && miss_get()) miss_put(0);                          /* seen, just not answering: the next one looks in full */
            if (quick && !s_seen && s_err != NET_ERR_RADIO) { size_t n = strlen(s_why); snprintf(s_why + n, sizeof s_why - n, " (a quick look)"); }
        }
        else {
#if NET_HOSTED
            s_joined = true;                                     /* (the page: CHECKING THE TIME) */
#endif
            static const char *HOSTS[] = { "pool.ntp.org", "time.google.com", "time.cloudflare.com" };
            for (size_t i = 0; i < sizeof HOSTS / sizeof *HOSTS && !ok; i++) {
                if (i && esp_timer_get_time() > deadline) break;  /* the first server is always asked */
                if (ntp_ask(HOSTS[i], unix_out)) { *at_us = esp_timer_get_time(); ok = true; }
            }
#if PT_UPD_HINT_SHOW
            if (ok) (void)hint_settled();                      /* (settled here, after the time: never first on the render task's frame) */
            if (ok && esp_timer_get_time() < deadline - HINT_ROOM_US)   /* (0.4.5: the update hint, 1.3 s at most - only with room left in the
                                                                           budget, so it never carries the check past it nor the big screens' cap) */
                hint_after_time(*unix_out + (esp_timer_get_time() - *at_us) / 1000000);
#endif
            if (ok) snprintf(s_why, sizeof s_why, "on the network at try %d", s_tries);
            else snprintf(s_why, sizeof s_why, "on the network (try %d), but no time server answered", s_tries);
        }
#if NET_HOSTED
        s_end = home_net_end(ok, s_err == NET_ERR_RADIO, s_joined, s_seen);   /* (radio_up refused: HN_END_RADIO, set above) */
#endif
    }
    net_port_off();
    ESP_LOGI(TAG, "time from the internet: %s in %d ms (%s)", ok ? "got it" : "FAILED", (int)((esp_timer_get_time() - t0) / 1000), s_why);
    return ok;
}
#if NET_TLS
static uint32_t parse_release(const char *s) {
    int a = 0, b = 0, c = 0, d = 0; if (sscanf(s, "%d.%d.%d.%d", &a, &b, &c, &d) < 2) return 0;
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d;   /* version.h: four bytes since 0.3.8.1 */
}
static bool parse_manifest(const char *json, update_manifest_t *m) {
    cJSON *root = cJSON_Parse(json); if (!root) return false;
    memset(m, 0, sizeof *m); s_app_url[0] = 0;
    const cJSON *rel = cJSON_GetObjectItem(root, "release"), *app = cJSON_GetObjectItem(root, "app"), *model = cJSON_GetObjectItem(root, "model");
    if (!cJSON_IsString(rel) || !cJSON_IsObject(app)) { cJSON_Delete(root); return false; }
    snprintf(m->release, sizeof m->release, "%s", rel->valuestring);
    const cJSON *num = cJSON_GetObjectItem(root, "release_num");
    m->release_num = cJSON_IsNumber(num) ? (uint32_t)num->valuedouble : parse_release(m->release);
    const cJSON *v;
    if (cJSON_IsString(v = cJSON_GetObjectItem(root, "build"))) snprintf(m->build, sizeof m->build, "%s", v->valuestring);
    if (cJSON_IsString(v = cJSON_GetObjectItem(root, "board"))) snprintf(m->board, sizeof m->board, "%s", v->valuestring);   /* none = refused */
    if (cJSON_IsString(v = cJSON_GetObjectItem(root, "min_from"))) m->min_from = parse_release(v->valuestring);
    else if (cJSON_IsNumber(v)) m->min_from = (uint32_t)v->valuedouble;
    if (cJSON_IsString(v = cJSON_GetObjectItem(root, "note"))) snprintf(m->note, sizeof m->note, "%s", v->valuestring);
    if (cJSON_IsBool(v = cJSON_GetObjectItem(root, "needs_cable"))) m->needs_cable = cJSON_IsTrue(v);
    if (cJSON_IsString(v = cJSON_GetObjectItem(app, "url"))) snprintf(s_app_url, sizeof s_app_url, "%s", v->valuestring);
    if (cJSON_IsNumber(v = cJSON_GetObjectItem(app, "size"))) m->app_size = (uint32_t)v->valuedouble;
    if (cJSON_IsObject(model)) {
        if (cJSON_IsString(v = cJSON_GetObjectItem(model, "version"))) snprintf(m->model_version, sizeof m->model_version, "%s", v->valuestring);
        if (cJSON_IsNumber(v = cJSON_GetObjectItem(model, "size"))) m->model_size = (uint32_t)v->valuedouble;
        m->model_offered = cJSON_IsString(cJSON_GetObjectItem(model, "url"));
        /* phase one cannot fetch a model: a release that needs a different one takes the cable */
        if (m->model_version[0] && strcmp(m->model_version, PT_MODEL_TAG) != 0) m->needs_cable = true;
    }
    cJSON_Delete(root);
    return s_app_url[0] != 0 && m->release_num != 0;
}
/* one small GET into buf (cap - 1 bytes and a 0): the HTTP status, 0 = no
 * answer. GitHub answers a release asset's address with a redirect, twice
 * (releases/latest/download -> releases/download/<tag> -> the asset host, a
 * 900-byte signed address). The open / fetch_headers pair used here does NOT
 * follow redirects by itself (only esp_http_client_perform does): 0.3.0's
 * first build read the 302 as the answer and said NO ANSWER to every check
 * against the real release - a tank that could never see an update
 * (2026-10-04; the rehearsal's files sat on a host that answers directly).
 * Follow them by hand, a few hops at most. */
static int http_get_small(const char *url, char *buf, int cap, int timeout_ms, int *len) {
    *len = 0; buf[0] = 0;
    esp_http_client_config_t hc = { .url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = timeout_ms,
                                    .buffer_size = 2048, .buffer_size_tx = 2048, .max_redirection_count = 8 };
    esp_http_client_handle_t c = esp_http_client_init(&hc);
    if (!c) return 0;
    int status = 0;
    for (int hop = 0; hop < 6; hop++) {
        if (esp_http_client_open(c, 0) != ESP_OK) { status = 0; break; }
        (void)esp_http_client_fetch_headers(c);
        status = esp_http_client_get_status_code(c);
        if (status != 301 && status != 302 && status != 303 && status != 307 && status != 308) break;
        ESP_LOGI(TAG, "HTTP %d, following the redirect (hop %d)", status, hop + 1);
        if (esp_http_client_set_redirection(c) != ESP_OK) break;
        int drained = 0; esp_http_client_flush_response(c, &drained);
        esp_http_client_close(c);
    }
    int n = 0;
    if (status) { while (n < cap - 1) { int r = esp_http_client_read(c, buf + n, cap - 1 - n); if (r <= 0) break; n += r; } }
    buf[n] = 0; *len = n;
    esp_http_client_close(c); esp_http_client_cleanup(c);
    return status;
}

#if NET_CREW
/* the crew check: the board's code hashed (the code itself never leaves the
 * board), the board it IS. 200 {"crew":true,"manifest":"https://..."} -> that
 * manifest; {"crew":true} -> crew, the release channel; 404 or "crew":false
 * -> not crew; anything else (no answer, a 5xx, a page we don't understand)
 * -> the release channel and the last answer stands. A crew outage can never
 * stop a public update. */
static void crew_check(char *manifest, size_t cap, char *buf, int bufcap) {
    manifest[0] = 0;
    char code[NET_CODE_LEN + 1];
    if (!net_port_board_code(code)) return;
    uint8_t h[32]; mbedtls_sha256((const uint8_t *)code, NET_CODE_LEN, h, 0);
    char url[NET_URL_MAX + 1], hex[65];
    for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", h[i]);
    snprintf(url, sizeof url, CREW_CHECK_URL "?b=%s&c=%s", update_target_board(), hex);
    int n = 0, status = http_get_small(url, buf, bufcap, CREW_TIMEOUT_MS, &n);
    if (status == 404) { ESP_LOGI(TAG, "crew: not on the list (%.8s)", hex); crew_set(0); return; }
    if (status != 200 || n <= 0) { ESP_LOGI(TAG, "crew: no clear answer (HTTP %d) - the release channel", status); return; }
    cJSON *root = cJSON_Parse(buf);
    const cJSON *crew = root ? cJSON_GetObjectItem(root, "crew") : NULL, *m = root ? cJSON_GetObjectItem(root, "manifest") : NULL;
    if (cJSON_IsBool(crew)) {
        crew_set(cJSON_IsTrue(crew));
        if (cJSON_IsTrue(crew) && cJSON_IsString(m) && !strncmp(m->valuestring, "https://", 8) && strlen(m->valuestring) <= cap - 1)
            snprintf(manifest, cap, "%s", m->valuestring);
        ESP_LOGI(TAG, "crew: %s (%.8s)%s%s", cJSON_IsTrue(crew) ? "HATCHERY CREW" : "not on the list", hex,
                 manifest[0] ? ", early builds at " : "", manifest);
    } else ESP_LOGW(TAG, "crew: an answer without \"crew\" - the release channel");
    cJSON_Delete(root);
}
#endif

static int fetch_manifest(const char *url, char *buf) {   /* the manifest at url into s_m / s_app_url: a NET_ERR_* */
    ESP_LOGI(TAG, "manifest: %s", url);
    int n = 0, status = http_get_small(url, buf, 4096, 12000, &n);
    if (status == 200 && n > 0) return parse_manifest(buf, &s_m) ? NET_ERR_NONE : NET_ERR_BAD_MANIFEST;
    ESP_LOGW(TAG, "manifest: HTTP %d, %d bytes", status, n);
    return status == 404 ? NET_ERR_BAD_MANIFEST : NET_ERR_NO_NET;
}
static void do_check(void) {
    char *buf = heap_caps_malloc(4096 + NET_URL_MAX + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) { s_err = NET_ERR_NO_NET; s_state = NET_FAILED; return; }
    char *crew_manifest = buf + 4096;                       /* the early manifest's URL rides past the answer's 4 KB, in PSRAM: never
                                                               .bss (161 B of internal RAM, 0.4.1 audit F3) nor the worker's stack,
                                                               where the TLS handshake runs (an answer stops at 4095 bytes + its 0) */
    crew_manifest[0] = 0;
    char override[NET_URL_MAX + 1];
    bool test_channel = nvs_get_str_ns("url", override, sizeof override) && override[0];   /* the director's `ota url` wins */
#if NET_CREW
    if (!test_channel) crew_check(crew_manifest, NET_URL_MAX + 1, buf, 4096);
#else
    (void)test_channel;
#endif
    const char *url = !test_channel && crew_manifest[0] ? crew_manifest : net_port_manifest_url();
    int err = fetch_manifest(url, buf);
    if (err != NET_ERR_NONE && url == crew_manifest) {   /* the early manifest would not come (a 404, a 5xx, no answer, a page we
                                                            can't read): the release channel's, as the crew check promises - a crew
                                                            outage never stops a public update (0.4.1 audit F4) */
        ESP_LOGW(TAG, "crew: the early manifest failed - the release channel's instead");
        err = fetch_manifest(net_port_manifest_url(), buf);
    }
    free(buf);
    if (err == NET_ERR_NONE) {
        ESP_LOGI(TAG, "manifest: release %s for %s (build %s), app %lu B at %s%s", s_m.release, s_m.board[0] ? s_m.board : "NO BOARD", s_m.build,
                 (unsigned long)s_m.app_size, s_app_url, s_m.needs_cable ? " - NEEDS THE CABLE" : "");
#if PT_UPD_HINT_SHOW
        hint_real(s_m.release_num);                         /* (0.4.5) the real latest: a hint is never ahead of it */
#endif
#if NET_HOSTED
        ESP_LOGI(TAG, "check: after its TLS | internal heap lowest %u KB; the worker's stack %u B never used",   /* (the bench sheet's) */
                 (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024, (unsigned)uxTaskGetStackHighWaterMark(NULL) * (unsigned)sizeof(StackType_t));
#endif
        s_state = NET_DONE;
    } else { s_err = err; s_state = NET_FAILED; }
}
static void do_install(void) {
    esp_http_client_config_t hc = { .url = s_app_url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 20000,
                                    .buffer_size = 4096, .buffer_size_tx = 2048, .max_redirection_count = 8, .keep_alive_enable = true };
    esp_https_ota_config_t oc = { .http_config = &hc, .bulk_flash_erase = false };
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    if (!slot) { s_err = NET_ERR_SPACE; s_state = NET_FAILED; return; }
    if (s_m.app_size && s_m.app_size > slot->size) { ESP_LOGE(TAG, "image %lu B > slot %lu B", (unsigned long)s_m.app_size, (unsigned long)slot->size); s_err = NET_ERR_SPACE; s_state = NET_FAILED; return; }
#if NET_HOSTED
    {   /* (0.4.5) the C6's stage in ota_1: asked again here, before the first byte (update.c asked at the check), from the
           flash and the record as they are now (common/home_net.h home_net_stage) */
        const int sr = radio_hosted_stage_rule(slot);
        if (sr != HN_STAGE_FREE) { s_err = sr == HN_STAGE_WAIT ? NET_ERR_RADIO_UPDATE : NET_ERR_CABLE; s_state = NET_FAILED; return; }
    }
#endif
    ESP_LOGI(TAG, "download %s -> %s (0x%lx)", s_app_url, slot->label, (unsigned long)slot->address);
    esp_err_t e = esp_https_ota_begin(&oc, &s_ota);
    if (e != ESP_OK) { ESP_LOGE(TAG, "ota begin: %s", esp_err_to_name(e)); s_err = NET_ERR_DOWNLOAD; s_state = NET_FAILED; return; }
    int total = esp_https_ota_get_image_size(s_ota);
    if (total <= 0) total = (int)s_m.app_size;
    int64_t last_log = 0;
    bool board_checked = false;
    while (!s_abort) {
        e = esp_https_ota_perform(s_ota);
        if (e != ESP_ERR_HTTPS_OTA_IN_PROGRESS) break;
        int got = esp_https_ota_get_image_len_read(s_ota);
        if (!board_checked && got >= 4096) {                 /* the marker is in the first sector, written by now */
            pt_board_marker_t mk; board_checked = true;
            const char *want = update_target_board();       /* the board this IS (0.3.9.3), not always this build's */
            bool ok = esp_partition_read(slot, PT_BOARD_MARKER_OFFSET, &mk, sizeof mk) == ESP_OK
                   && !memcmp(mk.magic, PT_BOARD_MAGIC, sizeof mk.magic) && !strncmp(mk.board, want, sizeof mk.board);
#if NET_HOSTED
            if (ok && !home_net_radio_image(mk.board, sizeof mk.board, want)) {   /* (0.4.5) this board's, but a build without the radio */
                ok = false; ESP_LOGE(TAG, "download: the image is for %s but WITHOUT the radio - refused (it would leave no Wi-Fi and no link)", want); }
#endif
            if (!ok) {
                mk.board[sizeof mk.board - 1] = 0;
                ESP_LOGE(TAG, "download: the image is for board \"%s\", this is %s - refused", memcmp(mk.magic, PT_BOARD_MAGIC, 8) ? "(no marker)" : mk.board, want);
                esp_https_ota_abort(s_ota); s_ota = NULL; s_err = NET_ERR_BOARD; s_state = NET_FAILED; return;
            }
            ESP_LOGI(TAG, "download: the image is for %s - this board%s", want, strcmp(want, PT_BOARD) ? " (its own version, over the 1.8's)" : "");
        }
        s_percent = total > 0 ? (int)((int64_t)got * 99 / total) : 0;
        int64_t now = esp_timer_get_time();
        if (now - last_log > 5000000) { ESP_LOGI(TAG, "download: %d / %d bytes (%d%%)", got, total, s_percent); last_log = now; }
    }
    bool aborted;                                           /* (0.4.5 audit) the abort and the point of no return, one decision: a CANCEL settled
                                                               by the page (net_port_cancel_settled) is honored here, or it saw s_finishing */
    taskENTER_CRITICAL(&s_fin_mux); aborted = s_abort; if (!aborted) s_finishing = true; taskEXIT_CRITICAL(&s_fin_mux);
    if (aborted) { esp_https_ota_abort(s_ota); s_ota = NULL; s_err = NET_ERR_ABORTED; s_state = NET_FAILED; ESP_LOGW(TAG, "download aborted"); return; }
    if (e != ESP_OK || !esp_https_ota_is_complete_data_received(s_ota)) {
        ESP_LOGE(TAG, "download: %s%s", esp_err_to_name(e), e == ESP_OK ? " (incomplete)" : "");
        esp_https_ota_abort(s_ota); s_ota = NULL;
        s_err = e == ESP_ERR_OTA_VALIDATE_FAILED || e == ESP_ERR_IMAGE_INVALID ? NET_ERR_VERIFY : NET_ERR_DOWNLOAD; s_state = NET_FAILED; return;
    }
#if NET_HOSTED
    ESP_LOGI(TAG, "download: all in - verifying | internal heap %u KB free, lowest %u KB; the worker's stack %u B never used",   /* (the bench sheet's) */
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024, (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024,
             (unsigned)uxTaskGetStackHighWaterMark(NULL) * (unsigned)sizeof(StackType_t));
#endif
    e = esp_https_ota_finish(s_ota); s_ota = NULL;          /* verifies the image (the signature too) and arms the slot */
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "ota finish: %s", esp_err_to_name(e));
        s_err = e == ESP_ERR_OTA_VALIDATE_FAILED || e == ESP_ERR_IMAGE_INVALID ? NET_ERR_VERIFY : NET_ERR_DOWNLOAD; s_state = NET_FAILED; return;
    }
    s_percent = 100;
#if NET_HOSTED
    ESP_LOGI(TAG, "installed: %s boots next | internal heap lowest %u KB; the worker's stack %u B never used", slot->label,
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024, (unsigned)uxTaskGetStackHighWaterMark(NULL) * (unsigned)sizeof(StackType_t));
#else
    ESP_LOGI(TAG, "installed: %s boots next", slot->label);
#endif
    s_state = NET_DONE;
}
#endif
#if NET_HOSTED
/* (0.4.5, update.h) asked by update.c when the check found an update: would the download be let through? NET_ERR_NONE,
   NET_ERR_RADIO_UPDATE (the radio chip's own update first) or NET_ERR_CABLE (the C6's stage: home_net_stage) */
int net_port_install_may(void) {
    const int sr = radio_hosted_stage_rule(esp_ota_get_next_update_partition(NULL));
    return sr == HN_STAGE_FREE ? NET_ERR_NONE : sr == HN_STAGE_WAIT ? NET_ERR_RADIO_UPDATE : NET_ERR_CABLE;
}
#endif
#if NET_HOSTED
/* the station's off, finished (net_port_off, or the worker for an off it was owed): off the network, the C6's station
   config cleared - it forgets the network and its password, and a reconnect it had queued by itself (hosted 3.0.9's
   coprocessor reconnects when a config arrives mid-connect) finds nothing to join - then a last disconnect after a
   moment, the password out of this RAM too, and the radio given back: started and unjoined, for the link */
static void off_finish(void) {
    if (s_up) {
        esp_wifi_disconnect();
        wifi_config_t none = { 0 }; esp_wifi_set_config(WIFI_IF_STA, &none);
        vTaskDelay(pdMS_TO_TICKS(300));
        esp_wifi_disconnect();
        esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi);
        esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi);
        ESP_LOGI(TAG, "station off (the radio stays up, unjoined) | internal heap %u KB free", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
        radio_hosted_release(HN_STATION);
    }
    memset(s_pass, 0, sizeof s_pass);
    home_net_finished(&s_hn); s_up = false; s_connected = false;
}
#endif
static void worker(void *arg) {
    (void)arg;
    for (;;) {
        uint32_t op = 0;
        xTaskNotifyWait(0, 0xffffffff, &op, portMAX_DELAY);
        if (op == OP_NONE) continue;
#if NET_HOSTED
        if (!radio_up()) { s_err = s_refuse; s_state = NET_FAILED; }
        else switch (op) {
        case OP_SCAN: do_scan(); break;
        case OP_CONNECT: do_connect(); break;
        case OP_CHECK: do_check(); break;
        case OP_INSTALL: do_install(); break;
        default: break;
        }
        if (home_net_worker_done(&s_hn)) { ESP_LOGW(TAG, "station: the worker is back - it finishes the off it was owed"); off_finish(); s_op = OP_NONE; s_state = NET_IDLE; }
#else
        if (!radio_up()) { s_err = NET_ERR_RADIO; s_state = NET_FAILED; continue; }
        switch (op) {
        case OP_SCAN: do_scan(); break;
        case OP_CONNECT: do_connect(); break;
        case OP_CHECK: do_check(); break;
        case OP_INSTALL: do_install(); break;
        default: break;
        }
#endif
    }
}
static void begin(int op) {
    if (!s_ev) s_ev = xEventGroupCreate();
#if NET_HOSTED
    if (!home_net_may_start(&s_hn)) { s_op = op; s_err = NET_ERR_RADIO; s_state = NET_FAILED; ESP_LOGW(TAG, "radio: an earlier op still has it"); return; }
    s_hn.wbusy = true;                                       /* (before the worker can run: an off from here on waits for it) */
#endif
#if NET_HOSTED
    if (!s_task && xTaskCreatePinnedToCore(worker, "net", 12288, NULL, 5, &s_task, 1) != pdPASS) {   /* (the review's 4: net_port_off deletes it) */
        s_task = NULL; s_hn.wbusy = false; s_op = op; s_err = NET_ERR_RADIO; s_state = NET_FAILED; ESP_LOGE(TAG, "radio: no room for the network's task"); return; }
#else
    if (!s_task) xTaskCreatePinnedToCore(worker, "net", 12288, NULL, 5, &s_task, 1);
#endif
    s_op = op; s_state = NET_BUSY; s_err = NET_ERR_NONE; s_abort = false;
    xTaskNotify(s_task, (uint32_t)op, eSetValueWithOverwrite);
}
void net_port_scan_start(void) { begin(OP_SCAN); }
int  net_port_scan_state(void) { return s_op == OP_SCAN ? s_state : NET_IDLE; }
int  net_port_scan_results(net_ap_t *out, int max) { int n = s_n_aps < max ? s_n_aps : max; memcpy(out, s_aps, n * sizeof *out); return n; }
void net_port_connect_start(const char *ssid, const char *pass) {
    snprintf(s_ssid, sizeof s_ssid, "%s", ssid); snprintf(s_pass, sizeof s_pass, "%s", pass ? pass : "");
    if (s_connected) { s_state = NET_DONE; s_op = OP_CONNECT; return; }   /* the retry after a failed check: still on */
    begin(OP_CONNECT);
}
int  net_port_connect_state(void) { return s_op == OP_CONNECT ? s_state : NET_IDLE; }
void net_port_check_start(void) { begin(OP_CHECK); }
int  net_port_check_state(const update_manifest_t **m) { if (s_op != OP_CHECK) return NET_IDLE; if (s_state == NET_DONE) *m = &s_m; return s_state; }
void net_port_install_start(void) { s_percent = 0; s_finishing = false; begin(OP_INSTALL); }
/* (0.4.5 audit, update.h) CANCEL's ONE MOMENT settled: the abort made final unless the worker is past its last look (the bytes
   all in, the image being checked and armed). Nothing is closed under the worker: stuck in a read or the TLS handshake, it
   stops at its next look (do_install), and BACK TO TANK's net_port_off waits for it as for any op */
bool net_port_cancel_settled(void) {
    taskENTER_CRITICAL(&s_fin_mux); s_abort = true; const bool settled = !s_finishing; taskEXIT_CRITICAL(&s_fin_mux);
    if (settled) ESP_LOGW(TAG, "CANCEL: no answer from the download yet - settled: it never arms the slot now");
    return settled;
}
int  net_port_install_state(int *percent) { if (s_op != OP_INSTALL) return NET_IDLE; *percent = s_percent; return s_state; }
#if NET_HOSTED
void net_port_abort(void) { s_abort = true; if (s_op == OP_CONNECT && s_hn.up) esp_wifi_disconnect(); }   /* (only the station's own radio) */
#else
void net_port_abort(void) { s_abort = true; if (s_op == OP_CONNECT) esp_wifi_disconnect(); }
#endif
int  net_port_fail_reason(void) { return s_err; }
bool net_port_busy(void) { return s_state == NET_BUSY; }
void net_port_off(void) {
    s_abort = true;
#if NET_HOSTED
    /* (common/home_net.h: THE STATION OFF, FAIL CLOSED) update mode's BACK TO TANK goes on into the tank without a restart,
       so the station must be off - and the C6 unable to rejoin by itself - before the link can have the radio. The
       disconnect ends a connect's wait at once (its loop sees the abort); then the worker gets 30 s. Done: the worker is
       deleted (its 12 KB of internal RAM back) and the off finished here. Still busy (a C6 that stopped answering: hosted's
       requests wait 5 s each): NOTHING is cleared under it - the claim stays (LINK refuses), the next op and the time check
       refuse, and the worker finishes the off itself when it returns. */
    if (s_up) esp_wifi_disconnect();
    for (int i = 0; i < 600 && s_hn.wbusy; i++) vTaskDelay(pdMS_TO_TICKS(50));
    if (!home_net_off_now(&s_hn)) { ESP_LOGW(TAG, "station: the worker is still busy after 30 s - the off is owed, the radio stays claimed"); return; }
    if (s_task) { vTaskDelete(s_task); s_task = NULL; }      /* (idle in its wait: it holds nothing) */
    off_finish();
#else
    if (s_task) {                                            /* let a download notice the abort before the driver goes */
        for (int i = 0; i < 100 && s_state == NET_BUSY; i++) vTaskDelay(pdMS_TO_TICKS(50));
        vTaskDelete(s_task); s_task = NULL;
    }
#endif
#if !NET_HOSTED
    if (s_up) {
        esp_wifi_disconnect(); esp_wifi_stop(); esp_wifi_deinit();
        esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi);
        esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi);
        if (s_netif) { esp_netif_destroy_default_wifi(s_netif); s_netif = NULL; }
        esp_event_loop_delete_default();
        s_up = false; s_connected = false;
        ESP_LOGI(TAG, "radio off: internal heap %u KB free", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
    }
#endif
    s_op = OP_NONE; s_state = NET_IDLE;
}
