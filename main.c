/* GPT OS Phone - vong lap chinh */
#include "os.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    hal_init();
    svc_init();
    os_init();
    uint32_t last = 0, hash = 0;
    while (1) {
        event_t e = input_poll();
        if (e != EV_NONE) os_event(e);
        os_tick();
        if (e != EV_NONE || millis() - last >= 50) {
            last = millis();
            os_draw();
            uint32_t h = 2166136261u;           /* chi gui LCD khi hinh doi */
            for (int i = 0; i < W * H; i++) h = (h ^ fb[i]) * 16777619u;
            if (h != hash) { hash = h; lcd_flush(fb); }
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
