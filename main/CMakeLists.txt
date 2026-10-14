idf_component_register(
    SRCS "suite_app.c" "suite.c" "suite_render.c" "flashcards.c" "racer.c" "racer_render.c"
         "network_app.c" "network_model.c" "network_blufi_security.c"
         "../assets/fonts/racer/racer_font_16.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer nvs_flash bt esp_wifi esp_event esp_netif esp_http_client esp_http_server mbedtls json
)
