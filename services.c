/* WiFi, NTP, luu tru NVS, thong tin he thong */
#include "os.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <sys/time.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "nvs.h"

static nvs_handle_t nvs;
static volatile bool up, want;
static int retry;
static char ip[16] = "-";

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *d)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        up = false; strcpy(ip, "-");
        if (want && retry++ < 5) esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *g = d;
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&g->ip_info.ip));
        up = true; retry = 0;
    }
}

void svc_init(void)
{
    esp_err_t r = nvs_flash_init();
    if (r == ESP_ERR_NVS_NO_FREE_PAGES || r == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        r = nvs_flash_init();
    }
    ESP_ERROR_CHECK(r);
    ESP_ERROR_CHECK(nvs_open("gptos", NVS_READWRITE, &nvs));
    setenv("TZ", "ICT-7", 1); tzset();          /* gio Viet Nam */

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_sntp_config_t s = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&s);

    wifi_config_t saved = {0};
    if (esp_wifi_get_config(WIFI_IF_STA, &saved) == ESP_OK && saved.sta.ssid[0]) {
        want = true; esp_wifi_connect();
    }
}

int wifi_scan(ap_t *out, int max)
{
    want = false;
    if (!up) esp_wifi_disconnect();             /* dang ket noi thi khong quet duoc */
    if (esp_wifi_scan_start(NULL, true) != ESP_OK) return 0;
    static wifi_ap_record_t rec[12];
    uint16_t n = 12;
    if (esp_wifi_scan_get_ap_records(&n, rec) != ESP_OK) return 0;
    int k = 0;
    for (int i = 0; i < n && k < max; i++) {
        if (!rec[i].ssid[0]) continue;
        snprintf(out[k].ssid, sizeof(out[k].ssid), "%s", (char *)rec[i].ssid);
        out[k].rssi = rec[i].rssi;
        out[k].locked = rec[i].authmode != WIFI_AUTH_OPEN;
        k++;
    }
    want = up;
    return k;
}

void wifi_connect(const char *ssid, const char *pass)
{
    wifi_config_t c = {0};
    memcpy(c.sta.ssid, ssid, strnlen(ssid, sizeof(c.sta.ssid)));
    memcpy(c.sta.password, pass, strnlen(pass, sizeof(c.sta.password) - 1));
    want = false;
    esp_wifi_disconnect();
    esp_wifi_set_config(WIFI_IF_STA, &c);       /* tu luu vao flash */
    want = true; retry = 0;
    esp_wifi_connect();
}

bool wifi_up(void) { return up; }
const char *wifi_ip(void) { return ip; }

int store_get_int(const char *key, int def)
{
    int32_t v = def;
    nvs_get_i32(nvs, key, &v);
    return v;
}
void store_set_int(const char *key, int v) { nvs_set_i32(nvs, key, v); nvs_commit(nvs); }
void store_get_str(const char *key, char *out, size_t len)
{
    size_t n = len;
    if (nvs_get_str(nvs, key, out, &n) != ESP_OK) out[0] = 0;
}
void store_set_str(const char *key, const char *v) { nvs_set_str(nvs, key, v); nvs_commit(nvs); }

void time_set_hm(int h, int m)
{
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    if (t.tm_year < 120) { t.tm_year = 127; t.tm_mon = 0; t.tm_mday = 1; }
    t.tm_hour = h; t.tm_min = m; t.tm_sec = 0;
    struct timeval tv = { .tv_sec = mktime(&t) };
    settimeofday(&tv, NULL);
}

void sys_info(char *heap, size_t len)
{
    snprintf(heap, len, "%u KB", (unsigned)(esp_get_free_heap_size() / 1024));
}
