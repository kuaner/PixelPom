file(GLOB app_sources ${CMAKE_CURRENT_LIST_DIR}/*.c)
idf_component_register(SRCS ${app_sources} "art.S"
    PRIV_REQUIRES driver esp_lcd esp_timer esp_wifi esp_event esp_netif esp_http_client
                  nvs_flash esp_partition mbedtls esp_rom json lwip)
