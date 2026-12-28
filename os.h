/* GPT OS Phone - khai bao chung */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ===== Cau hinh phan cung (giu nguyen theo ban UI Port 0.2) ===== */
#define LCD_MOSI 23
#define LCD_SCLK 18
#define LCD_CS   17
#define LCD_DC   16
#define LCD_RST  5
#define LCD_BL   32
#define ENC_A    26
#define ENC_B    14
#define BTN_OK   0      /* chan strapping: KHONG giu OK khi cap nguon */
#define BTN_BACK 25
#define W 128
#define H 160
#define X_OFF 0         /* lech hinh: thu 2 */
#define Y_OFF 0         /* lech hinh: thu 1 */
#define MADCTL 0xC8     /* sai mau do/xanh: thu 0xC0 */
#define LCD_INVERT 1    /* mau bi am ban: doi thanh 0 */
#define SPI_HZ (20 * 1000 * 1000)  /* bi nhieu: ha xuong 10 MHz */
#define ENC_STEPS 4     /* 1 nac ma nhay 0/2 lan: thu 2 */

typedef enum { EV_NONE, EV_LEFT, EV_RIGHT, EV_OK, EV_BACK, EV_OK_LONG, EV_BACK_LONG } event_t;

/* hal.c */
void hal_init(void);
void lcd_flush(const uint16_t *fb);
void backlight_set(int percent);
event_t input_poll(void);
uint32_t millis(void);

/* gfx.c */
extern uint16_t fb[W * H];
void fill(uint16_t c);
void rect(int x, int y, int w, int h, uint16_t c);
void outline(int x, int y, int w, int h, uint16_t c);
void text(int x, int y, const char *s, uint16_t c, int scale);
void center_text(int cx, int y, const char *s, uint16_t c, int scale);

/* services.c */
typedef struct { char ssid[33]; int rssi; bool locked; } ap_t;
void svc_init(void);
int  wifi_scan(ap_t *out, int max);
void wifi_connect(const char *ssid, const char *pass);
bool wifi_up(void);
const char *wifi_ip(void);
int  store_get_int(const char *key, int def);
void store_set_int(const char *key, int v);
void store_get_str(const char *key, char *out, size_t len);
void store_set_str(const char *key, const char *v);
void time_set_hm(int h, int m);
void sys_info(char *heap, size_t len);

/* apps.c */
void os_init(void);
void os_event(event_t e);
void os_tick(void);
void os_draw(void);
