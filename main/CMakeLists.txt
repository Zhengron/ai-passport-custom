idf_component_register(
    SRCS "suite_app.c" "suite.c" "suite_render.c" "flashcards.c" "racer.c" "racer_render.c"
         "../assets/fonts/racer/racer_font_16.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer nvs_flash
)
