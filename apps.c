/* Giao dien "dien thoai": khoa man hinh, menu va cac ung dung */
#include "os.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CARD   0x194A
#define SEL    0x239F
#define WHITE  0xFFFF
#define BLACK  0x0000
#define MUTED  0x9CF3
#define CYAN   0x07FF
#define GREEN  0x07E0
#define ORANGE 0xFD20
#define PURPLE 0xA01F
#define YELLOW 0xFFE0
#define RED    0xF800
#define BLUE   0x34BF
#define KBBG   0x18E4
#define KEY    0x2987

typedef enum { S_LOCK, S_HOME, S_CLOCK, S_CALC, S_WIFI, S_NOTES, S_SNAKE,
               S_LIGHT, S_SET, S_ABOUT, S_KEYB } screen_t;

static const struct { screen_t s; } apps[] = {
    {S_CLOCK}, {S_CALC}, {S_WIFI}, {S_NOTES}, {S_SNAKE}, {S_LIGHT}, {S_SET}, {S_ABOUT},
};
#define NAPPS 8

static screen_t scr = S_LOCK;
static int home_sel;
static int bright, sleep_idx, theme;
static const int sleep_s[] = {15, 30, 60, 300};
static const uint16_t themes[] = {CYAN, GREEN, ORANGE, 0xF81F};
#define ACC themes[theme]
static uint32_t last_input;
static bool asleep;

static int wrap(int v, int n) { return ((v % n) + n) % n; }
static int dir(event_t e) { return e == EV_RIGHT ? 1 : e == EV_LEFT ? -1 : 0; }

/* ---------- thanh trang thai / thanh duoi ---------- */
static void hhmm(char *out, size_t n)
{
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    if (t.tm_year < 120) snprintf(out, n, "--:--");
    else snprintf(out, n, "%02d:%02d", t.tm_hour, t.tm_min);
}
static void rrect(int x, int y, int w, int h, uint16_t c)     /* chu nhat bo goc */
{
    rect(x + 2, y, w - 4, h, c);
    rect(x + 1, y + 1, w - 2, h - 2, c);
    rect(x, y + 2, w, h - 4, c);
}
static void disc(int cx, int cy, int r, uint16_t c)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r) rect(cx + x, cy + y, 1, 1, c);
}
static void wallpaper(void)                 /* xanh den, sang dan o giua */
{
    for (int y = 0; y < H; y++) rect(0, y, W, 1, 2 + (y < 80 ? y : 159 - y) / 12);
    disc(64, 92, 34, 0x000A);
    disc(64, 92, 24, 0x000C);
}
static void frame(const char *title, const char *hint)
{
    char t[8];
    hhmm(t, sizeof(t));
    wallpaper();
    if (title) { text(4, 3, title, ACC, 1); text(94, 3, t, WHITE, 1); }
    else center_text(64, 3, t, WHITE, 1);
    int x = title ? 80 : 110;
    for (int i = 0; i < 3; i++) rect(x + i * 4, 9 - i * 3, 3, 2 + i * 3, wifi_up() ? WHITE : 0x4208);
    if (hint) center_text(W / 2, 150, hint, MUTED, 1);
}
static void icon(int i, int x, int y)       /* bieu tuong 24x24 */
{
    static const uint16_t bg[] = {0xFFFF, 0x61FF, 0x34BF, 0xFFFF, 0x1C0E, 0xFD20, 0x793F, 0xFFFF};
    rrect(x, y, 24, 24, bg[i]);
    int cx = x + 12, cy = y + 12;
    switch (i) {
    case 0: disc(cx, cy, 9, 0x2124); disc(cx, cy, 7, WHITE);                 /* dong ho */
            rect(cx, cy - 5, 2, 6, BLACK); rect(cx, cy, 5, 2, BLACK); break;
    case 1: text(x + 4, y + 3, "+", WHITE, 1); text(x + 15, y + 3, "-", WHITE, 1);
            text(x + 4, y + 14, "x", WHITE, 1); text(x + 15, y + 14, "=", WHITE, 1); break;
    case 2: for (int k = 0; k < 3; k++) rrect(cx - 9 + k * 3, y + 5 + k * 5, 18 - k * 6, 3, WHITE);
            rrect(cx - 2, y + 18, 4, 4, WHITE); break;                        /* wifi */
    case 3: rect(x + 5, y + 4, 14, 4, ORANGE);                                /* ghi chu */
            for (int k = 0; k < 3; k++) rect(x + 5, y + 11 + k * 4, 14, 2, 0x7BEF);
            break;
    case 4: rect(x + 4, y + 14, 12, 5, WHITE); rect(x + 11, y + 6, 5, 9, WHITE);
            rect(x + 18, y + 6, 4, 4, RED); break;                            /* ran */
    case 5: rect(x + 6, y + 4, 12, 6, WHITE); rect(x + 9, y + 10, 6, 11, WHITE); break;
    case 6: disc(cx, cy, 7, WHITE); rect(cx - 2, y + 2, 4, 20, WHITE);        /* banh rang */
            rect(x + 2, cy - 2, 20, 4, WHITE); disc(cx, cy, 3, bg[6]); break;
    default: disc(cx, cy, 9, 0x2A75); center_text(cx, cy - 3, "i", WHITE, 1); break;
    }
}
/* danh sach cuon dung chung */
static void list(const char *const *items, int n, int sel, int y)
{
    int first = sel > 6 ? sel - 6 : 0;
    for (int i = first; i < n && i < first + 7; i++, y += 17) {
        if (i == sel) { rect(3, y, 122, 15, SEL); rect(3, y, 2, 15, ACC); }
        char b[21];
        snprintf(b, sizeof(b), "%.19s", items[i]);
        text(9, y + 4, b, WHITE, 1);
    }
}

