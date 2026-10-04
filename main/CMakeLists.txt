idf_component_register(
    SRCS "main.c"
         "race_model.c"
         "race_ui.c"
         "../assets/fonts/app_font_16.c"
         "../assets/fonts/app_font_28.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer nvs_flash
)
