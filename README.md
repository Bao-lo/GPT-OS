# GPT OS Phone (ESP32-WROOM-32 + ST7735 128x160 + encoder)

## Nap firmware (ESP-IDF 5.3 tro len)
    idf.py set-target esp32
    idf.py build
    idf.py -p COM3 flash monitor     # doi COM3 thanh cong cua ban
Neu da co file sdkconfig cu: xoa no truoc khi build.

## Dau day (giong ban goc)
LCD: MOSI 23, SCLK 18, CS 17, DC 16, RST 5, BL 32. Encoder A/B: 26/14.
Nut OK: GPIO0, BACK: GPIO25 (noi xuong GND).
Khong giu OK khi cap nguon (ESP32 se vao che do nap).

## Dieu khien
| Thao tac | Tac dung |
|---|---|
| Xoay | di chuyen / chinh so |
| OK | chon |
| BACK | quay lai (trong ban phim: xoa) |
| Giu BACK | ve menu |
| Giu OK | doi the Dong ho; xuong hang tren ban phim |

## Ung dung
Man hinh khoa, Dong ho (gio/bam gio/hen gio), May tinh, WiFi, Ghi chu, Ran san moi,
Den pin, Cai dat, Thong tin may. Gio tu dong bo qua mang (UTC+7).

## Chinh man hinh (main/os.h)
MADCTL, LCD_INVERT, X_OFF, Y_OFF, SPI_HZ, ENC_STEPS.

## Chua co
Goi dien/SMS (can module SIM), am thanh, the SD, chu co dau.
