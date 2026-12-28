/* LCD ST7735, den nen PWM, encoder (ngat) va nut nhan */
#include "os.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/ledc.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "esp_err.h"

static spi_device_handle_t lcd;
static QueueHandle_t enc_q;

uint32_t millis(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void send(int dc, const void *p, size_t n)
{
    gpio_set_level(LCD_DC, dc);
    spi_transaction_t t = { .length = n * 8, .tx_buffer = p };
    ESP_ERROR_CHECK(spi_device_polling_transmit(lcd, &t));
}
static void cmd(uint8_t c) { static DMA_ATTR uint8_t b; b = c; send(0, &b, 1); }
static void data(const uint8_t *p, size_t n)
{
    static DMA_ATTR uint8_t b[4];
    for (size_t i = 0; i < n; i++) b[i] = p[i];
    send(1, b, n);
}
static void data1(uint8_t v) { data(&v, 1); }

void lcd_flush(const uint16_t *f)
{
    static DMA_ATTR uint8_t buf[W * 8 * 2];
    uint8_t x[4] = { 0, X_OFF, 0, X_OFF + W - 1 }, y[4] = { 0, Y_OFF, 0, Y_OFF + H - 1 };
    cmd(0x2A); data(x, 4); cmd(0x2B); data(y, 4); cmd(0x2C);
    for (int row = 0; row < H; row += 8) {
        for (int i = 0; i < W * 8; i++) {
            uint16_t v = f[row * W + i];
            buf[i * 2] = v >> 8; buf[i * 2 + 1] = v;
        }
        send(1, buf, sizeof(buf));
    }
}

void backlight_set(int percent)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, percent * 1023 / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static void IRAM_ATTR enc_isr(void *arg)
{
    static const DRAM_ATTR int8_t table[16] = { 0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0 };
    static uint8_t prev = 3;
    static int acc = 0;
    uint8_t cur = (gpio_get_level(ENC_A) << 1) | gpio_get_level(ENC_B);
    acc += table[(prev << 2) | cur];
    prev = cur;
    event_t e = EV_NONE;
    if (acc >= ENC_STEPS) e = EV_RIGHT;
    if (acc <= -ENC_STEPS) e = EV_LEFT;
    if (e != EV_NONE) {
        acc = 0;
        BaseType_t woke = pdFALSE;
        xQueueSendFromISR(enc_q, &e, &woke);
        portYIELD_FROM_ISR(woke);
    }
}

/* nhan ngan: bao khi tha nut; giu 600 ms: bao su kien LONG */
typedef struct { int pin; event_t s, l; bool raw, down, fired; uint32_t t_raw, t_down; } btn_t;
static btn_t btns[2] = {
    { .pin = BTN_OK, .s = EV_OK, .l = EV_OK_LONG },
    { .pin = BTN_BACK, .s = EV_BACK, .l = EV_BACK_LONG },
};

event_t input_poll(void)
{
    event_t e;
    if (xQueueReceive(enc_q, &e, 0)) return e;
    uint32_t now = millis();
    for (int i = 0; i < 2; i++) {
        btn_t *b = &btns[i];
        bool raw = !gpio_get_level(b->pin);
        if (raw != b->raw) { b->raw = raw; b->t_raw = now; }
        if (now - b->t_raw < 20) continue;          /* chong doi */
        if (raw && !b->down) { b->down = true; b->fired = false; b->t_down = now; }
        else if (raw && !b->fired && now - b->t_down > 600) { b->fired = true; return b->l; }
        else if (!raw && b->down) { b->down = false; if (!b->fired) return b->s; }
    }
    return EV_NONE;
}

void hal_init(void)
{
    enc_q = xQueueCreate(32, sizeof(event_t));
    gpio_config_t in = { .pin_bit_mask = (1ULL<<ENC_A)|(1ULL<<ENC_B)|(1ULL<<BTN_OK)|(1ULL<<BTN_BACK),
                         .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    ESP_ERROR_CHECK(gpio_config(&in));
    gpio_set_intr_type(ENC_A, GPIO_INTR_ANYEDGE);
    gpio_set_intr_type(ENC_B, GPIO_INTR_ANYEDGE);
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    gpio_isr_handler_add(ENC_A, enc_isr, NULL);
    gpio_isr_handler_add(ENC_B, enc_isr, NULL);

    gpio_config_t out = { .pin_bit_mask = (1ULL<<LCD_DC)|(1ULL<<LCD_RST), .mode = GPIO_MODE_OUTPUT };
    ESP_ERROR_CHECK(gpio_config(&out));
    ledc_timer_config_t tm = { .speed_mode = LEDC_LOW_SPEED_MODE, .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT, .freq_hz = 5000, .clk_cfg = LEDC_AUTO_CLK };
    ESP_ERROR_CHECK(ledc_timer_config(&tm));
    ledc_channel_config_t ch = { .gpio_num = LCD_BL, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0 };
    ESP_ERROR_CHECK(ledc_channel_config(&ch));

    spi_bus_config_t bus = { .mosi_io_num = LCD_MOSI, .miso_io_num = -1, .sclk_io_num = LCD_SCLK,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = W * 8 * 2 };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    spi_device_interface_config_t dev = { .clock_speed_hz = SPI_HZ, .mode = 0,
        .spics_io_num = LCD_CS, .queue_size = 1 };
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &lcd));

    gpio_set_level(LCD_RST, 0); vTaskDelay(pdMS_TO_TICKS(30));
    gpio_set_level(LCD_RST, 1); vTaskDelay(pdMS_TO_TICKS(120));
    cmd(0x01); vTaskDelay(pdMS_TO_TICKS(150));
    cmd(0x11); vTaskDelay(pdMS_TO_TICKS(120));
    cmd(0x36); data1(MADCTL);
    cmd(0x3A); data1(0x05);
    cmd(LCD_INVERT ? 0x21 : 0x20);
    cmd(0x13); vTaskDelay(pdMS_TO_TICKS(10));
    cmd(0x29); vTaskDelay(pdMS_TO_TICKS(100));
}
