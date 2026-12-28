idf_component_register(SRCS "main.c" "hal.c" "gfx.c" "services.c" "apps.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_gpio esp_driver_spi esp_driver_ledc esp_wifi esp_netif
             esp_event nvs_flash esp_timer lwip)