/* ---------- ban phim QWERTY (mat khau WiFi, ghi chu) ---------- */
/* ma phim dac biet: 1 shift, 2 xoa, 3 doi bang, 4 trai, 5 phai, 6 cach, 7 xong */
static const char *const layout[2][5] = {
    {"1234567890", "qwertyuiop", "asdfghjkl.", "\001zxcvbnm,\002", "\003\004\005\006-_\007"},
    {"1234567890", "!@#$%^&*()", "`~=+[]{}\\|", ";:'\"<>/?.\002", "\003\004\005\006-_\007"},
};
static char kb[64];
static int kb_i, kb_cur, kb_page;
static bool kb_shift;
static void (*kb_done)(const char *);
static screen_t kb_back;

static void kb_open(const char *init, void (*done)(const char *), screen_t back)
{
    snprintf(kb, sizeof(kb), "%s", init);
    kb_i = 10; kb_cur = strlen(kb); kb_page = 0; kb_shift = false;   /* bat dau o phim q */
    kb_done = done; kb_back = back; scr = S_KEYB;
}
/* hang cuoi co 7 phim: cach rong 3 o, xong rong 2 o */
static const int last_col[] = {0, 1, 2, 3, 6, 7, 8}, last_w[] = {1, 1, 1, 3, 1, 1, 2};
#define NKEYS 47
static void kb_delete(void)
{
    if (!kb_cur) return;
    memmove(kb + kb_cur - 1, kb + kb_cur, strlen(kb + kb_cur) + 1);
    kb_cur--;
}
static void kb_down(void)
{
    int row = kb_i < 40 ? kb_i / 10 : 4;
    int col = row < 4 ? kb_i % 10 : last_col[kb_i - 40];
    if (row == 4) { kb_i = col; return; }
    if (row < 3) { kb_i += 10; return; }
    for (int k = 6; k >= 0; k--) if (col >= last_col[k]) { kb_i = 40 + k; return; }
}
static void kb_event(event_t e)
{
    int n = strlen(kb);
    kb_i = wrap(kb_i + dir(e), NKEYS);
    if (e == EV_OK_LONG) kb_down();
    if (e == EV_BACK) { if (n) kb_delete(); else scr = kb_back; }
    if (e != EV_OK) return;
    char c = kb_i < 40 ? layout[kb_page][kb_i / 10][kb_i % 10] : layout[kb_page][4][kb_i - 40];
    if (c == 1) kb_shift = !kb_shift;
    else if (c == 2) kb_delete();
    else if (c == 3) kb_page = !kb_page;
    else if (c == 4) { if (kb_cur) kb_cur--; }
    else if (c == 5) { if (kb_cur < n) kb_cur++; }
    else if (c == 7) { scr = kb_back; kb_done(kb); }
    else if (n < (int)sizeof(kb) - 1) {
        if (c == 6) c = ' ';
        if (kb_shift && c >= 'a' && c <= 'z') c -= 32;
        memmove(kb + kb_cur + 1, kb + kb_cur, n - kb_cur + 1);
        kb[kb_cur++] = c;
    }
}
static void kb_draw(void)
{
    frame("Nhap", "giu OK: xuong hang");
    for (int i = 0; i < 4; i++) {
        if (i * 19 >= (int)strlen(kb)) break;
        char line[20];
        snprintf(line, sizeof(line), "%.19s", kb + i * 19);
        text(7, 19 + i * 11, line, WHITE, 1);
    }
    rect(7 + (kb_cur % 19) * 6, 27 + (kb_cur / 19) * 11, 5, 1, ACC);
    rect(0, 66, W, 82, KBBG);
    for (int i = 0; i < NKEYS; i++) {
        int row = i < 40 ? i / 10 : 4;
        int col = row < 4 ? i % 10 : last_col[i - 40], w = row < 4 ? 1 : last_w[i - 40];
        char c = layout[kb_page][row][row < 4 ? col : i - 40];
        if (kb_shift && c >= 'a' && c <= 'z') c -= 32;
        int x = 4 + col * 12, y = 69 + row * 16;
        bool sel = i == kb_i;
        uint16_t bg = sel ? WHITE : c == 7 ? 0x3A8B : KEY;
        uint16_t fg = sel ? BLACK : (c == 1 && kb_shift) ? ACC : WHITE;
        rrect(x, y, w * 12 - 1, 15, bg);
        char t[2] = { c, 0 };
        if (c == 1) t[0] = '^';
        if (c == 2) t[0] = 'x';
        if (c == 3) t[0] = kb_page ? 'a' : '?';
        if (c == 4) t[0] = '<';
        if (c == 5) t[0] = '>';
        if (c == 6) { rect(x + 10, y + 10, 16, 1, fg); continue; }
        if (c == 7) { rect(x + 6, y + 7, 11, 1, fg); text(x + 13, y + 4, ">", fg, 1); continue; }
        text(x + 3, y + 4, t, fg, 1);
    }
}

/* ---------- dong ho: gio / bam gio / hen gio ---------- */
static int ck_tab, tm_min = 1;
static bool sw_on, tm_on, ringing;
static uint32_t sw_start, sw_acc, tm_end;

static uint32_t sw_ms(void) { return sw_acc + (sw_on ? millis() - sw_start : 0); }
static void clock_event(event_t e)
{
    if (e == EV_OK_LONG) ck_tab = (ck_tab + 1) % 3;
    if (ck_tab == 1) {
        if (e == EV_OK) { if (sw_on) sw_acc = sw_ms(); else sw_start = millis(); sw_on = !sw_on; }
        if (dir(e) && !sw_on) sw_acc = 0;
    } else if (ck_tab == 2) {
        if (!tm_on && dir(e)) tm_min = wrap(tm_min - 1 + dir(e), 99) + 1;
        if (e == EV_OK) { tm_on = !tm_on; tm_end = millis() + tm_min * 60000u; }
    }
}
static void clock_draw(void)
{
    static const char *tabs[] = {"Gio", "Bam gio", "Hen gio"};
    frame("Dong ho", "giu OK: doi the");
    center_text(64, 24, tabs[ck_tab], ACC, 1);
    char b[48];
    if (ck_tab == 0) {
        hhmm(b, sizeof(b));
        center_text(64, 56, b, WHITE, 3);
        time_t now = time(NULL); struct tm t; localtime_r(&now, &t);
        if (t.tm_year >= 120) {
            snprintf(b, sizeof(b), "%02d/%02d/%04d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
            center_text(64, 92, b, MUTED, 1);
        } else center_text(64, 92, "Chua dat gio", MUTED, 1);
    } else if (ck_tab == 1) {
        uint32_t ms = sw_ms();
        snprintf(b, sizeof(b), "%02u:%02u.%u", (unsigned)(ms / 60000 % 100),
                 (unsigned)(ms / 1000 % 60), (unsigned)(ms / 100 % 10));
        center_text(64, 60, b, WHITE, 2);
        center_text(64, 100, sw_on ? "OK: dung" : "OK:chay Xoay:xoa", MUTED, 1);
    } else {
        int left = tm_on ? (int)((tm_end - millis() + 999) / 1000) : tm_min * 60;
        snprintf(b, sizeof(b), "%02d:%02d", left / 60, left % 60);
        center_text(64, 60, b, WHITE, 3);
        center_text(64, 100, tm_on ? "OK: huy" : "Xoay:phut OK:chay", MUTED, 1);
    }
}

/* ---------- may tinh ---------- */
static const char pad[] = "789/456*123-0.=+C<";
static int ca_i;
static char ca_in[14] = "", ca_op;
static double ca_acc;

static void calc_event(event_t e)
{
    ca_i = wrap(ca_i + dir(e), 18);
    if (e != EV_OK) return;
    char k = pad[ca_i];
    int n = strlen(ca_in);
    if ((k >= '0' && k <= '9') || (k == '.' && !strchr(ca_in, '.'))) {
        if (n < 10) { ca_in[n] = k; ca_in[n + 1] = 0; }
    } else if (k == 'C') { ca_in[0] = 0; ca_op = 0; ca_acc = 0; }
    else if (k == '<') { if (n) ca_in[n - 1] = 0; }
    else if (k != '.') {
        if (n) {
            double v = atof(ca_in);
            if (ca_op == '+') ca_acc += v;
            else if (ca_op == '-') ca_acc -= v;
            else if (ca_op == '*') ca_acc *= v;
            else if (ca_op == '/') ca_acc = v != 0 ? ca_acc / v : 0.0 / 0.0;
            else ca_acc = v;
            ca_in[0] = 0;
        }
        ca_op = k == '=' ? 0 : k;
    }
}
static void calc_draw(void)
{
    frame("May tinh", "Xoay + OK");
    char b[24];
    if (ca_in[0]) snprintf(b, sizeof(b), "%s", ca_in);
    else snprintf(b, sizeof(b), "%.10g", ca_acc);
    rect(3, 18, 122, 24, CARD);
    char op[2] = { ca_op, 0 };
    text(6, 20, op, ACC, 1);
    int len = strlen(b), sc = len > 9 ? 1 : 2;
    text(122 - len * 6 * sc, sc == 2 ? 24 : 30, b, WHITE, sc);
    for (int i = 0; i < 18; i++) {
        int x = 3 + (i % 4) * 31, y = 46 + (i / 4) * 20;
        rect(x, y, 29, 18, i == ca_i ? SEL : CARD);
        if (i == ca_i) outline(x, y, 29, 18, ACC);
        char k[2] = { pad[i], 0 };
        center_text(x + 14, y + 5, k, WHITE, 1);
    }
}

/* ---------- WiFi ---------- */
static ap_t aps[10];
static int nap, wf_sel;
static bool wf_scan_pending;
static char wf_ssid[33];

static void wf_done(const char *pass) { wifi_connect(wf_ssid, pass); }
static void wifi_event(event_t e)
{
    wf_sel = wrap(wf_sel + dir(e), nap + 1);
    if (e != EV_OK) return;
    if (wf_sel == 0) { wf_scan_pending = true; return; }
    snprintf(wf_ssid, sizeof(wf_ssid), "%s", aps[wf_sel - 1].ssid);
    if (aps[wf_sel - 1].locked) kb_open("", wf_done, S_WIFI);
    else wifi_connect(wf_ssid, "");
}
static void wifi_draw(void)
{
    static char rows[11][24];
    const char *p[11];
    snprintf(rows[0], sizeof(rows[0]), wf_scan_pending ? "Dang quet..." : "[ Quet mang ]");
    for (int i = 0; i < nap; i++)
        snprintf(rows[i + 1], sizeof(rows[0]), "%c%.18s", aps[i].locked ? '*' : ' ', aps[i].ssid);
    for (int i = 0; i <= nap; i++) p[i] = rows[i];
    frame("WiFi", wifi_up() ? wifi_ip() : "Chua ket noi");
    list(p, nap + 1, wf_sel, 19);
}

/* ---------- ghi chu (3 muc, luu trong flash) ---------- */
static int nt_sel;
static const char *nt_key[] = {"note0", "note1", "note2"};
static void nt_done(const char *s) { store_set_str(nt_key[nt_sel], s); }
static void notes_event(event_t e)
{
    nt_sel = wrap(nt_sel + dir(e), 3);
    if (e == EV_OK) {
        char s[64];
        store_get_str(nt_key[nt_sel], s, sizeof(s));
        kb_open(s, nt_done, S_NOTES);
    }
}
static void notes_draw(void)
{
    frame("Ghi chu", "OK: sua");
    for (int i = 0; i < 3; i++) {
        int y = 20 + i * 42;
        char s[64], l[20];
        store_get_str(nt_key[i], s, sizeof(s));
        rect(3, y, 122, 38, i == nt_sel ? SEL : CARD);
        if (!s[0]) text(8, y + 6, "(trong)", MUTED, 1);
        else for (int k = 0; k < 3 && k * 19 < (int)strlen(s); k++) {
            snprintf(l, sizeof(l), "%.19s", s + k * 19);
            text(7, y + 5 + k * 11, l, WHITE, 1);
        }
    }
}

/* ---------- ran san moi: luoi 16x16, moi o 8 px ---------- */
static uint8_t sx[256], sy[256];
static int slen, sdir, sturn, fx, fy, best;
static bool sdead;
static uint32_t stick;

static void food(void)
{
    bool hit;
    do {
        fx = rand() % 16; fy = rand() % 16; hit = false;
        for (int i = 0; i < slen; i++) if (sx[i] == fx && sy[i] == fy) hit = true;
    } while (hit && slen < 256);
}
static void snake_reset(void)
{
    slen = 3; sdir = 0; sturn = 0; sdead = false;
    for (int i = 0; i < 3; i++) { sx[i] = 8 - i; sy[i] = 8; }
    food();
}
static void snake_step(void)
{
    static const int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    sdir = wrap(sdir + sturn, 4); sturn = 0;
    int x = sx[0] + dx[sdir], y = sy[0] + dy[sdir];
    bool eat = x == fx && y == fy;
    if (x < 0 || x > 15 || y < 0 || y > 15) sdead = true;
    for (int i = 0; i < slen - (eat ? 0 : 1); i++) if (sx[i] == x && sy[i] == y) sdead = true;
    if (sdead) {
        if (slen - 3 > best) { best = slen - 3; store_set_int("best", best); }
        return;
    }
    if (eat && slen < 255) slen++;
    for (int i = slen - 1; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
    sx[0] = x; sy[0] = y;
    if (eat) food();
}
static void snake_draw(void)
{
    frame("Ran", sdead ? "OK: choi lai" : "Xoay: re trai/phai");
    rect(0, 17, 128, 128, BLACK);
    rect(fx * 8 + 1, 17 + fy * 8 + 1, 6, 6, RED);
    for (int i = 0; i < slen; i++) rect(sx[i] * 8, 17 + sy[i] * 8, 7, 7, i ? GREEN : YELLOW);
    if (sdead) {
        char b[24];
        rect(14, 56, 100, 46, CARD);
        center_text(64, 62, "THUA ROI", WHITE, 1);
        snprintf(b, sizeof(b), "Diem: %d", slen - 3); center_text(64, 76, b, ACC, 1);
        snprintf(b, sizeof(b), "Ky luc: %d", best);  center_text(64, 89, b, MUTED, 1);
    }
}

/* ---------- cai dat ---------- */
static int st_sel, set_h, set_m;
static bool st_edit;
static void settings_event(event_t e)
{
    int d = dir(e);
    if (e == EV_OK) {
        st_edit = !st_edit;
        if (st_edit && st_sel >= 3) {
            time_t now = time(NULL); struct tm t; localtime_r(&now, &t);
            set_h = t.tm_hour; set_m = t.tm_min;
        }
        if (!st_edit) {
            store_set_int("bright", bright); store_set_int("sleep", sleep_idx);
            store_set_int("theme", theme);
        }
        return;
    }
    if (!st_edit) { st_sel = wrap(st_sel + d, 5); return; }
    if (!d) return;
    if (st_sel == 0) { bright += d * 10; if (bright < 10) bright = 10; if (bright > 100) bright = 100; backlight_set(bright); }
    if (st_sel == 1) sleep_idx = wrap(sleep_idx + d, 4);
    if (st_sel == 2) theme = wrap(theme + d, 4);
    if (st_sel == 3) { set_h = wrap(set_h + d, 24); time_set_hm(set_h, set_m); }
    if (st_sel == 4) { set_m = wrap(set_m + d, 60); time_set_hm(set_h, set_m); }
}
static void settings_draw(void)
{
    static const char *col[] = {"Xanh lo", "Xanh la", "Cam", "Hong"};
    time_t now = time(NULL); struct tm t; localtime_r(&now, &t);
    char rows[5][40];
    const char *p[5];
    snprintf(rows[0], 40, "Do sang    %d%%", bright);
    snprintf(rows[1], 40, "Tat man    %ds", sleep_s[sleep_idx]);
    snprintf(rows[2], 40, "Mau   %s", col[theme]);
    snprintf(rows[3], 40, "Gio        %02d", t.tm_hour);
    snprintf(rows[4], 40, "Phut       %02d", t.tm_min);
    for (int i = 0; i < 5; i++) p[i] = rows[i];
    frame("Cai dat", st_edit ? "Xoay:chinh OK:luu" : "OK: sua");
    list(p, 5, st_sel, 22);
    if (st_edit) outline(3, 22 + st_sel * 17, 122, 15, ACC);
}

/* ---------- loi he dieu hanh ---------- */
static void open_app(screen_t s)
{
    scr = s;
    if (s == S_SNAKE) snake_reset();
    if (s == S_LIGHT) backlight_set(100);
    if (s == S_SET) st_edit = false;
}

void os_init(void)
{
    bright = store_get_int("bright", 80);
    sleep_idx = wrap(store_get_int("sleep", 1), 4);
    theme = wrap(store_get_int("theme", 0), 4);
    best = store_get_int("best", 0);
    backlight_set(bright);
    last_input = millis();
}

void os_event(event_t e)
{
    last_input = millis();
    if (asleep) { asleep = false; scr = S_LOCK; backlight_set(bright); return; }
    if (ringing) { ringing = false; backlight_set(bright); return; }
    if (e == EV_BACK_LONG && scr != S_LOCK) { backlight_set(bright); scr = S_HOME; return; }
    if (scr == S_KEYB) { kb_event(e); return; }
    if (scr == S_LOCK) { if (e == EV_OK) scr = S_HOME; return; }
    if (scr == S_HOME) {
        home_sel = wrap(home_sel + dir(e), NAPPS);
        if (e == EV_OK) open_app(apps[home_sel].s);
        if (e == EV_BACK) scr = S_LOCK;
        return;
    }
    if (e == EV_BACK) { backlight_set(bright); scr = S_HOME; return; }
    switch (scr) {
    case S_CLOCK: clock_event(e); break;
    case S_CALC:  calc_event(e); break;
    case S_WIFI:  wifi_event(e); break;
    case S_NOTES: notes_event(e); break;
    case S_SNAKE:
        if (dir(e)) sturn = dir(e);
        if (e == EV_OK && sdead) snake_reset();
        break;
    case S_SET:   settings_event(e); break;
    default: break;
    }
}

void os_tick(void)
{
    uint32_t now = millis();
    if (tm_on && (int32_t)(now - tm_end) >= 0) {   /* hen gio chay ngam */
        tm_on = false; ringing = true; asleep = false; last_input = now;
        backlight_set(100);
    }
    if (scr == S_SNAKE && !sdead && !asleep && now - stick > 280) {
        stick = now; last_input = now; snake_step();
    }
    if (scr == S_WIFI && wf_scan_pending) {
        os_draw(); lcd_flush(fb);                   /* hien "Dang quet" truoc */
        nap = wifi_scan(aps, 10); wf_scan_pending = false;
        wf_sel = nap ? 1 : 0; last_input = millis();
    }
    if (!asleep && !ringing && scr != S_LIGHT && millis() - last_input > sleep_s[sleep_idx] * 1000u) {
        asleep = true; backlight_set(0);
    }
}

void os_draw(void)
{
    if (ringing) {
        fill((millis() / 400) & 1 ? RED : BLACK);
        center_text(64, 65, "HET GIO!", WHITE, 2);
        center_text(64, 100, "Bam nut de tat", WHITE, 1);
        return;
    }
    char b[24];
    switch (scr) {
    case S_LOCK:
        frame("GPT OS", "OK: mo khoa");
        hhmm(b, sizeof(b));
        center_text(64, 52, b, WHITE, 4);
        center_text(64, 100, wifi_up() ? "Da co WiFi" : "Ngoai tuyen", ACC, 1);
        break;
    case S_HOME:
        frame(NULL, NULL);
        for (int i = 0; i < NAPPS; i++) {           /* luoi 3x3 */
            static const char *const lbl[] = {"Gio", "Tinh", "WiFi", "Note", "Ran", "Den", "CaiDat", "May"};
            int x = 10 + (i % 3) * 42, y = 19 + (i / 3) * 42;
            if (i == home_sel) { rrect(x - 8, y - 3, 40, 40, 0x2150); outline(x - 8, y - 3, 40, 40, ACC); }
            icon(i, x, y);
            center_text(x + 12, y + 27, lbl[i], WHITE, 1);
        }
        rrect(44, 153, 40, 3, WHITE);
        break;
    case S_CLOCK: clock_draw(); break;
    case S_CALC:  calc_draw(); break;
    case S_WIFI:  wifi_draw(); break;
    case S_NOTES: notes_draw(); break;
    case S_SNAKE: snake_draw(); break;
    case S_LIGHT: fill(WHITE); break;
    case S_SET:   settings_draw(); break;
    case S_KEYB:  kb_draw(); break;
    case S_ABOUT: {
        frame("May", "BACK: ve menu");
        char heap[16], up[20];
        sys_info(heap, sizeof(heap));
        uint32_t s = millis() / 1000;
        snprintf(up, sizeof(up), "%uh %um", (unsigned)(s / 3600), (unsigned)(s / 60 % 60));
        const char *k[] = {"Chip", "ESP32-WROOM-32", "RAM trong", heap, "IP", wifi_ip(), "Da chay", up};
        for (int i = 0; i < 8; i++) text(8, 22 + i * 14 + (i / 2) * 3, k[i], i % 2 ? WHITE : ACC, 1);
        break;
    }
    }
}
